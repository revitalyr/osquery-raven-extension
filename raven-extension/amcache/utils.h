//Utils.h
#pragma once
#ifndef WINVER
#	define WINVER		0x0A00
#endif //WINVER
#define _WIN32_WINNT	0x0A00

#include <winternl.h>

#include <string>
#include <ostream>

using	AnsiString		= std::string;
using	WideString		= std::wstring;

struct ObjectAttributes {
	OBJECT_ATTRIBUTES	_oa;
	UNICODE_STRING		_us;
	WideString			_data;

						ObjectAttributes(WideString const& data);
};

AnsiString				status_2_string(AnsiString const& title, long err);
std::wostream		  &	operator<<(std::wostream& ostr, FILETIME const& ftime);

template <typename A>
inline typename std::enable_if <std::is_array<A>::value, DWORD>::type
array_size(const A&) {
	return std::extent<A>::value;
}

