//AmcacheTablePlugin.cpp
#include "stdafx.h"
#include "AmcacheTablePlugin.h"

#include <winternl.h>

#include <boost/locale.hpp>
#include <boost/dll/import.hpp>

#include <osquery/sql/dynamic_table_row.h>
#include <osquery/registry_factory.h>
#include <glog/logging.h>

namespace {
        //https://github.com/processhacker/processhacker/blob/master/phnt/include/ntregapi.h
    NTSYSCALLAPI
    NTSTATUS(NTAPI NtLoadKeyEx) (
        _In_ POBJECT_ATTRIBUTES TargetKey,
        _In_ POBJECT_ATTRIBUTES SourceFile,
        /*_In_*/ ULONG          Flags,
        _In_opt_ HANDLE         TrustClassKey,
        _In_opt_ HANDLE         Event,
        _In_opt_ ACCESS_MASK    DesiredAccess,
        _Out_opt_ PHANDLE       RootHandle,
        _Out_opt_ PIO_STATUS_BLOCK IoStatus
    );

    #define init_unicode_string(us_ptr, wide_str) { (us_ptr)->Length = \
                                                    (us_ptr)->MaximumLength = USHORT(wide_str.length() * sizeof(wchar_t));  \
                                                    (us_ptr)->Buffer = PWSTR(wide_str.c_str()); }
    struct ObjectAttributes {
        OBJECT_ATTRIBUTES   _oa;
        UNICODE_STRING      _us;
        WideString          _data;

        ObjectAttributes(WideString const& data)
            : _data{ data }
        {
            init_unicode_string(&_us, _data);
            InitializeObjectAttributes(&_oa, &_us, OBJ_CASE_INSENSITIVE, 0, 0);
        }
    };

    enum class LoadKeyFlags
    {
        None            = 0,
        AppKey          = 0x10,
        Exclusive       = 0x20,
        Unknown800      = 0x800,
        ReadOnly        = 0x2000,
    };

    using       NtLoadKeyEx_t = decltype(NtLoadKeyEx);
    using       boost::dll::load_mode::search_system_folders;

    inline WideString  ansi_2_wide(AnsiString const& s) {
        return boost::locale::conv::utf_to_utf<wchar_t>(s);
    }

    inline AnsiString  wide_2_ansi(WideString const& s) {
        return boost::locale::conv::utf_to_utf<char>(s);
    }

    inline AnsiString   get_value(winreg::RegKey const& key, std::pair<std::wstring, DWORD> const & val_def) {
        switch (val_def.second) {
            case REG_SZ: [[fallthrough]];
            case REG_EXPAND_SZ:             return wide_2_ansi(key.GetStringValue(val_def.first));
            case REG_DWORD_LITTLE_ENDIAN:   return std::to_string(key.GetDwordValue(val_def.first));
            case REG_QWORD:                 return std::to_string(key.GetQwordValue(val_def.first));
        }

        return "???Type=" + std::to_string(val_def.second);
    }

    template <typename A>
    inline typename std::enable_if <std::is_array<A>::value, DWORD>::type
        array_size(const A&) {
        return std::extent<A>::value;
    }

    AnsiString  status_2_string(AnsiString const& title, long err) {
        AnsiString  result;
        DWORD       dwLangId{ MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL) };
        LPSTR       szMessage = NULL;
        char        buf[1024] = { 0 };

        snprintf(buf, array_size(buf) - 1, "error 0x%08X (%ld): ", err, err);
        result = title + ": " + buf;

        if ( FormatMessage( FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_FROM_HMODULE,
                            LoadLibrary("NTDLL.DLL"), err, dwLangId, (LPSTR)&szMessage, 0, nullptr) > 0) {
            AnsiString  s = szMessage;
            LocalFree(szMessage);
            result += s;
        }

        return result;
    }

    NTSTATUS    RegLoadKeyEx(HKEY               * h_key,
                             AnsiString const   & key = "",
                             fs::path const     & path = R"(C:\WINDOWS\appcompat\Programs\Amcache.hve)") {
        auto                NtLoadKeyEx = boost::dll::import<NtLoadKeyEx_t>("ntdll.dll", "NtLoadKeyEx", search_system_folders);
        HANDLE              keyHandle;
        IO_STATUS_BLOCK     iosb;
        ObjectAttributes    target_key(LR"(\Registry\A\)" + ansi_2_wide(key));
        ObjectAttributes    source_file(LR"(\??\)" + path.wstring());
        ULONG               flags =   static_cast<ULONG>(LoadKeyFlags::AppKey)
                                    | static_cast<ULONG>(LoadKeyFlags::ReadOnly);
        ACCESS_MASK         desired_access =  FILE_READ_DATA
                                            | GENERIC_READ
                                            | KEY_QUERY_VALUE
                                            | KEY_ENUMERATE_SUB_KEYS
                                            | KEY_READ;
        auto                status = NtLoadKeyEx(   &target_key._oa,    //TargetKey
                                                    &source_file._oa,   //SourceFile
                                                    flags,              //Flags
                                                    nullptr,            //TrustClassKey
                                                    nullptr,            //Event
                                                    desired_access,     //DesiredAccess
                                                    &keyHandle,         //RootHandle
                                                    &iosb);             //IoStatus
        *h_key = static_cast<HKEY>(keyHandle);

        return status; 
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

        AmcacheTablePlugin::AmcacheTablePlugin(AnsiString const& table_name, AnsiString const& hive) 
            : _hive{ hive }
        {
            DLOG(INFO) << "AmcacheTablePlugin(" << table_name << ", " << hive << ")";
            setName(table_name);
        }

        Status AmcacheTablePlugin::setUp() {
            DLOG(INFO) << "AmcacheTablePlugin::setUp: " << getName() << ", " << _hive;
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
                
                LOG(ERROR) << "AmcacheTablePlugin::setUp: " << result.toString();
                return result;
            }

            return Status::success();
        }

        void AmcacheTablePlugin::add_column(WideString const& name, DWORD reg_type) {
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

        TableColumns AmcacheTablePlugin::columns() const {
            if (_columns.empty())
                const_cast<AmcacheTablePlugin&>(*this).setUp();

            return _columns;
        }

        TableRows AmcacheTablePlugin::generate(QueryContext& request) {
            WideString      key_name{ L"Root\\" + ansi_2_wide(_hive) };
            winreg::RegKey  key{ _reg_key.Get(), key_name };
            TableRows       results;

            DLOG(INFO) << "AmcacheTablePlugin::generate: " << to_string(request);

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

                LOG(ERROR) << "AmcacheTablePlugin::generate: " << ((msg += ": ") += ex.what());
            }

            return results;
        }
    }

/*
    #define AMCACHE_TABLE( table_name )  \
            struct table_name  : public tables::AmcacheTablePlugin { \
                                table_name() \
                                    : tables::AmcacheTablePlugin(#table_name) {} \
            }; \
            REGISTER(table_name, "table", #table_name);

    AMCACHE_TABLE(InventoryApplicationFile);
    AMCACHE_TABLE(InventoryApplication);
    AMCACHE_TABLE(InventoryApplicationShortcut);
    AMCACHE_TABLE(InventoryDevicePnp);
    AMCACHE_TABLE(InventoryDriverBinary);
    AMCACHE_TABLE(InventoryDeviceContainer);
    AMCACHE_TABLE(InventoryDriverPackage);
*/
}
