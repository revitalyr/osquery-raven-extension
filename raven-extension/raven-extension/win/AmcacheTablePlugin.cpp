//AmcacheTablePlugin.cpp
#include "stdafx.h"
#include "AmcacheTablePlugin.h"

#include <boost/process.hpp>
#include <boost/algorithm/string.hpp>

#include <osquery/sql/dynamic_table_row.h>
#include <glog/logging.h>

#include "TypedValue.h"
#include "win_utils.h"
#include "helpers.h"

using namespace raven_ns;

namespace {
    using       string_utils::to_unicode;
    using       string_utils::from_unicode;

    inline FilePath get_env(AnsiString const & env_name, FilePath const &def_val) {
        for (auto it : boost::this_process::environment()) {
            if (boost::iequals(it.get_name(), env_name)) {
                return it.to_string();
            }
        }

        return def_val;
    }

    inline AnsiString   get_value(CRegKey const & ckey, std::pair<std::wstring, DWORD> const & val_def) {
        CRegKey       & key{ const_cast<CRegKey&>(ckey) };
        ULONG           size{ 0 };

        if (auto err = key.QueryValue(val_def.first.c_str(), nullptr, nullptr, &size) == ERROR_SUCCESS) {
            TypedValue  tv{ val_def.second, size + 1 };

            if (auto err = key.QueryValue(val_def.first.c_str(), nullptr, tv._value.data(), &size) == ERROR_SUCCESS) {
                WideString  value{ tv._type == REG_BINARY ? tv.decode_16LE() : tv.str_value() };

                return from_unicode(value);
            }
            else
                throw std::runtime_error(error_2_string("QueryValue get value", err));
        }
        else
            throw std::runtime_error(error_2_string("QueryValue get size", err));
    }

    CRegKey   open_key(CRegKey const &parent, WideString const& key_name, AnsiString const& err_title) {
        HKEY    hKey = NULL;

      if(auto err = RegOpenKeyExW(parent, key_name.c_str(), 0, KEY_READ, &hKey);
              err != ERROR_SUCCESS)
            throw std::runtime_error(error_2_string(err_title + from_unicode(key_name), err));

      return CRegKey(hKey);
    }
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
            throw std::runtime_error("AmcacheTablePlugin: unexpected value type: " + std::to_string(reg_type));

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
        void enum_values(CRegKey const& key, WideString const & key_name, 
                        std::function<void (WideString const & valueName, DWORD valueType)> functor) {
            DWORD       valueCount = 0;
            DWORD       maxValueNameLen = 0;

            if (auto err = ::RegQueryInfoKeyW(key, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 
                                                &valueCount, &maxValueNameLen,
                                                nullptr, nullptr, nullptr);
                     err != ERROR_SUCCESS)
                throw std::runtime_error(status_2_string("RegQueryInfoKeyW " + from_unicode(key_name), err));

                if (valueCount > 0) {
                    auto nameBuffer = std::make_unique<wchar_t[]>(++maxValueNameLen);

                    for (DWORD index = 0; index < valueCount; index++) {
                        DWORD   valueNameLen = maxValueNameLen;
                        DWORD   valueType = 0;

                        if(auto err = ::RegEnumValueW(key, index, nameBuffer.get(), &valueNameLen, nullptr, &valueType, nullptr, nullptr); 
                                err != ERROR_SUCCESS)
                            throw std::runtime_error(status_2_string(
                                                            StreamFormat() << "RegEnumValueW " << from_unicode(key_name) << " at " << index, err));

                        functor(WideString(nameBuffer.get(), valueNameLen), valueType);
                    }
                }
        }

