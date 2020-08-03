//win_utils.cpp
#include "stdafx.h"

#include <ntstatus.h>
#include <Windows.h>
#include <winternl.h>
#include <ShlObj_core.h>

#include "win_utils.h"

#include <boost/locale.hpp>
#include <boost/dll/import.hpp>
#include <boost/iostreams/device/file_descriptor.hpp>
#include <boost/iostreams/stream.hpp>

#include <winternl.h>

extern "C" {

#pragma comment (lib, "NtDll.lib")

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

    NTSYSAPI BOOLEAN NTAPI RtlDosPathNameToNtPathName_U(
        __in PCWSTR DosFileName,
        __out PUNICODE_STRING NtFileName,
        __out_opt PWSTR* FilePart,
        __out_opt PVOID RelativeName
    );

    NTSYSCALLAPI NTSTATUS NTAPI NtReadFile(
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

    NTSYSCALLAPI NTSTATUS NTAPI NtWriteFile(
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
} //extern "C"

namespace {
    using namespace raven;


    struct ObjectAttributes {
        OBJECT_ATTRIBUTES   _oa;
        UNICODE_STRING      _us;
        WideString          _data;

        ObjectAttributes(WideString const& data)
            : _data{ data }
        {
            RtlInitUnicodeString(&_us, _data.c_str());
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
        TCHAR               message[1024 * 10];
        DWORD               dwLangId{ MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL) };
        AnsiString          result;
        char                buf[1024] = { 0 };

        snprintf(buf, array_size(buf) - 1, "error 0x%08X (%ld): ", status, status);
        result = title + ": " + buf;

        if (FormatMessage(FORMAT_MESSAGE_FROM_HMODULE,
            ntdll.get(), status, dwLangId, LPTSTR(message), sizeof(message), nullptr) > 0) {
#ifdef  UNICODE
            result += wide_2_ansi(message);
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

    void adjust_permissions() {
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

        if (!token.EnableDisablePrivileges(privileges)) {
            throw_last_error("token.EnableDisablePrivileges()");
        }
    }

    void copy_protected_file(FilePath const& src, FilePath const& dst) {
        namespace io = boost::iostreams;

        adjust_permissions();

        DWORD               share_mode{ FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE };
        DWORD               flags_and_attributes{ FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_POSIX_SEMANTICS };
        HANDLE              template_file{ nullptr };

#ifdef DEVELOPMENT
        if (fs::exists(dst))
            return;
#endif // !DEVELOPMENT

        std::cout << "copy " << src.string() << " into " << dst.string() << "\n";

        if (HANDLE h_file{ ::CreateFile(src.string().c_str(), FILE_READ_DATA, share_mode, nullptr, OPEN_EXISTING, flags_and_attributes, nullptr) };
                    h_file != INVALID_HANDLE_VALUE) {

            if (fs::exists(dst))
                fs::remove(dst);

            io::stream_buffer<io::file_descriptor_source> fpstream(h_file, io::never_close_handle);
            std::istream    src_stream(&fpstream);

            if (!src_stream)
                throw  std::runtime_error("could not make stream for " + src.string());

            fs::ofstream  dst_stream(dst, std::ios::binary);
            if (!dst_stream)
                throw  std::runtime_error("could not create " + dst.string());

            dst_stream << src_stream.rdbuf();
            ::CloseHandle(h_file);
        }
        else {
            throw_last_error("could not open " + src.string());
        }
    }
}
