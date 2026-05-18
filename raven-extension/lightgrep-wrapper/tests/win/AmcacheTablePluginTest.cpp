//AmcacheTablePluginTest.cpp
#include "tests_pch.h"

#include <ShlObj_core.h>

#include <iostream>
#include <fstream>
#include <locale>
#include <codecvt>

#include <atlconv.h>

#include <boost/process/detail/traits/wchar_t.hpp>  //https://stackoverflow.com/questions/58147787/boostprocessenv-broken-on-ubuntu-19-04
#include <boost/process/env.hpp>
#include <boost/process.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/dll.hpp>

#include <osquery/sdk/sdk.h>
#include <osquery/utils/system/env.h>

#include "AmcacheTablePlugin.h"
#include "TempFiles.h"
#include "bin_obj.h"
#include "OsQueryClient.h"
#include "guards.h"
#include "win_utils.h"
#include "RegFileParserLib/RegFileParser.hpp"
#include "helpers.h"

using namespace     boost;
namespace           bp = boost::process;
using               string_utils::from_unicode;

namespace {
    char const      EXTENSION_BINARY[]  { "lightgrep_mem_extension" };
    auto            ENV                 { this_process::environment() };

    AnsiStringArray KEYS                { "application_file", "application", "application_shortcut",
                                          "device_pnp", "driver_binary", "device_container", "driver_package",
                                        };
    auto            as_seconds          { [] (AnsiString const & env_name, size_t def_val) ->Seconds {
                                                size_t  val{ ENV.count(env_name) 
                                                                ? std::stoi(ENV.at(env_name).to_vector()[0]) 
                                                                : def_val };
                                                return Seconds(val); 
                                            }
                                        };
    auto            amcache_path        { [] () -> AnsiString { 
                                            return ENV["windir"].to_string() + "\\appcompat\\Programs\\Amcache.hve"; }
                                        };
    TimeSpan        START_EXTENSION_TIMEOUT { as_seconds("RAVEN_START_TIMEOUT", 10) };
    TimeSpan        STOP_EXTENSION_TIMEOUT  { Seconds(10) };
    TimeSpan        LOG_EXTENSION_TIMEOUT   { Seconds(10) };
}

using namespace osquery;
namespace       bp = boost::process;

namespace {
    AnsiString const    KEY_NAME{ "KeyName" };

    inline AnsiString   get_select_cmd(AnsiString const& key, size_t max_row_cnt = 0) {
        AnsiString  sql{ "select * from amcache_" + key };
        
        if(max_row_cnt > 0)
            sql += " limit " + std::to_string(max_row_cnt);

        return sql + ";";
    }
    
    size_t compare(Rows & external, QueryData & data) {
        auto    has_key_name{ [](Rows::value_type const& row, AnsiString const & key) { return row.find(key) != row.cend(); } };
        size_t  mismatch{ 0 };

        for (auto i{ 0u }; i < data.size(); ++i) {
            auto const  & row{ data[i] };
            auto const  & key_name{ row.at(KEY_NAME) };
            bool          key_found{ false };

            for (auto const& ext_row : external) {
                if (has_key_name(ext_row, KEY_NAME) && ext_row.at(KEY_NAME) == key_name) {
                    for(auto nv : ext_row) {
                        if (!has_key_name(ext_row, nv.first)) {
                            std::cerr << "'" << nv.first << "': external not found\n";
                            ++mismatch;
                        }
                        else if (!has_key_name(row, nv.first)) {
                            std::cerr << "'" << nv.first << "': row not found\n";
                            ++mismatch;
                        }
                        else if (nv.second != row.at(nv.first)) {
                            std::cerr << "key " << nv.first << ": '" << nv.first << "': external '" << nv.second << "' != '" << row.at(nv.first) << "'\n";
                            ++mismatch;
                        }
                    }

                    key_found = true;
                    break;
                }
            }

            //if (!key_found) {
            //    std::cerr << "'" << key_name << "': key not found\n";
            //    ++mismatch;
            //}
        }

        return mismatch;
    }

    void dump(AnsiString const& key, QueryData const& data, size_t max_row) {
        size_t      no = 0;

        std::cout << key << ":" << std::endl;

        for (auto const& row : data) {
            std::cout << "  ";
            for (auto const& field : row) {
                std::cout << field.first << "='" << field.second << "', ";
            }
            std::cout << std::endl;
            if(++no >= max_row)
                break;
        }
        std::cout << "===================================" << std::endl;
    }

