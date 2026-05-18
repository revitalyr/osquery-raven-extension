// SyscacheTablePluginTest.cpp 
#include "tests_pch.h"

#include <iostream>

#include <boost/process.hpp>

#include <osquery/registry_factory.h>
#include <osquery/database.h>
#include <osquery/sql.h>
#include <osquery/sdk/sdk.h>

#include <gtest/gtest.h>
#include <gflags/gflags.h>

#include "SyscacheTablePlugin.h"
#include "TypedValue.h"
#include "TempFiles.h"
#include "OsQueryClient.h"
#include "bin_obj.h"
#include "helpers.h"

#define GetMessage(x,y,z,w) 1   //due ATL's RunMessageLoop()
#include "win_utils.h"

using namespace raven_ns;
using namespace osquery;
using namespace osquery::tables;
namespace bp = boost::process;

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
    char const      TEMP_REG_MOUNT[]{ "TempHive" };

    inline AnsiString get_select_cmd(AnsiString const& path, size_t max_row_cnt = 5) {
        return AnsiString("select * from ") + SyscacheTablePlugin::NAME 
                        + " where (path='" + path
                        + "' and row_count=" + std::to_string(max_row_cnt) + ");";
    }

    void check_success(LSTATUS res, AnsiString const &err_msg) {
        ASSERT_EQ(ERROR_SUCCESS, res) << error_2_string (err_msg, ::GetLastError());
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
            : Cmd(  "reg.exe load HKLM\\" + reg_mount + " " + path.string(),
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
                LPCTSTR     val_name = TO_TCHAR(col_name.c_str());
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

struct SyscacheTablePluginTest
    : public OsQueryClient
    , public ::testing::Test
{
    void SetUp() override {
		OsQueryClient::SetUp();

		CRegKey         tmp_key;
		AnsiString      reg_mount{ TEMP_REG_MOUNT };

		while (ERROR_SUCCESS == tmp_key.Open(HKEY_LOCAL_MACHINE, LPCTSTR(reg_mount.c_str()))) {
			if (bp::system("reg.exe unload HKLM\\" + reg_mount) != 0)
				break;
		}
		//FLAGS_planner = true;
	}

	TempFile::Ptr extract_syscache(TempDir::Ptr& test_dir) {
		TempFile::Ptr parser_path{ test_dir->get_file("Syscache", "hve") };

		res_to_file("syscache_hve", [&parser_path](void* buf, size_t size) -> bool {
			std::ofstream   file(parser_path->path().string(), std::ios::binary);
			if (!file.write(static_cast<char const*>(buf), size)) {
				AnsiString  msg{ "Could not extract resource " };
				throw std::runtime_error(msg + "'syscache_hve' to '" + parser_path->path().string() + "'");
			}
			return true;
		});

		return parser_path;
	}
};

TEST_F(SyscacheTablePluginTest, CompareWithTempHive) {
    try {
        TempDir::Ptr        temp_dir        { TempDir::create("SyscacheTablePluginTest") };
        TempFile::Ptr       syscache_temp   { extract_syscache(temp_dir) };
        FilePath            target          { syscache_temp->path() };

        using namespace std::literals::string_literals;
        SyscacheTablePlugin plugin;
        AnsiString          sql         { get_select_cmd(target.string(), 10) };
        Rows                or_rows;
        Status              st          { osq_client().query(sql, or_rows) };

        ASSERT_TRUE(st.ok()) << st.getMessage() << " (sql: '" << sql << "')";

        size_t              row_no      { 0 };
        TestRegTable        test_table  { TEMP_REG_MOUNT, target, plugin.columns() };
        raven::Row          test_row;

        for (auto const& or_row_ptr : or_rows) {
            osquery::Row    or_row(or_row_ptr);

            test_table.get_row(row_no++, test_row);
            EXPECT_EQ(or_row.size(), test_row.size());

            for (auto nv : test_row) {
                int         cmp_res = std::strcmp(or_row.at(nv.first).c_str(), nv.second.c_str());

                EXPECT_EQ(cmp_res, 0) << nv.first << "=" << or_row.at(nv.first) << " mismatch to " << nv.second;
            }
        }
    }
    catch (std::exception const& ex) {
        FAIL() << typeid(ex).name() << ": " << ex.what();
    }
 }

