// SyscacheTablePluginTest.cpp 
#include "stdafx.h"

#include <iostream>

#include <boost/process.hpp>

#include <osquery/registry_factory.h>
#include <osquery/database.h>
#include <osquery/sql.h>
#include <osquery/sdk.h>

#include <gflags/gflags.h>

#include "SyscacheTablePlugin.h"
#include "TempFiles.h"
#include "win_utils.h"

using namespace raven;
using namespace osquery;
using namespace osquery::tables;
namespace bp = boost::process;

REGISTER_EXTERNAL(SyscacheTablePlugin, "table", SyscacheTablePlugin::NAME);

namespace osquery {
    DECLARE_bool(disable_database);
    //CREATE_LAZY_REGISTRY(SQLPlugin, "sql");
}

namespace raven {
    using Name = AnsiString;
    using Value = AnsiString;
    using Row = std::map<Name, Value>;
}

namespace {
    void setUpEnvironment() {
        registryAndPluginInit();
        FLAGS_disable_database = true;
        DatabasePlugin::setAllowOpen(true);
        DatabasePlugin::initPlugin();
//        RegistryFactory::get().registry("sql")->add("sql", std::make_shared<SQLiteSQLPlugin>());
    }

    struct TestRegTable
    {
        AnsiString      _tmp_key_name;
        FilePath        _data_path;
        fs::ifstream    _data_stream;

        TestRegTable(AnsiString const& tmp_key_name, FilePath const& data_path)
            : _tmp_key_name{ tmp_key_name }
            , _data_path{ data_path }
            , _data_stream{ _data_path }
        {}

        void    export_hive(FilePath const& src) {
            static char const* EXPORT_HIVE_FMT[]{
                "Reg.exe load   HKLM\\%s %s\n",
                "Reg.exe query  HKLM\\%s\\DefaultObjectStore\\ObjectTable /s >%s\n",
                "Reg.exe unload HKLM\\%s\n"
            };
            static char const   BATCH_NAME[]{ "export_hive.bat" };

            FilePath            cmd{ _data_path.parent_path() / BATCH_NAME };

            {
                fs::ofstream    cmd_data(cmd);
                char            buf[1024];

                sprintf_s(buf, array_size(buf) - 1, EXPORT_HIVE_FMT[0], _tmp_key_name.c_str(), src.string().c_str());
                cmd_data << buf;
                sprintf_s(buf, array_size(buf) - 1, EXPORT_HIVE_FMT[1], _tmp_key_name.c_str(), _data_path.string().c_str());
                cmd_data << buf;
                sprintf_s(buf, array_size(buf) - 1, EXPORT_HIVE_FMT[2], _tmp_key_name.c_str());
                cmd_data << buf;
            }

            std::cout << "export " << src.string() << " to " << _data_path.string() << "\n";
            if (int result = bp::system(cmd.c_str())) {
                throw std::runtime_error("'" + cmd.string() + "' failed: exit code " + std::to_string(result));
            }

            _data_stream.open(_data_path);
        }

        Row& get_row(size_t row_no, Row& row) {
            char            buf[1024];
            AnsiString      lines[14];
            auto            get_last{ [](AnsiString const& s, char delim) {
                                            return s.substr(s.find_last_of(delim) + 1);
                                    } };
            auto            as_string{ [](AnsiString const& bin) {
                                            WideString  result;
                                            for (auto i{ 0 }; i < bin.length(); i += 4) {
                                                char    c1 = std::stoi(bin.substr(i, 2), 0, 16);
                                                char    c2 = std::stoi(bin.substr(i + 2, 2), 0, 16);

                                                result += wchar_t((c2 << 8) | c1);
                                            }
                                            return wide_2_ansi(result);
                                        } };

            row.clear();
            for (auto& line : lines) {
                _data_stream.getline(buf, array_size(buf) - 1);
                line = buf;
            }

            row["subkey"] = get_last(lines[1], '\\');
            row["_ObjectId_"] = get_last(lines[2], ' ');
            row["_ObjectLru_"] = get_last(lines[3], ' ');
            row["_FileId_"] = get_last(lines[4], ' ');
            row["_Usn_"] = get_last(lines[5], ' ');
            row["_UsnJournalId_"] = get_last(lines[6], ' ');
            row["AeFileID"] = as_string(get_last(lines[7], ' '));
            row["AeProgramID"] = as_string(get_last(lines[8], ' '));

            return row;
        }
    };

}

int main(int argc, char *argv[]) {
    //FilePath    inp{ "C:\\TEMP\\Syscache.hve" };
    //AnsiString  key{ "\\HKEY_LOCAL_MACHINE\\TempHive" /*"\\DefaultObjectStore\\ObjectTable"*/ };

    //if (argc > 1)
    //    key = argv[1];

    //std::cout << "Load '" << key << "' from '" << inp.string() << "'" << std::endl;

    try {
        //CRegKey     reg{ load_hive(inp) };
        setUpEnvironment();

        FilePath            syscache_path   { "C:\\System Volume Information\\Syscache.hve" };
        TempDir::Ptr        temp_dir        { TempDir::create("SyscacheTablePluginTest") };
        TempFile::Ptr       syscache_temp   { temp_dir->get_file("Syscache", "hve") };
        TempFile::Ptr       export_path     { temp_dir->get_file("Syscache", "dmp") };
        FilePath            target          { syscache_temp->path() };
        //auto                copy{ [&syscache_path, &target](AnsiString const& ext) {
        //                            FilePath    source{syscache_path.string() + ext};
        //                            copy_protected_file(R"(\\?\)" / source, target.string() + ext);
        //                        } };
        //copy("");
        //copy(".LOG1");
        //copy(".LOG2");
        using namespace std::literals::string_literals;
        TestRegTable        test_table      { "TempHive", export_path->path() };
        SyscacheTablePlugin plugin          { "syscache_table", "ObjectTable" };
        AnsiString          select          { "select * from "s + SyscacheTablePlugin::NAME + " where drive='C'" };
        SQL                 sql             { select };
        size_t              row_no          { 0 };
        raven::Row          test_row;

        if (!sql.ok())
            throw std::runtime_error(sql.getMessageString());

        test_table.export_hive(target);
        for (auto const& or_row_ptr : sql.rows()) {
            osquery::Row    or_row(or_row_ptr);

            test_table.get_row(row_no++, test_row);
            for (auto nv : test_row) {
                if (or_row.at(nv.first) != nv.second) {
                    std::cerr << nv.first << "=" << or_row.at(nv.first) << " mismatch to " << nv.second << "\n";
                }
            }
        }
    }
    catch (std::exception const& ex) {
        std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
        return 1;
    }

    return 0;
 }

