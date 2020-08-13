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

namespace string_utils
{
	WideString		to_unicode			(const AnsiString &str_);
	AnsiString		from_unicode		(const WideString &wstr_);

	AnsiString		loc_to_utf8			(const AnsiString &localeStr);
	AnsiString		utf8_to_loc			(const AnsiString &utf8Str);
	AnsiString		utf16_to_loc		(const WideString &utf16Str);
}
