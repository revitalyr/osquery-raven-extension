//SyscacheTablePlugin.cpp
#include "stdafx.h"
#include "SyscacheTablePlugin.h"

#include <boost/locale.hpp>
#include <boost/dll/import.hpp>

#include <osquery/sql/dynamic_table_row.h>
#include <osquery/registry_factory.h>
#include <glog/logging.h>

#include "win_utils.h"

namespace {

}

namespace osquery {

    inline ColumnType  reg_to_col_type(DWORD reg_type) {
        ColumnType type{ ((reg_type == REG_EXPAND_SZ) || (reg_type == REG_SZ)
                        ? TEXT_TYPE
                        : reg_type == REG_DWORD_LITTLE_ENDIAN
                        ? BIGINT_TYPE
                        : reg_type == REG_QWORD
                        ? UNSIGNED_BIGINT_TYPE
                        : UNKNOWN_TYPE) };

        if (type == UNKNOWN_TYPE)
            throw std::runtime_error("SyscacheTablePlugin: unexpected value type: " + std::to_string(reg_type));

        return type;
    }

    inline AnsiString to_string(QueryContext const& request) {
        AnsiString      result;

        for (auto const& constraint : request.constraints) {
            result += constraint.first + ": ";
            for (auto const& item : constraint.second.getAll()) {
                result += item.op + " " + item.expr;
            }
            result += "\n";
        }

        return result;
    }

    namespace tables {

        SyscacheTablePlugin::SyscacheTablePlugin(AnsiString const& table_name, AnsiString const& hive) 
            : _hive{ hive }
        {
            DLOG(INFO) << "SyscacheTablePlugin(" << table_name << ", " << hive << ")";
            setName(table_name);
        }

        Status SyscacheTablePlugin::setUp() {
            DLOG(INFO) << "SyscacheTablePlugin::setUp: " << getName() << ", " << _hive;
            try {
                HKEY  h_key;

                if (auto status = RegLoadKeyEx(&h_key)) {
                    throw std::runtime_error(status_2_string("RegLoadKeyEx", status));
                }

                _reg_key = winreg::RegKey(h_key);

                WideString      key_name{ L"Root\\" + ansi_2_wide(_hive) };
                winreg::RegKey  key{ _reg_key.Get(), key_name };
                DWORD           subKeyCount = 0;
                DWORD           maxSubKeyNameLen = 0;
                LONG            retCode = ::RegQueryInfoKeyW(key.Get(),
                                                             nullptr,    // no user-defined class
                                                             nullptr,    // no user-defined class size
                                                             nullptr,    // reserved
                                                             &subKeyCount,
                                                             &maxSubKeyNameLen,
                                                             nullptr,    // no subkey class length
                                                             nullptr,    // no value count
                                                             nullptr,    // no value name max length
                                                             nullptr,    // no max value length
                                                             nullptr,    // no security descriptor
                                                             nullptr     // no last write time
                );

                if (retCode != ERROR_SUCCESS)
                    throw winreg::RegException(retCode, "RegQueryInfoKeyW failed");

                for (auto val : key.EnumValues())
                    add_column(val.first, val.second);

                if (subKeyCount > 0) {
                    auto            nameBuffer = std::make_unique<wchar_t[]>(++maxSubKeyNameLen);
                    DWORD           subKeyNameLen = maxSubKeyNameLen;

                    retCode = ::RegEnumKeyExW(key.Get(), 0, nameBuffer.get(), &subKeyNameLen, nullptr, nullptr, nullptr, nullptr);
                    if (retCode != ERROR_SUCCESS)
                        throw winreg::RegException(retCode, "Cannot enumerate subkeys: RegEnumKeyExW failed.");

                    WideString      subkey_name{ nameBuffer.get(), subKeyNameLen };
                    winreg::RegKey  subkey(key.Get(), subkey_name);

                    for (auto const& val : subkey.EnumValues())
                        add_column(val.first, val.second);
                }

                if (!_columns.empty())
                    add_column(L"KeyName", REG_SZ);
            }
            catch (std::exception const& ex) {
                AnsiString  msg{ typeid(ex).name() };
                Status      result{ kStatusException, (msg += ": ") += ex.what() };
                
                LOG(ERROR) << "SyscacheTablePlugin::setUp: " << result.toString();
                return result;
            }

            return Status::success();
        }

        void SyscacheTablePlugin::add_column(WideString const& name, DWORD reg_type) {
            AnsiString  col_name{ wide_2_ansi(name) };
            for (auto col : _columns) {
                if (std::get<0>(col) == col_name)
                    return;
            }

            DLOG(INFO) << wide_2_ansi(name) << " reg_type: " << reg_type;
            _columns.push_back(std::make_tuple(col_name,
                               reg_to_col_type(reg_type),
                               ColumnOptions::DEFAULT));
        }

        TableColumns SyscacheTablePlugin::columns() const {
            if (_columns.empty())
                const_cast<SyscacheTablePlugin&>(*this).setUp();

            return _columns;
        }

        TableRows SyscacheTablePlugin::generate(QueryContext& request) {
            WideString      key_name{ L"Root\\" + ansi_2_wide(_hive) };
            winreg::RegKey  key{ _reg_key.Get(), key_name };
            TableRows       results;

            DLOG(INFO) << "SyscacheTablePlugin::generate: " << to_string(request);

            try {
                for (auto const& subkey_name : key.EnumSubKeys()) {
                    winreg::RegKey  subkey(key.Get(), subkey_name);
                    auto            r = make_table_row();

                    for (auto const& val : key.EnumValues()) {
                        r[wide_2_ansi(val.first)] = get_value(key, val);
                    }

                    r["KeyName"] = wide_2_ansi(subkey_name);

                    for (auto const& val : subkey.EnumValues()) {
                        r[wide_2_ansi(val.first)] = get_value(subkey, val);
                    }

                    results.push_back(std::move(r));
                }
            }
            catch (std::exception const& ex) {
                AnsiString  msg{ typeid(ex).name() };

                LOG(ERROR) << "SyscacheTablePlugin::generate: " << ((msg += ": ") += ex.what());
            }

            return results;
        }
    }
}
