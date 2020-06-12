//AmcacheTablePluginTest.cpp
#include "tests_pch.h"
#include <iostream>
#include <fstream>

#include <boost/process/detail/traits/wchar_t.hpp>  //https://stackoverflow.com/questions/58147787/boostprocessenv-broken-on-ubuntu-19-04
#include <boost/process/env.hpp>
#include <boost/process.hpp>
#include <boost/algorithm/string.hpp>

#include <osquery/registry_interface.h>
#include <osquery/sql.h>
#include <osquery/sql/sqlite_util.h>

#include "AmcacheTablePlugin.h"
#include "TempFiles.h"
#include "bin_obj.h"

namespace {
    char const  RESOURCE_NAME[]{ "amcacheparser_exe" };
}

//https://raw.githubusercontent.com/tikonen/blog/master/boostcsvreader/reader.cpp
#include <boost/regex.hpp>

// used to split the file in lines
const boost::regex linesregx("\\r\\n|\\n\\r|\\n|\\r");

// used to split each line to tokens, assuming ',' as column separator
const boost::regex fieldsregx(",(?=(?:[^\"]*\"[^\"]*\")*(?![^\"]*\"))");
const boost::regex dateregx(R"((\d{4})-(\d{2})-(\d{2}))");

using Table = std::vector<AnsiStringArray>;

Table parse(AnsiString const& data, size_t row_cnt) {
    using namespace boost;
    Table                       result;
    size_t                      row_no{ 0 };

    // iterator splits data to lines
    sregex_token_iterator       li(data.begin(), data.end(), linesregx, -1);
    sregex_token_iterator       end;

    while (li != end) {
        AnsiString              line = li->str();
        ++li;

        // Split line to tokens
        sregex_token_iterator   ti(line.begin(), line.end(), fieldsregx, -1);
        sregex_token_iterator   end2;
        AnsiStringArray         row;

        while (ti != end2) {
            AnsiString          token = ti->str();
            smatch              x_date_res;
            ++ti;
            trim_if(token, [](char c) { return c == '"'; });
            ireplace_first(token, "false", "0");
            ireplace_first(token, "true", "1");

            if (regex_search(token, x_date_res, dateregx)) {
                AnsiString      month = x_date_res[2];
                AnsiString      day = x_date_res[3];
                trim_left_if(month, [](char c) { return c == '0'; });
                trim_left_if(day, [](char c) { return c == '0'; });
                token = x_date_res[1] + "-" + month + "-" + day;
            }
            row.push_back(token);
        }
        if (line.back() == ',') {
            // last character was a separator
            row.push_back("");
        }
        result.push_back(row);

        if (++row_no > row_cnt)
            break;
    }

    return result;
}

//------------------------------
using namespace osquery;

inline AnsiString plural(AnsiString const& s) {
    using namespace boost;
    if (ends_with(s, "y"))
        return erase_last_copy(s, "y") + "ies";

    return s + "s";
}

void compare(Table const& external, QueryData const& data) {
    using               NamedVal = std::pair<const std::string, osquery::RowData>;
    auto                find_name{ [](AnsiString const & name, QueryData::value_type const& row) -> NamedVal {
                                                for (auto it : row)
                                                    if (boost::iequals(it.first, name))
                                                        return it;
                                                return NamedVal();
                                            } };
    auto const        & names{ external[0] };

    for (auto i{ 0 }; i < data.size(); ++i) {
        auto const    & external_row{ external[i + 1] };
        auto const    & row{ data[i] };

        for (auto j{ 0 }; j < external_row.size(); ++j) {
            auto const& name{ names[j] };

            if (auto it{ find_name(name, row) }; it == NamedVal())
                std::cerr << "'" << name << "' not found\n";
            else
                if(external_row[j] != it.second)
                    std::cerr << "'" << name << "': external '" << external_row[j] << "' != '" << it.second << "'\n";
        }
    }
}

void dump(AnsiString const &key, QueryData const &data) {
    size_t      no = 0;

    std::cout << key << ":" << std::endl;

    for (auto const& row : data) {
        std::cout << "  ";
        for (auto const& field : row) {
            std::cout << field.first << "='" << field.second << "', ";
        }
        std::cout << std::endl;
    }
    std::cout << "===================================" << std::endl;
}

TempFile::Ptr   get_amcache_parser(TempDir::Ptr & test_dir) {
    TempFile::Ptr    parser_path{ test_dir->get_file("AmcacheParser", "exe") };
    
    res_to_file(RESOURCE_NAME, [&parser_path](void* buf, size_t size) -> bool {
                    std::ofstream   file(parser_path->path().string(), std::ios::binary);
                    if (!file.write(static_cast<char const*>(buf), size)) {
                        AnsiString  msg{ "Could not extract resource " };
                        throw std::runtime_error(msg + "'" + RESOURCE_NAME + "' to '" + parser_path->path().string() + "'");
                    }
                    return true;
                });

    return parser_path;
}

TEST(AmcacheTablePluginTest, CompareWithAmcacheParser) {
    using namespace     boost;
    namespace           bp = boost::process;

    QueryData           data;
    AnsiStringArray     keys{   "ApplicationFile", "Application", "ApplicationShortcut",
                                "DevicePnp", "DriverBinary", "DeviceContainer", "DriverPackage",
                            };
    auto                env = this_process::environment();
    auto                row_cnt{ 5 };

    try {
        TempDir::Ptr    test_dir{ TempDir::create("amcache_test") };
        auto            parser = get_amcache_parser(test_dir);
        TempDir::Ptr    data_dir{ TempDir::create("test_reg") };
        int             res = bp::system(bp::exe = parser->path(),
                                       bp::args = { "-f", env["windir"].to_string() + "/appcompat/Programs/Amcache.hve",
                                                    "--csv", data_dir->path().string() });

        registryAndPluginInit();
        SQLiteDBManager::get()->init();

        for (auto const& key : keys) {
            AnsiString  cmd{ "select * from Inventory" + key + " limit " + std::to_string(row_cnt) + ";" };
            SQL         sql{ cmd };

            ASSERT_TRUE(sql.ok()) << key << " failure: " << sql.getMessageString();

            AnsiString  tail{ "_Amcache_" + plural(key) + ".csv" };
            
            dump(cmd, sql.rows());
            for (auto const& file : fs::directory_iterator(data_dir->path())) {
                FilePath const    & path{ file.path() };

                if (ends_with(path.string(), tail)) {
                    fs::ifstream    inp{ path };
                    AnsiString      data(fs::file_size(path), 0);

                    inp.read(&data[0], data.length());
                    compare(parse(data, row_cnt), sql.rows());
                }
            }
        }
    }
    catch (std::exception const& ex) {
        FAIL() << typeid(ex).name() << ": " << ex.what();
    }
}