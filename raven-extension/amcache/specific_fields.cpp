// specific_fields.cpp
//
#define _AMD64_
#define _WIN32_WINNT	0x0A00
#define WIN32_LEAN_AND_MEAN
#include <winternl.h>

#include <string>
#include <iostream>

#include <boost/filesystem.hpp>
#include <boost/locale.hpp>
#include <boost/dll/import.hpp>

#include "WinReg/WinReg.hpp"

namespace fs = boost::filesystem;

namespace {
    using	    AnsiString = std::string;
    using	    WideString = std::wstring;

    AnsiString  kApplicationHive{ "HKEY_APPLICATION_HIVE" };
    int         kWinRegistryError{ 1234 };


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
	    											(us_ptr)->MaximumLength = USHORT(wide_str.length() * sizeof(wchar_t));	\
		    										(us_ptr)->Buffer = PWSTR(wide_str.c_str()); }
    struct ObjectAttributes {
        OBJECT_ATTRIBUTES	_oa;
        UNICODE_STRING		_us;
        WideString			_data;

        ObjectAttributes(WideString const& data)
            : _data{ data }
        {
            init_unicode_string(&_us, _data);
            InitializeObjectAttributes(&_oa, &_us, OBJ_CASE_INSENSITIVE, 0, 0);
        }
    };

    enum class LoadKeyFlags
    {
        None = 0,
        AppKey = 0x10,
        Exclusive = 0x20,
        Unknown800 = 0x800,
        ReadOnly = 0x2000,
    };

    using	    NtLoadKeyEx_t = decltype(NtLoadKeyEx);
    using	    boost::dll::load_mode::search_system_folders;

    WideString  ansi_2_wide(AnsiString const& s) {
        return boost::locale::conv::utf_to_utf<wchar_t>(s);
    }

    AnsiString  wide_2_ansi(WideString const& s) {
        return boost::locale::conv::utf_to_utf<char>(s);
    }

    template <typename A>
    inline typename std::enable_if <std::is_array<A>::value, DWORD>::type
    array_size(const A&) {
        return std::extent<A>::value;
    }

    AnsiString  status_2_string(AnsiString const& title, long err) {
        AnsiString  result;
        DWORD       dwLangId{ MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL) };
        LPWSTR      szMessage = NULL;
        char        buf[1024] = { 0 };

        snprintf(buf, array_size(buf) - 1, "error 0x%08X (%ld): ", err, err);
        result = title + ": " + buf;

        if (FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_FROM_HMODULE,
            LoadLibrary(L"NTDLL.DLL"), err, dwLangId, (LPWSTR)&szMessage, 0, nullptr) > 0) {
            WideString  s = szMessage;
            LocalFree(szMessage);
            result += wide_2_ansi(s);
        }

        return result;
    }

    NTSTATUS    RegLoadKeyEx(HKEY* h_key,
                            AnsiString const& key = "",
                            fs::path const& path = R"(C:\WINDOWS\appcompat\Programs\Amcache.hve)") {
                            auto	            NtLoadKeyEx = boost::dll::import<NtLoadKeyEx_t>("ntdll.dll", "NtLoadKeyEx", search_system_folders);
                            HANDLE              keyHandle;
                            IO_STATUS_BLOCK		iosb;
                            ObjectAttributes	target_key(LR"(\Registry\A\)" + ansi_2_wide(key));
                            ObjectAttributes	source_file(LR"(\??\)" + path.wstring());
        ULONG               flags =   static_cast<ULONG>(LoadKeyFlags::AppKey)
                                    | static_cast<ULONG>(LoadKeyFlags::ReadOnly);
        ACCESS_MASK         desired_access =  FILE_READ_DATA
                                            | GENERIC_READ
                                            | KEY_QUERY_VALUE
                                            | KEY_ENUMERATE_SUB_KEYS
                                            | KEY_READ;
        auto                status = NtLoadKeyEx(&target_key._oa,	//TargetKey
                                                &source_file._oa,	//SourceFile
                                                flags,				//Flags
                                                nullptr,			//TrustClassKey
                                                nullptr,			//Event
                                                desired_access,		//DesiredAccess
                                                &keyHandle,			//RootHandle
                                                &iosb);				//IoStatus
        *h_key = static_cast<HKEY>(keyHandle);

        return status;
    }
}

using namespace winreg;

inline WideString   get_value(RegKey const& key, WideString const & val_name, DWORD val_type) {
    switch (val_type) {
        case REG_SZ:                    [[fallthrough]];
        case REG_EXPAND_SZ:             return key.GetStringValue(val_name);
        case REG_DWORD_LITTLE_ENDIAN:   return std::to_wstring(key.GetDwordValue(val_name));
    }
    
    return L"Type=" + std::to_wstring(val_type);
}

void    dump(RegKey const& parent, WideString const& subkey, size_t level, size_t max_keys = 10) {
    RegKey      sub(parent.Get(), subkey);
    WideString  offs(level * 2, L' ');
    size_t      cnt{ 0 };

    for (auto const& subkey_name : sub.EnumSubKeys()) {
        if (cnt == 0)
            std::wcout << offs << L"subkey: " << subkey << std::endl;

        std::wcout << offs << subkey_name << std::endl;
        RegKey  subkey(sub.Get(), subkey_name);

        for (auto const& val : subkey.EnumValues()) {
            std::wcout << offs << L" " << val.first << L": '" 
                        << get_value (subkey, val.first, val.second) << L"'" << std::endl;
        }

        if ((level > 1) && (++cnt > max_keys))
            break;

        dump(sub, subkey_name, level + 1, max_keys);
    }

    std::wcout << std::endl;
}

int main() {
    HKEY        h_key;

    try {
        if (auto status = RegLoadKeyEx(&h_key, "")) {
            std::cerr << status_2_string("NtLoadKeyEx", status);
            return 1;
        }
        else {
            WideString  key{ L"Root\\InventoryApplication" };
            WideString  val{ L"BundleManifestPath" };
            RegKey      root{ h_key };
            RegKey      app{ root.Get(), key };

            for (auto const& subkey_name : app.EnumSubKeys()) {
                RegKey  subkey(app.Get(), subkey_name);

                std::wcout << std::endl << subkey_name << std::endl;
                for (auto const& val : subkey.EnumValues()) {
                    std::wcout << L"  " << val.first << L": '"
                        << get_value(subkey, val.first, val.second) << L"'" << std::endl;
                }
            }

            //std::wcout << "root's subkeys" << std::endl;
            //for (auto const& subkey : root.EnumSubKeys()) {
            //    dump(root, subkey, 1, 3);
            //}
        }
    }
    catch (std::exception const& ex) {
        std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
        return 2;
    }

    return 0;
}

