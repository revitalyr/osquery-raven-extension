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
#include "TypedValue.h"
#include "TempFiles.h"
#include "win_utils.h"

using namespace raven;
using namespace osquery;
using namespace osquery::tables;
namespace bp = boost::process;

REGISTER_EXTERNAL(SyscacheTablePlugin, "table", SyscacheTablePlugin::NAME);

namespace osquery {
    DECLARE_bool(disable_database);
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
    }

    struct Cmd
    {
        AnsiString  _start;
        AnsiString  _stop;

        Cmd(AnsiString const& start, AnsiString const& stop)
            : _start{ start }
            , _stop{ stop }
        {
            bp::system(_start);
        }
        ~Cmd() {
            bp::system(_stop);
        }
    };

    struct RegCmd : public Cmd {
        RegCmd(AnsiString const& reg_mount, FilePath const& path)
            : Cmd("reg.exe load HKLM\\" + reg_mount + " " + path.string(),
                "reg.exe unload HKLM\\" + reg_mount)
        {}
    };

    struct TestRegTable
    {
        AnsiString      _reg_mount;
        FilePath        _reg_file;
        RegCmd          _reg_loader;
        CRegKey         _reg_key;
        TableColumns    _columns;

        TestRegTable(AnsiString const& reg_mount, FilePath const& reg_file, TableColumns const & columns)
            : _reg_mount    { reg_mount }
            , _reg_file     { reg_file }
            , _reg_loader   { reg_mount, _reg_file }
            , _columns      { _columns }
        {
            if (ERROR_SUCCESS != _reg_key.Open(HKEY_LOCAL_MACHINE, LPCTSTR(_reg_mount.c_str()))) {
                throw_last_error("CRegKey::Open failed for '" + _reg_mount + "'");
            }
        }

        Row& get_row(size_t row_no, Row& row) {
            char        name[2048];
            DWORD       name_len{ sizeof(name) - 1 };

            row.clear();

            if (ERROR_SUCCESS != _reg_key.EnumKey(DWORD(row_no), LPTSTR(name), &name_len, NULL))
                throw_last_error("CRegKey::EnumKey failed for '" + _reg_mount + "' on " + std::to_string(row_no) + " row");

            for (auto const& col_def : _columns) {
                AnsiString  col_name{ std::get<0>(col_def) };
                TypedValue  tv;

                switch (DWORD type = std::get<1>(col_def))
                {
                    case REG_NONE:
                        break;
                    case REG_QWORD: {
                        tv._value.resize(sizeof(ULONGLONG));
                        if (ERROR_SUCCESS != _reg_key.QueryQWORDValue(LPCTSTR(col_name.c_str()), *reinterpret_cast<ULONGLONG*>(tv._value.data())))
                            throw_last_error("CRegKey::QueryQWORDValue failed for '" + _reg_mount + "' on " + std::to_string(row_no) + " row");
                        break;
                    }
                    default:
                        throw std::runtime_error("str_value: uknown type " + std::to_string(type));
                }
            }
            /*
            row["subkey"] = get_last(lines[1], '\\');
            row["_ObjectId_"] = get_last(lines[2], ' ');
            row["_ObjectLru_"] = get_last(lines[3], ' ');
            row["_FileId_"] = get_last(lines[4], ' ');
            row["_Usn_"] = get_last(lines[5], ' ');
            row["_UsnJournalId_"] = get_last(lines[6], ' ');
            row["AeFileID"] = as_string(get_last(lines[7], ' '));
            row["AeProgramID"] = as_string(get_last(lines[8], ' '));
            */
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
        FilePath            target          { syscache_temp->path() };
        auto                copy            { [&syscache_path, &target](AnsiString const& ext) {
                                                FilePath    source{syscache_path.string() + ext};
                                                copy_protected_file(R"(\\?\)" / source, target.string() + ext);
                                            } };
        copy("");
        copy(".LOG1");
        copy(".LOG2");
#ifdef DEVELOPMENT
        temp_dir.release();
#endif // !DEVELOPMENT

        using namespace std::literals::string_literals;
        SyscacheTablePlugin plugin;
        AnsiString          select          { "select * from "s + SyscacheTablePlugin::NAME + " where drive='C' limit 5" };
        SQL                 sql             { select };
        size_t              row_no          { 0 };
        TestRegTable        test_table      { "TempHive", target, plugin.columns() };
        raven::Row          test_row;

        if (!sql.ok())
            throw std::runtime_error(sql.getMessageString());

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