    AnsiString to_string(TimeSpan const& d) {
        using namespace boost::chrono;
        std::ostringstream  strm;

        if (duration_cast<Minutes>(d) == d)
            strm << duration_cast<minutes>(d);
        else if (duration_cast<Seconds>(d) == d)
            strm << duration_cast<seconds>(d);
        else if (duration_cast<Milliseconds>(d) == d)
            strm << duration_cast<milliseconds>(d);
        else if (duration_cast<Microseconds>(d) == d)
            strm << duration_cast<microseconds>(d);
        else
            strm << typeid(d).name() << ": " << d.count();

        return strm.str();
    }
}

struct AmcacheTablePluginTest
    : public raven_ns::OsQueryClient
    , public ::testing::Test
{
    TempDir::Ptr    _data_dir;
    TempFile::Ptr   _hive_file;
    TempFile::Ptr   _reg_file;


    void    SetUp()	override {
        using boost::system::error_code;
        const ::testing::TestInfo* const test_info = ::testing::UnitTest::GetInstance()->current_test_info();

        if (strcmp(test_info->name(), "CompareWithRegParser") == 0) {
            auto    env{ getEnvVar("USERNAME") };
            bool    developer_mode{ env && (env.get().length() > 0) && (env.get()[0] == -48) };
            bool    do_copy{ true };

            _data_dir = TempDir::create("test_reg", TempDir::Clean::No);
            _hive_file = TempFile::create(_data_dir->path(), "amcache", "hve");
            _reg_file = TempFile::create(_data_dir->path(), "amcache", "reg");

            if (developer_mode) {
                _data_dir->_should_delete = _hive_file->_should_delete = _reg_file->_should_delete = false;
            }

            if (fs::exists(_hive_file->path())) {
                error_code  ec1, ec2, ec3, ec4;
                auto        time_src = fs::last_write_time(amcache_path(), ec1);
                auto        time_copy = fs::last_write_time(_hive_file->path(), ec2);
                auto        size_src = fs::file_size(amcache_path(), ec3);
                auto        size_copy = fs::file_size(_hive_file->path(), ec4);

                if(!ec1 && !ec2 && !ec3 && !ec4 && (time_copy >= time_src) && (size_src == size_copy))
                    do_copy = false;
                else
                    fs::remove(_hive_file->path(), ec1);
            }

            if (do_copy)
                raven_ns::make_hive_temp_copy(amcache_path(), _hive_file->path());
        }

        OsQueryClient::SetUp();
    }
};

TEST(AmcacheTablePluginTest1, UseWindirEnvironmentVariable) {
    using osquery::tables::AmcacheTablePlugin;
        
    try {
        AmcacheTablePlugin  use_system_defined_windir("dummy", "InventoryApplicationFile");
        auto                status{use_system_defined_windir.setUp()};
        
        EXPECT_TRUE(status.ok()) << status.getMessage();
    }
    catch (std::exception const& ex) {
        FAIL() << typeid(ex).name() << ": " << ex.what();
    }

    try {
        AmcacheTablePlugin  bad_windir("dummy", "InventoryApplicationFile");

        auto ENV = boost::this_process::environment();
        destroy_guard rem_windir([&ENV]() {
            ENV.erase("WINDIR");
        });
        ENV["WINDIR"] = "non-existent path";

        auto status{bad_windir.setUp()};
        EXPECT_FALSE(status.ok()) << status.getMessage();
    }
    catch (std::exception const& ex) {
        FAIL() << typeid(ex).name() << ": " << ex.what();
    }
}

TEST_F(AmcacheTablePluginTest, CheckNotEmptyResults) {
    using namespace     boost;
    using namespace     osquery;

    size_t total_results = 0;
    for (auto const& key : KEYS) {
        AnsiString      sql{ get_select_cmd(key) };
        Rows            result;
        Status          st{ osq_client().query(sql, result) };

        EXPECT_TRUE(st.ok()) << st.getMessage();
        // some of the tables could be empty
        total_results += result.size();
    }
	EXPECT_GT(total_results, 0);
}

namespace reg_parser {
    using       string_utils::from_unicode;
    AnsiString  mount_point{ R"(HKEY_LOCAL_MACHINE\AmcacheTest)" };
    FilePath    reg_exe{ bp::search_path("reg.exe") };

