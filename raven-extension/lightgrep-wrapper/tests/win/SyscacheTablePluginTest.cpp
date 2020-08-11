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
    DECLARE_bool(planner);
}

namespace raven {
    using Name = AnsiString;
    using Value = AnsiString;
    using Row = std::map<Name, Value>;
}

namespace {
    void setUpEnvironment() {
        FLAGS_planner = true;
        registryAndPluginInit();
        FLAGS_disable_database = true;
        DatabasePlugin::setAllowOpen(true);
        DatabasePlugin::initPlugin();
    }

    void check_success(LSTATUS res, AnsiString const &err_msg) {
        if (ERROR_SUCCESS != res) {
            throw_last_error(err_msg);
        }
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
            : _reg_file     { reg_file }
            , _reg_loader   { reg_mount, _reg_file }
            , _columns      { columns }
        {
            _reg_mount = reg_mount + "\\DefaultObjectStore\\ObjectTable";
            check_success(_reg_key.Open(HKEY_LOCAL_MACHINE, LPCTSTR(_reg_mount.c_str())), "CRegKey::Open failed for '" + _reg_mount + "'");
        }

        Row& get_row(size_t row_no, Row& row) {
            char        name[2048];
            DWORD       name_len{ sizeof(name) - 1 };
            CRegKey     key;

            row.clear();

            check_success(_reg_key.EnumKey(DWORD(row_no), LPTSTR(name), &name_len, NULL), 
                          "CRegKey::EnumKey failed for '" + _reg_mount + "' on " + std::to_string(row_no) + " row");

            check_success(key.Open(_reg_key.m_hKey, LPTSTR(name), KEY_READ),
                                   "CRegKey::Open failed for '" + _reg_mount + "\\" + name + "' on " + std::to_string(row_no) + " row");

            for (auto const& col_def : _columns) {
                if (std::get<2>(col_def) & ColumnOptions::HIDDEN)
                    continue;

                AnsiString  col_name{ std::get<0>(col_def) };
                LPCTSTR     val_name = col_name.c_str();
                AnsiString  err_msg{ " failed for '" + _reg_mount + "\\" + name + "' @" + col_name + " on " + std::to_string(row_no) + " row" };
                DWORD       type, size;

                check_success(key.QueryValue(val_name, &type, NULL, &size), "CRegKey::QueryValue" + err_msg);

                TypedValue  tv{ type, size };

                switch (type)
                {
                    case REG_NONE:
                        break;
                    case REG_QWORD: {
                        check_success(key.QueryQWORDValue(val_name, *reinterpret_cast<ULONGLONG*>(tv._value.data())),
                                      "CRegKey::QueryQWORDValue" + err_msg);
                        break;
                    }
                    case REG_BINARY: {
                        ULONG       len = size;
                        check_success(key.QueryBinaryValue(val_name, tv._value.data(), &len), "CRegKey::QueryBinaryValue" + err_msg);
                        break;
                    }
                    case REG_SZ: {
                        ULONG       len = size;
                        check_success(key.QueryStringValue(val_name, LPTSTR(tv._value.data()), &len), "CRegKey::QueryStringValue" + err_msg);
                        break;
                    }
                    default:
                        throw std::runtime_error("str_value: uknown type " + std::to_string(type));
                }

                row[col_name] = wide_2_ansi({ tv._type == REG_BINARY ? tv.decode_16LE() : tv.str_value() });
            }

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

#ifndef DEVELOPMENT
        FilePath            syscache_path   { "C:\\System Volume Information\\Syscache.hve" };
        TempDir::Ptr        temp_dir        { TempDir::create("SyscacheTablePluginTest") };
        TempFile::Ptr       syscache_temp   { temp_dir->get_file("Syscache", "hve") };
        FilePath            target          { SyscacheTablePlugin::make_syscache_temp(syscache_path, syscache_temp->path()) };
#else
        FilePath            target{ "C:\\TEMP\\Syscache.hve" };
#endif // !DEVELOPMENT

        using namespace std::literals::string_literals;
        SyscacheTablePlugin plugin;
        AnsiString          select          { "select * from "s + SyscacheTablePlugin::NAME + " where (drive='C' and row_count=5);" };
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
                if (std::strcmp(or_row.at(nv.first).c_str(), nv.second.c_str())) {
                    std::cerr << nv.first << "=" << or_row.at(nv.first) << " mismatch to " << nv.second << "\n";
                }
            }
        }

        std::cout << "Done!\n";
    }
    catch (std::exception const& ex) {
        std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
        return 1;
    }

    return 0;
 }

