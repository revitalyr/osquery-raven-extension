#pragma once

#include <cstddef>
#include <type_traits>
#include <vector>
#include <set>
#include <string>
#include <memory>
#include <algorithm>

#include <boost/chrono.hpp>
#include <boost/filesystem.hpp>
namespace fs = boost::filesystem;

#ifdef _WIN32
#include <WinSock2.h>
#include <windows.h>
#include <io.h>

#ifndef GLOG_NO_ABBREVIATED_SEVERITIES
#define GLOG_NO_ABBREVIATED_SEVERITIES
#endif
#define GOOGLE_GLOG_DLL_DECL
#include <glog/logging.h>
#endif

#define MAGIC_NUM_LEN  8
#define QH_DATA_LEN    256

#ifndef _WIN32

#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>

typedef char CHAR;
typedef char16_t WCHAR;
typedef WCHAR *PWSTR;
typedef unsigned char UCHAR;
typedef UCHAR *PUCHAR;
typedef unsigned short WORD;
typedef short SHORT;
typedef unsigned short USHORT;
typedef USHORT *PUSHORT;
typedef int32_t LONG;
typedef unsigned char BYTE;
typedef uint32_t DWORD, *LPDWORD, *PDWORD;
typedef uint32_t ULONG;
typedef long long LONGLONG;
typedef LONGLONG *PLONGLONG;
typedef unsigned long long ULONGLONG;
typedef ULONGLONG *PULONGLONG;
typedef LONGLONG INT64;
typedef LONGLONG USN;
typedef ULONGLONG UINT64;
typedef void *LPVOID, *PVOID;

typedef int BOOL;

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

typedef struct _FILETIME {
	DWORD dwLowDateTime;
	DWORD dwHighDateTime;
} FILETIME, *PFILETIME, *LPFILETIME;

typedef union _LARGE_INTEGER {
    struct {
        DWORD LowPart;
        LONG HighPart;
    } u;
    LONGLONG QuadPart;
} LARGE_INTEGER;

typedef LARGE_INTEGER *PLARGE_INTEGER;

typedef union _ULARGE_INTEGER {
    struct {
        DWORD LowPart;
        DWORD HighPart;
    } u;
    ULONGLONG QuadPart;
} ULARGE_INTEGER;

typedef ULARGE_INTEGER *PULARGE_INTEGER;

// Macros for min/max.
#ifndef MIN
#define	MIN(a,b) (((a)<(b))?(a):(b))
#endif
#ifndef MAX
#define	MAX(a,b) (((a)>(b))?(a):(b))
#endif

#define posix_open(f, flag) ::open(f, flag)
#define posix_creat(f) ::open(f, O_CREAT | O_TRUNC | O_WRONLY,  0644)
#define posix_lseek(f, offset, origin) ::lseek(f, offset, origin)
#define posix_write(f, buf, count) ::write(f, buf, count)
#define posix_read(f, buf, count) ::read(f, buf, count)
#define posix_close(f) ::close(f)
#define posix_unlink(f) ::unlink(f)

#else

#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>

#undef min
#undef max

#define MIN(a, b) std::min(a, b)
#define MAX(a, b) std::max(a, b)

#define bzero(ptr, size) ZeroMemory(ptr, size)
#define posix_open(f, flag) _open(f, flag | O_BINARY)
#define posix_creat(f) _open(f, O_CREAT | O_TRUNC | O_WRONLY | O_BINARY, _S_IREAD | S_IWRITE)
#define posix_lseek(f, offset, origin) _lseek(f, offset, origin)
#define posix_write(f, buf, count) _write(f, buf, (unsigned int) count)
#define posix_read(f, buf, count) _read(f, buf, (unsigned int) count)
#define posix_close(f) _close(f)
#define posix_unlink(f) _unlink(f)

#endif

using AnsiString        = std::string;
using WideString        = std::wstring;
using AnsiStringArray   = std::vector<AnsiString>;
using AnsiStringSet     = std::set<AnsiString>;
using CharBuffer		= std::vector<char>;
using FilePath          = fs::path;

using SystemClock		= boost::chrono::system_clock;
using SteadyClock		= boost::chrono::steady_clock;
using TimeSpan          = SystemClock::duration;
using TimePoint			= SystemClock::time_point;
using Microseconds      = boost::chrono::microseconds;
using Milliseconds      = boost::chrono::milliseconds;
using Seconds           = boost::chrono::seconds;
using Minutes           = boost::chrono::minutes;

template <typename A>
inline typename std::enable_if <std::is_array <A> ::value, size_t> ::type
SizeOfArray(const A&) {
    return std::extent <A> ::value;
}