    struct DataBuilderObserver
        : public IRegFileObserver<char> {
        using       Row = Rows::value_type;
        size_t      _key_length;
        Rows        _table;
        Row         _cur_row;

        DataBuilderObserver(size_t const & key_length)
            : _key_length{ key_length }
        {}

        ~DataBuilderObserver() override {
            if (!_cur_row.empty())
                _table.push_back(_cur_row);
        }

        void OnKeyFound(const char* begin, const char* end) override {
            if (!_cur_row.empty())
                _table.push_back(_cur_row);
            _cur_row.clear();

            AnsiString  key{ begin + _key_length, end };

            if(key.length() > 0)
                _cur_row[KEY_NAME] = key.substr(1);
        }

        void OnValueFound(const char* nameBegin, const char* nameEnd,
            const char* dataBegin, const char* dataEnd) override {
            size_t      pos{ 0 };
            AnsiString  value{ dataBegin, dataEnd };
            AnsiString  name{ nameBegin + 1, nameEnd - 1};

            try {
                if (value.length() > 0) {
                    if (value[0] == '"') {
                        value = value.substr(1, value.length() - 2);
                        replace_all(value, "\\\\", "\\");
                        replace_all(value, "\\\"", "\"");
                    }
                    else if (starts_with(value, "dword:")) {
                        auto    v = stoll(value.substr(strlen("dword:")), &pos, 16);
                        value = std::to_string(v);
                    }
                    else if (starts_with(value, "hex(b):")) {
                        auto        len{ value.length() };
                        AnsiString  hex;

                        hex.resize(16);
                        for (auto i{ 0 }; i < 16; i += 2) {
                            auto    j{ len - (i / 2) * 3 };
                            hex[i] = value[j - 2];
                            hex[i + 1] = value[j - 1];
                        }

                        value = std::to_string(stoll(hex, &pos, 16));
                    }
                }

                _cur_row[name] = value;
            }
            catch (std::exception const& ex) {
                std::cerr << ex.what() << " on " << name << " value " << value << "\n";
            }
        }
    };

    inline AnsiString   full_key(AnsiString const& key) {
        return mount_point + "\\Root\\Inventory" + key;
    }

    inline int load(FilePath const& hive_file) {
        return bp::system(bp::exe = reg_exe, bp::args = { "load", mount_point, hive_file.string() });
    }

    inline int export_reg(AnsiString const& key, FilePath const& results) {
        if(fs::exists(results))
            fs::remove(results);

        return bp::system(bp::exe = bp::search_path("regedit.exe"), 
                          bp::args = {  "/E", 
                                        results.string().c_str(), 
                                        full_key(key).c_str() }
                         );
    }

    inline int unload() {
        return bp::system(bp::exe = reg_exe, bp::args = { "unload", mount_point });
    }
} //namespace reg_parser 


TEST_F(AmcacheTablePluginTest, CompareWithRegParser) {
    using           Parser = reg_parser::CRegFileParser<char>;
    using           Builder = reg_parser::DataBuilderObserver;
    using           TableKeyMap = std::map<AnsiString, AnsiString>;
    using           IStreamIter = std::istreambuf_iterator<wchar_t>;
    auto            row_cnt{ 5 };
    TableKeyMap     table_key_map{  {"application_file",        "ApplicationFile"},
                                    {"application",             "Application"},
                                    {"application_shortcut",    "ApplicationShortcut"},
                                    {"device_pnp",              "DevicePnp"},
                                    {"driver_binary",           "DriverBinary"},
                                    {"device_container",        "DeviceContainer"},
                                    {"driver_package",          "DriverPackage"},
                                };

    try {
        ASSERT_EQ(reg_parser::load(_hive_file->path()), 0) << "hive_file->path(): '" << _hive_file->path() << "'";
        
        for (auto tk : table_key_map) {
            AnsiString      sql{ get_select_cmd(tk.first) };
            Rows            result;
            Status          st{ osq_client().query(sql, result) };

            EXPECT_TRUE(st.ok()) << st.getMessage();
            ASSERT_EQ(reg_parser::export_reg(tk.second, _reg_file->path()), 0);

            fs::wifstream   f{ _reg_file->path() };
            
            f.imbue(std::locale(f.getloc(), new std::codecvt_utf16<wchar_t, 0x10ffff, std::consume_header>));

            WideString      data((IStreamIter { f }), IStreamIter());
            AnsiString      utf8 = CW2A(data.c_str(), CP_UTF8);
            Builder         builder(reg_parser::full_key(tk.second).length());
            Parser          parser(&builder);

            parser.Parse(utf8.data());

            //dump("sql", result, row_cnt);
            //dump("reg", builder._table, row_cnt);
            EXPECT_EQ(compare(builder._table, result), 0) << tk.first << " -> " << tk.second;
        }
    }
    catch (std::exception const& ex) {
        FAIL() << typeid(ex).name() << ": " << ex.what();
    }

    reg_parser::unload();
    OsQueryClient::TearDown();
}
