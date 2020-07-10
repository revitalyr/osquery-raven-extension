//win_utils.cpp
#include "stdafx.h"

#include "win_utils.h"

#include <boost/locale.hpp>
#include <boost/dll/import.hpp>

#include <winternl.h>

namespace {
    using namespace raven;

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
        None = 0,
        AppKey = 0x10,
        Exclusive = 0x20,
        Unknown800 = 0x800,
        ReadOnly = 0x2000,
    };

    using       NtLoadKeyEx_t = decltype(NtLoadKeyEx);
    using       RtlNtStatusToDosError_t = decltype(RtlNtStatusToDosError);
    using       boost::dll::load_mode::search_system_folders;

    NTSTATUS    RegLoadKeyEx(HKEY* h_key, AnsiString const& key, FilePath const& path) {
        auto                NtLoadKeyEx = boost::dll::import<NtLoadKeyEx_t>("ntdll.dll", "NtLoadKeyEx", search_system_folders);
        HANDLE              keyHandle;
        IO_STATUS_BLOCK     iosb;
        ObjectAttributes    target_key(/*LR"(\Registry\A\)" + */ansi_2_wide(key));
        ObjectAttributes    source_file(LR"(\??\)" + path.wstring());
        ULONG               flags =   static_cast<ULONG>(LoadKeyFlags::AppKey)
                                    | static_cast<ULONG>(LoadKeyFlags::ReadOnly);
        ACCESS_MASK         desired_access =  FILE_READ_DATA
                                            | GENERIC_READ
                                            | KEY_QUERY_VALUE
                                            | KEY_ENUMERATE_SUB_KEYS
                                            | KEY_READ;
        auto                status = NtLoadKeyEx(&target_key._oa,    //TargetKey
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

namespace raven {
    CRegKey     load_hive(FilePath const& path, AnsiString const& key) {
        HKEY  h_key;

        if (auto status = RegLoadKeyEx(&h_key, key, path)) {
            throw std::runtime_error(status_2_string("RegLoadKeyEx", status));
        }

        return CRegKey(h_key);
    }

    AnsiString  error_2_string(AnsiString const& title, DWORD last_error) {
        static const int    nMax = 256;
        WCHAR               pszMessage[nMax];
        AnsiString          result;

        char        buf[1024] = { 0 };

        snprintf(buf, array_size(buf) - 1, "error 0x%08X (%ld): ", last_error, last_error);
        result = title + ": " + buf;

        if (FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM, NULL, last_error,
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),(LPTSTR)&pszMessage, nMax, NULL)) {

            result += wide_2_ansi(pszMessage);
        }

        return result;
    }

    AnsiString  status_2_string(AnsiString const& title, long status) {
        AnsiString  result;
        DWORD       dwLangId{ MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL) };
        LPWSTR      szMessage = NULL;
        char        buf[1024] = { 0 };

        snprintf(buf, array_size(buf) - 1, "error 0x%08X (%ld): ", status, status);
        result = title + ": " + buf;

        if (FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_FROM_HMODULE,
            LoadLibrary(L"NTDLL.DLL"), status, dwLangId, (LPWSTR)&szMessage, 0, nullptr) > 0) {
            AnsiString  s = wide_2_ansi(szMessage);
            LocalFree(szMessage);
            result += s;
        }

        return result;
    }

    WideString  ansi_2_wide(AnsiString const& s) {
        return boost::locale::conv::utf_to_utf<wchar_t>(s);
    }

    AnsiString  wide_2_ansi(WideString const& s) {
        return boost::locale::conv::utf_to_utf<char>(s);
    }
}
