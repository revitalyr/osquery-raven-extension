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

    VOID ListPrivileges(CAccessToken const &token) {
        HANDLE hToken = token.GetHandle();
        DWORD cbNeeded;
        PTOKEN_PRIVILEGES pPriv;

        // determine size of the buffer required to receive all privileges
        if (!GetTokenInformation(hToken, TokenPrivileges, NULL, 0, &cbNeeded)) {
            if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
                return;
            }
        }

        // allocate privileges buffer
        pPriv = (PTOKEN_PRIVILEGES)_alloca(cbNeeded);
        _ASSERTE(pPriv != NULL);

        // retrieve token privileges
        if (!GetTokenInformation(hToken, TokenPrivileges, pPriv, cbNeeded, &cbNeeded)) {
            return;
        }

        TCHAR szPrivilegeName[80];

        // list all privileges
#define countof(a)	    (sizeof(a)/sizeof(a[0]))

        for (UINT i = 0; i < pPriv->PrivilegeCount; i++) {
            cbNeeded = countof(szPrivilegeName);
            LookupPrivilegeName(NULL, &pPriv->Privileges[i].Luid, szPrivilegeName, &cbNeeded);

            _tprintf(_T("%s\n"), szPrivilegeName);
        }
    }

    AnsiString  error_2_string(AnsiString const& title, DWORD last_error) {
        static const int    nMax = 256;
        TCHAR               pszMessage[nMax];
        AnsiString          result;

        char        buf[1024] = { 0 };

        snprintf(buf, array_size(buf) - 1, "error 0x%08X (%ld): ", last_error, last_error);
        result = title + ": " + buf;

        if (FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM, NULL, last_error,
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),(LPTSTR)&pszMessage, nMax, NULL)) {
#ifdef  UNICODE
            result += wide_2_ansi(pszMessage);
#else
            result += pszMessage;
#endif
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
            LoadLibrary(TEXT("NTDLL.DLL")), status, dwLangId, (LPTSTR)&szMessage, 0, nullptr) > 0) {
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

    void throw_last_error(AnsiString const& title) {
        throw std::runtime_error(error_2_string(title, GetLastError()));
    }

    void copy_protected_file(FilePath const& src, FilePath const& dst) {
        using               FileHandle = std::unique_ptr<std::remove_pointer<HANDLE>::type, BOOL(*)(HANDLE)>;
        auto                open{ [](FilePath const& name, DWORD desiredAccess, DWORD creationDisposition) -> FileHandle {
                                    DWORD   share_mode{ FILE_SHARE_READ };
                                    DWORD   flags_and_attributes{ FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_POSIX_SEMANTICS };
                                    HANDLE  template_file{ nullptr };

                                    FileHandle  result(CreateFile(LPCTSTR(name.c_str()),
                                                                    desiredAccess,
                                                                    share_mode,
                                                                    nullptr,    //security_attributes
                                                                    creationDisposition,
                                                                    flags_and_attributes,
                                                                    template_file),
                                                       ::CloseHandle);

                                    if (result.get() == INVALID_HANDLE_VALUE)
                                        throw_last_error("open " + name.string());

                                    return result;
                                } };
        
        CAccessToken        token;
        CTokenPrivileges    privileges;

        if (!IsUserAnAdmin()) 
            throw std::runtime_error("Not admin account");

        SetLastError(0);

        if (!token.GetEffectiveToken(TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY)) {
            throw_last_error("token.GetProcessToken()");
        }

        for (auto name : { SE_BACKUP_NAME, SE_RESTORE_NAME }) {
            if (!privileges.Add(name, true)) {
#ifdef UNICODE
                throw_last_error(wide_2_ansi(WideString(L"can't set privilege ") + name));
#else
                throw_last_error(AnsiString("can't set privilege ") + name);
#endif
            }
        }

        if (!token.EnableDisablePrivileges(privileges)){
            throw_last_error("token.EnableDisablePrivileges()");
        }

        FileHandle  h_src{ open(src, FILE_READ_DATA | GENERIC_READ, OPEN_EXISTING) };
        FileHandle  h_dst{ open(dst, FILE_WRITE_DATA, CREATE_ALWAYS) };
        BYTE        buf[1024 * 100];
        DWORD       bytes_read, written;

        std::cout << "copy " << src.string() << " into " << dst << "\n";
        ListPrivileges(token);
        FILE_NAME_INFO lpFileInformation;
        BOOL bWorked;

        bWorked = GetFileInformationByHandleEx(
            h_src.get(),
            FileNameInfo,
            &lpFileInformation,
            sizeof(FILE_NAME_INFO));

        while (ReadFile(h_src.get(), buf, array_size(buf), &bytes_read, nullptr) && (bytes_read > 0)) {
            if(!WriteFile(h_dst.get(), buf, bytes_read, &written, nullptr) || (bytes_read != written))
                throw_last_error("write " + dst.string());
        }

        if ((bytes_read != 0) || (GetLastError() != 0)) {
            throw_last_error("read " + src.string());
        }
    }
}
