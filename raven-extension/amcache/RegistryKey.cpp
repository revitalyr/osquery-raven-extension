//RegistryKey.cpp
#include "RegistryKey.h"

#include <boost/locale.hpp>
#include <boost/dll/import.hpp>

#include "phnt_ntdef.h"

#ifndef _NTDEF_
  using NTSTATUS = LONG;
#endif

//https://github.com/processhacker/processhacker/blob/master/phnt/include/ntioapi.h
typedef struct _IO_STATUS_BLOCK
{
  union
  {
    NTSTATUS Status;
    PVOID Pointer;
  };
  ULONG_PTR Information;
} IO_STATUS_BLOCK, * PIO_STATUS_BLOCK;

namespace dotnet_ns {
  enum class GenericAccessRights : ULONG
  {
    None = 0,
    GenericRead = 0x80000000,
    GenericWrite = 0x40000000,
    GenericExecute = 0x20000000,
    GenericAll = 0x10000000,
    Delete = 0x00010000,
    ReadControl = 0x00020000,
    WriteDac = 0x00040000,
    WriteOwner = 0x00080000,
    Synchronize = 0x00100000,
    MaximumAllowed = 0x02000000,
  };

  enum class LoadKeyFlags
  {
    None = 0,
    AppKey = 0x10,
    Exclusive = 0x20,
    Unknown800 = 0x800,
    ReadOnly = 0x2000,
  };
}

namespace {
  using namespace raven_ns;

  template <typename A>
  inline typename std::enable_if <std::is_array <A> ::value, DWORD> ::type
    array_size(const A&) {
    return std::extent<A>::value;
  }

  void  Win32Error(long err) {
    AnsiString    result;
    DWORD         dwLangId{ MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL) };
    LPWSTR        szMessage = NULL;

    if (FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                      nullptr, err, dwLangId, (LPWSTR)&szMessage, 0, nullptr) == 0) {
      char        buf[1024];

      snprintf(buf, array_size(buf) - 1, "error 0x%08X (%ld)", err, err);
      result = buf;
    }
    else {
      WideString  s = szMessage;
      LocalFree(szMessage);
      result = boost::locale::conv::utf_to_utf<char>(s);
    }

    std::cerr << result << std::endl;
  }
}

namespace raven_ns {
  using T_String    = std::basic_string<TCHAR>;
  using ByteBuffer  = std::vector<BYTE>;
  const DWORD       MAX_KEY_LENGTH{ 255 };
  const DWORD       MAX_VALUE_NAME{ 16383 };

  AnsiStringArray RegistryKey::GetValueNames() const {
    AnsiStringArray result;
    DWORD           cnt{ 0 };

    if (int err = RegQueryInfoKey(_hkey,    // key handle 
      nullptr,  // buffer for class name 
      nullptr,  // size of class string 
      nullptr,  // reserved 
      nullptr,  // number of subkeys 
      nullptr,  // longest subkey size 
      nullptr,  // longest class string 
      &cnt,     // number of values for this key 
      nullptr,  // longest value name 
      nullptr,  // longest value data 
      nullptr,  // security descriptor 
      nullptr   // last write time 
    )) {
      Win32Error(err);
    }
    else {

      if (cnt > 0) {
        TCHAR       buf_valname[MAX_VALUE_NAME];

        result.resize(cnt);

        for (DWORD i{ 0 }; i < cnt; ++i) {
          DWORD     len_valname{ array_size(buf_valname) };

          if ((err = RegEnumValue(_hkey, i, buf_valname, &len_valname, nullptr, nullptr, nullptr, nullptr)) != ERROR_SUCCESS) {
            Win32Error(err);
          }

          result[i] = boost::locale::conv::utf_to_utf<char>(buf_valname);
        }
      }
    }

    return result;
  }

  AnsiString  RegistryKey::GetValue(AnsiString const& valName) const {
    AnsiString    result;
    T_String      name = boost::locale::conv::utf_to_utf<TCHAR>(valName);
    DWORD         nbytes{ 0 };

    if (int err = RegQueryValueEx(_hkey, name.c_str(), nullptr, nullptr, nullptr, &nbytes)) {
      Win32Error(err);
    }
    else {
      ByteBuffer  buf_value({ static_cast<std::size_t>(nbytes) });

      if (int err = RegQueryValueEx(_hkey, name.c_str(), nullptr, nullptr, buf_value.data(), &nbytes)) {
        Win32Error(err);
      }
      else {
        result = boost::locale::conv::utf_to_utf<char>(T_String(buf_value.begin(), buf_value.end()));
      }
    }

    return result;
  }

