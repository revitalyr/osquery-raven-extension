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

    NTSYSCALLAPI
    NTSTATUS(NTAPI NtReadFile)(
            _In_ HANDLE FileHandle,
            _In_opt_ HANDLE Event,
            _In_opt_ PIO_APC_ROUTINE ApcRoutine,
            _In_opt_ PVOID ApcContext,
            _Out_ PIO_STATUS_BLOCK IoStatusBlock,
            _Out_writes_bytes_(Length) PVOID Buffer,
            _In_ ULONG Length,
            _In_opt_ PLARGE_INTEGER ByteOffset,
            _In_opt_ PULONG Key
        );

    NTSYSCALLAPI
    NTSTATUS(NTAPI NtWriteFile)(
            _In_ HANDLE FileHandle,
            _In_opt_ HANDLE Event,
            _In_opt_ PIO_APC_ROUTINE ApcRoutine,
            _In_opt_ PVOID ApcContext,
            _Out_ PIO_STATUS_BLOCK IoStatusBlock,
            _In_reads_bytes_(Length) PVOID Buffer,
            _In_ ULONG Length,
            _In_opt_ PLARGE_INTEGER ByteOffset,
            _In_opt_ PULONG Key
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

    using       NtReadFile_t = decltype(NtReadFile);
    using       NtWriteFile_t = decltype(NtWriteFile);
    using       RtlNtStatusToDosError_t = decltype(RtlNtStatusToDosError);
    using       boost::dll::load_mode::search_system_folders;

    #define DEF_AND_LOAD_NT_API( Symbol )   \
            using       Symbol##_t = decltype(Symbol); \
            static auto Symbol = boost::dll::import<Symbol##_t>("ntdll.dll", #Symbol, search_system_folders);

    NTSTATUS    RegLoadKeyEx(HKEY* h_key, AnsiString const& key, FilePath const& path) {
        DEF_AND_LOAD_NT_API(NtLoadKeyEx)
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
        char                buf[1024] = { 0 };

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
        using               HModulePtr = std::unique_ptr<std::remove_pointer<HMODULE>::type, BOOL(*)(HMODULE)>;
        HModulePtr          ntdll{ LoadLibrary(TEXT("NTDLL.DLL")), ::FreeLibrary };
        static const int    nMax = 256;
        TCHAR               message[nMax];
        DWORD               dwLangId{ MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL) };
        AnsiString          result;
        char                buf[1024] = { 0 };

        snprintf(buf, array_size(buf) - 1, "error 0x%08X (%ld): ", status, status);
        result = title + ": " + buf;

        if (FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_FROM_HMODULE,
            ntdll.get(), status, dwLangId, LPTSTR(message), 0, nullptr) > 0) {
#ifdef  UNICODE
            result += wide_2_ansi(pszMessage);
#else
            result += message;
#endif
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

    using  ErrorMessage = AnsiString;
    struct FileHandle {
        FilePath        _name;
        HANDLE          _handle;
        IO_STATUS_BLOCK _io_status_block;

                        FileHandle(FilePath const& name, DWORD desiredAccess, DWORD creationDisposition) 
                            : _name{ name }
                        {
                            DEF_AND_LOAD_NT_API(NtCreateFile)
                            ObjectAttributes 	obj_attribs{ _name.wstring() };

                            if (NTSTATUS status = NtCreateFile(&_handle,
                                                                desiredAccess | SYNCHRONIZE,
                                                                &obj_attribs._oa,
                                                                &_io_status_block,
                                                                nullptr,
                                                                FILE_ATTRIBUTE_NORMAL,
                                                                FILE_SHARE_READ,
                                                                creationDisposition,
                                                                FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT,
                                                                nullptr,
                                                                0)) {
                                throw std::runtime_error(status_2_string("NtCreateFile " + _name.string(), status));
                            }
                        }

                        ~FileHandle() {
                            CloseHandle(_handle);
                        }

                        ErrorMessage    read(CharBuffer& buf, PLARGE_INTEGER byte_offset) {
                            DEF_AND_LOAD_NT_API(NtReadFile)
                            HANDLE          event{ nullptr };
                            PIO_APC_ROUTINE apc_routine{ nullptr };
                            PVOID           apc_context{ nullptr };
                            PULONG          key{ nullptr };

                            if (NTSTATUS status = NtReadFile(   _handle,
                                                                event,
                                                                apc_routine,
                                                                apc_context,
                                                                &_io_status_block,
                                                                PVOID(buf.data()),
                                                                ULONG(buf.size()),
                                                                byte_offset,
                                                                key)) {
                                return status_2_string("NtReadFile " + _name.string(), status);
                            }

                            return ErrorMessage();
                        }

                        ErrorMessage    write(CharBuffer const& buf, PLARGE_INTEGER byte_offset) {
                            DEF_AND_LOAD_NT_API(NtWriteFile);
                            HANDLE          event{ nullptr };
                            PIO_APC_ROUTINE apc_routine{ nullptr };
                            PVOID           apc_context{ nullptr };
                            PULONG          key{ nullptr };

                            if (NTSTATUS status = NtWriteFile(_handle,
                                event,
                                apc_routine,
                                apc_context,
                                &_io_status_block,
                                PVOID(buf.data()),
                                ULONG(buf.size()),
                                byte_offset,
                                key)) {
                                return status_2_string("NtWriteFile " + _name.string(), status);
                            }

                            return ErrorMessage();
                        }

    };

    void copy_protected_file(FilePath const& src, FilePath const& dst) {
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

        FileHandle      src_file{ src, FILE_READ_DATA | GENERIC_READ, OPEN_EXISTING };
        FileHandle      dst_file{ dst, FILE_WRITE_DATA, CREATE_ALWAYS };
        CharBuffer      buf(1024 * 100);
        LARGE_INTEGER   byte_offset{ 0 };
        ErrorMessage    error_msg;

        std::cout << "copy " << src.string() << " into " << dst << "\n";
        ListPrivileges(token);

        while ((error_msg = src_file.read(buf, &byte_offset)).empty()) {
            if (!(error_msg = dst_file.write(buf, &byte_offset)).empty()) {
                break;
            }
        }

        if (!error_msg.empty()) {
            throw std::runtime_error(error_msg);
        }
    }
}
