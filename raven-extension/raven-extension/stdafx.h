#pragma once
#ifdef _WIN32
#   define GLOG_NO_ABBREVIATED_SEVERITIES
#   ifndef _HAS_DEPRECATED_RESULT_OF
#       define _HAS_DEPRECATED_RESULT_OF 1
#   endif //_HAS_DEPRECATED_RESULT_OF
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN             // Exclude rarely-used stuff from Windows headers
#	endif // !WIN32_LEAN_AND_MEAN
#	include <windows.h> // Windows Header Files
#   define _ATL_NO_COM_SUPPORT
#   include <atlbase.h>
#endif

#include <boost/noncopyable.hpp>
#include <boost/function.hpp>

#include "base_types.h"