        enum class ESubKeys {All, First};
        void enum_sub_keys(CRegKey const& key, WideString const & key_name, ESubKeys mode,
                            std::function<void (CRegKey const& subkey, WideString const & subkey_name)> functor) {
            DWORD       subKeyCount{ 0 };
            DWORD       maxSubKeyNameLen{ 0 };

            if(auto err = RegQueryInfoKeyW(key, nullptr, nullptr, nullptr,
                                              &subKeyCount, &maxSubKeyNameLen,
                                              nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
                    err != ERROR_SUCCESS)
                throw std::runtime_error(status_2_string("RegQueryInfoKeyW " + from_unicode(key_name), err));

            if (subKeyCount > 0) {
                auto    nameBuffer = std::make_unique<wchar_t[]>(++maxSubKeyNameLen);

                for (DWORD index = 0; index < subKeyCount; index++) {
                    DWORD       subKeyNameLen = maxSubKeyNameLen;

                    if(auto err = RegEnumKeyExW(key, index, nameBuffer.get(), &subKeyNameLen, nullptr, nullptr, nullptr, nullptr);
                            err != ERROR_SUCCESS)
                        throw std::runtime_error(status_2_string("RegEnumKeyExW " + from_unicode(key_name), err));

                    WideString  subkey_name{ nameBuffer.get(), subKeyNameLen };
                    CRegKey     subkey(open_key(key, subkey_name, "enum_sub_keys: Open "));

                    functor(subkey, subkey_name);

                    if (mode == ESubKeys::First)
                        break;
                }
            }
        }

        AmcacheTablePlugin::AmcacheTablePlugin(AnsiString const& table_name, AnsiString const& hive) 
            : _hive{ hive }
        {
            DLOG(INFO) << "AmcacheTablePlugin(" << table_name << ", " << hive << ")";
            setName(table_name);
        }

        Status AmcacheTablePlugin::setUp() {
            DLOG(INFO) << "AmcacheTablePlugin::setUp: " << getName() << ", " << _hive;
            FilePath        path { get_env("WINDIR", "C:\\WINDOWS") / R"(appcompat\Programs\Amcache.hve)" };
            AnsiString      key{ R"(\Registry\A\)" };

            if (!_columns.empty())
                return Status::success();

            try {
                _reg_key.Attach(load_hive(path, key).Detach());

                WideString  key_name{ L"Root\\" + to_unicode(_hive) };
                CRegKey     key{ open_key(_reg_key, key_name, "setUp: Open ") };

                enum_values(key, key_name, [this](WideString const& valueName, DWORD valueType) { 
                                                    add_column(valueName, valueType); 
                                                  });
                enum_sub_keys(key, key_name, ESubKeys::First,
                                    [this](CRegKey const& subkey, WideString const& subkey_name) {
                                            enum_values(subkey, subkey_name, [this](WideString const& valueName, DWORD valueType) { 
                                                add_column(valueName, valueType); 
                                            });
                                     });

                if (!_columns.empty()) {
                    add_column(L"KeyName", REG_SZ);
                    if(_hive == "InventoryApplicationFile")
                        add_column(L"IsOsComponent", REG_DWORD);
                }
            }
            catch (std::exception const& ex) {
                Status      result{ kStatusException, StreamFormat() << typeid(ex).name() << ": " << ex.what() << " (path=" << path.string() << ")" };
                LOG(ERROR) << "AmcacheTablePlugin::setUp: " << result.toString();
                return result;
            }

            return Status::success();
        }

        void AmcacheTablePlugin::add_column(WideString const& name, DWORD reg_type) {
            AnsiString  col_name{ from_unicode(name) };
            for (auto col : _columns) {
                if (std::get<0>(col) == col_name)
                    return;
            }

            //DLOG(INFO) << from_unicode(name) << " reg_type: " << reg_type;
            _columns.push_back(std::make_tuple(col_name,
                               reg_to_col_type(reg_type),
                               ColumnOptions::DEFAULT));
        }

        TableColumns AmcacheTablePlugin::columns() const {
            if (_columns.empty())
                const_cast<AmcacheTablePlugin&>(*this).setUp();

            return _columns;
        }

        TableRows AmcacheTablePlugin::generate(QueryContext& request) {
            WideString    key_name{ L"Root\\" + to_unicode(_hive) };
            CRegKey       key{ open_key(_reg_key, key_name, "generate: Open ") };
            TableRows     results;

            //DLOG(INFO) << "AmcacheTablePlugin::generate: " << to_string(request);

            try {
                enum_sub_keys(key, key_name, ESubKeys::All, 
                                [this, &key, &key_name, &results]
                                (CRegKey const& subkey, WideString const& subkey_name) {
                    auto    row = make_table_row();

                    row["KeyName"] = from_unicode(subkey_name);

                    enum_values(key, key_name, 
                                [this, &row, &key]
                                (WideString const& valueName, DWORD valueType) { 
                                    row[from_unicode(valueName)] = get_value(key, {valueName, valueType});
                                });

                    enum_values(subkey, subkey_name, 
                                [this, &row, &subkey]
                                (WideString const& valueName, DWORD valueType) { 
                                    row[from_unicode(valueName)] = get_value(subkey, {valueName, valueType});
                                });

                    results.push_back(std::move(row));
               });
            }
            catch (std::exception const& ex) {
                AnsiString  msg{ typeid(ex).name() };

                LOG(ERROR) << "AmcacheTablePlugin::generate: " << ((msg += ": ") += ex.what());
            }

            return results;
        }
    }
}