  AnsiStringArray RegistryKey::GetSubKeyNames() const {
    AnsiStringArray result;
    DWORD           cnt{ 0 };

    if (int err = RegQueryInfoKey(_hkey,    // key handle 
      nullptr,  // buffer for class name 
      nullptr,  // size of class string 
      nullptr,  // reserved 
      &cnt,     // number of subkeys 
      nullptr,  // longest subkey size 
      nullptr,  // longest class string 
      nullptr,  // number of values for this key 
      nullptr,  // longest value name 
      nullptr,  // longest value data 
      nullptr,  // security descriptor 
      nullptr   // last write time 
    )) {
      Win32Error(err);
    }
    else {

      if (cnt > 0) {
        TCHAR       buf_keyname[MAX_KEY_LENGTH];

        result.resize(cnt);

        for (DWORD i{ 0 }; i < cnt; ++i) {
          DWORD     len_keyname{ array_size(buf_keyname) };

          if ((err = RegEnumValue(_hkey, i, buf_keyname, &len_keyname, nullptr, nullptr, nullptr, nullptr)) != ERROR_SUCCESS) {
            Win32Error(err);
          }
          else {
            result[i] = boost::locale::conv::utf_to_utf<char>(buf_keyname);
          }
        }
      }
    }
    return result;
  }

  RegistryKey RegistryKey::OpenSubKey(AnsiString const& subname) const {
    T_String      name = boost::locale::conv::utf_to_utf<TCHAR>(subname);
    RegistryKey   result;

    if (int err = RegOpenKeyEx(_hkey, name.c_str(), 0, KEY_READ, &result._hkey)) {
      Win32Error(err);
    }

    return result;
  }
}//namespace raven_ns

//https://github.com/processhacker/processhacker/blob/master/phnt/include/ntregapi.h
//NTSYSCALLAPI
typedef NTSTATUS(NTAPI NtLoadKeyEx_t) (
  _In_ POBJECT_ATTRIBUTES TargetKey,
  _In_ POBJECT_ATTRIBUTES SourceFile,
  /*_In_*/ ULONG Flags,
  _In_opt_ HANDLE TrustClassKey,
  _In_opt_ HANDLE Event,
  _In_opt_ ACCESS_MASK DesiredAccess,
  _Out_opt_ PHANDLE RootHandle,
  _Out_opt_ PIO_STATUS_BLOCK IoStatus
  );


#define WIDE_TO_USTRING(s) { USHORT(s.length() - sizeof((s)[0])), USHORT(s.length()), (PWCH)s.c_str() }

namespace raven_ns {
  RegistryKey RegistryKey::LoadKey(FilePath const& path, WideString const & key, bool read_only)  {
    using namespace     dotnet_ns;
    RegistryKey         result;

    OBJECT_ATTRIBUTES   KeyName, FileName;
    WideString          reg_name = LR"(\Registry\A\)" + key;
    WideString          key_path = LR"(\??\)" + path.wstring();
    UNICODE_STRING      u_reg_name = WIDE_TO_USTRING(reg_name);
    UNICODE_STRING      u_key_path = WIDE_TO_USTRING(key_path);
    ULONG               flags = static_cast<ULONG>(LoadKeyFlags::AppKey);
    HANDLE              keyHandle;
    auto                NtLoadKeyEx = boost::dll::import<NtLoadKeyEx_t>("ntdll.dll", "NtLoadKeyEx", boost::dll::load_mode::search_system_folders);

    std::wcout << L"Opening '" << key_path << L"', key path '" << reg_name << L"'" << std::endl;

    InitializeObjectAttributes(&KeyName, &u_reg_name, 0, 0, 0);
    InitializeObjectAttributes(&KeyName, &u_key_path, 0, 0, 0);

/*    if (read_only)
      flags |= static_cast<ULONG>(LoadKeyFlags::ReadOnly);
*/
    if (int err = NtLoadKeyEx(&KeyName, &FileName, flags, nullptr, nullptr, static_cast<ACCESS_MASK>(GenericAccessRights::GenericRead), &keyHandle, nullptr)) {
      Win32Error(err);
    }
    else {
      result._hkey = static_cast<HKEY>(keyHandle);
    }

    return result;
  }
}//namespace raven_ns
