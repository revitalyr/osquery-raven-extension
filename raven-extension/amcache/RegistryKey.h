//RegistryKey.h
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
# define  WIN32_LEAN_AND_MEAN  
#endif //WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <Winreg.h>

#include "base_types.h"

namespace raven_ns {
  struct RegistryKey {
    HKEY                _hkey{ 0 };

    AnsiStringArray     GetValueNames() const;
    AnsiString          GetValue(AnsiString const& valName) const;
    AnsiStringArray     GetSubKeyNames() const;
    RegistryKey         OpenSubKey(AnsiString const& subname) const;

    static RegistryKey  LoadKey(FilePath const& path, WideString const& key, bool read_only = true);
  };
} 