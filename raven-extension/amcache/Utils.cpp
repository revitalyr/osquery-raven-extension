//Utils.cpp
#include "Utils.h"
#include <Windows.h>

#include <sstream>

#include <boost/locale.hpp>

template <typename A>
inline typename std::enable_if <std::is_array <A> ::value, DWORD> ::type
array_size(const A&) {
	return std::extent<A>::value;
}

AnsiString  status_2_string(AnsiString const & title, long err) {
	AnsiString    result;
	DWORD         dwLangId{ MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL) };
	LPWSTR        szMessage = NULL;
	char          buf[1024];

	snprintf(buf, array_size(buf) - 1, "error 0x%08X (%ld): ", err, err);
	result = buf;

	if (FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_FROM_HMODULE,
		LoadLibrary(L"NTDLL.DLL"), err, dwLangId, (LPWSTR)&szMessage, 0, nullptr) > 0) {
		WideString  s = szMessage;
		LocalFree(szMessage);
		result += boost::locale::conv::utf_to_utf<char>(s);
	}

	result = title + ": " + result;
	return result;
}

