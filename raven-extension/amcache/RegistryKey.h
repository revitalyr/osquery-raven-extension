//RegistryKey.h
#pragma once

#include <minwindef.h>
#include <Winreg.h>

#include "common.h"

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