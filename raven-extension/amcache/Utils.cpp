//Utils.cpp
#include "Utils.h"
#include <Windows.h>

#include <sstream>
#include <iomanip>

#include <boost/locale.hpp>

#define init_unicode_string(us_ptr, wide_str) { (us_ptr)->Length = \
												(us_ptr)->MaximumLength = USHORT(wide_str.length() * sizeof(wchar_t));	\
												(us_ptr)->Buffer = PWSTR(wide_str.c_str()); }

//ntdef.h
#define InitializeObjectAttributes( p, n, a, r, s ) { \
														(p)->Length = sizeof( OBJECT_ATTRIBUTES );          \
														(p)->RootDirectory = r;                             \
														(p)->Attributes = a;                                \
														(p)->ObjectName = n;                                \
														(p)->SecurityDescriptor = s;                        \
														(p)->SecurityQualityOfService = NULL;               \
													}


ObjectAttributes::ObjectAttributes(WideString const& data)
	: _data{ data }
{
	init_unicode_string(&_us, _data);
	InitializeObjectAttributes(&_oa, &_us, OBJ_CASE_INSENSITIVE, 0, 0);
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

std::wostream& operator<<(std::wostream& ostr, FILETIME const& ftime) {
	SYSTEMTIME	utc;

	::FileTimeToSystemTime(std::addressof(ftime), std::addressof(utc));

	const auto w2 = std::setw(2);
	ostr << std::setfill(L'0') << std::setw(4) << utc.wYear << L'-' << w2 << utc.wMonth
		<< L'-' << w2 << utc.wDay << L' ' << w2 << utc.wYear << L' ' << w2 << utc.wHour
		<< L':' << w2 << utc.wMinute << L':' << w2 << utc.wSecond << L'Z';

	return ostr;
}

