#pragma once

#include <string.h>

#include <string>
#include <algorithm> 
#include <functional> 
#include <cctype>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#include <wtypes.h>	//BSTR
#else
#endif

#include "base_types.h"

#ifdef _UNICODE
#	define	TO_TCHAR( s )	string_utils::to_unicode(s).c_str()
#	define	FROM_TCHAR( s )	string_utils::from_unicode(s)
#else
#	define	TO_TCHAR( s )	s
#	define	FROM_TCHAR( s )	s
#endif

namespace string_utils
{
	WideString		to_unicode			(const AnsiString &str_);
	AnsiString		from_unicode		(const WideString &wstr_);

	AnsiString		loc_to_utf8			(const AnsiString &localeStr);
	AnsiString		utf8_to_loc			(const AnsiString &utf8Str);
	AnsiString		utf16_to_loc		(const WideString &utf16Str);
}
