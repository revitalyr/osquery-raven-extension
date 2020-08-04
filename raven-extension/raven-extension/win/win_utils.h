//win_utils.h

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif // !WIN32_LEAN_AND_MEAN

#ifndef _ATL_USE_WINAPI_FAMILY_DESKTOP_APP
#define _ATL_USE_WINAPI_FAMILY_DESKTOP_APP
#endif // _ATL_USE_WINAPI_FAMILY_DESKTOP_APP

#include <atlbase.h>

#include "base_types.h"

namespace raven {
    CRegKey     load_hive           (FilePath const   & path, AnsiString const & key = "");
    AnsiString  error_2_string      (AnsiString const& title, DWORD last_error);
    AnsiString  status_2_string     (AnsiString const& title, long status);
    void        throw_last_error    (AnsiString const& title);
    WideString  ansi_2_wide         (AnsiString const & s);
    AnsiString  wide_2_ansi         (WideString const & s);
    void        copy_protected_file (FilePath const& src, FilePath const& dst);

    template <typename A>
    inline typename std::enable_if <std::is_array<A>::value, DWORD>::type
    array_size(const A&) {
        return std::extent<A>::value;
    }

    inline size_t b_2_w(size_t byte_cnt) {
        return byte_cnt * sizeof(wchar_t);
    }
}
