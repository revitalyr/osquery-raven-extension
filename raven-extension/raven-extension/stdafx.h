#pragma once
#ifdef _WIN32
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN             // Exclude rarely-used stuff from Windows headers
#	endif // !WIN32_LEAN_AND_MEAN
#	include <windows.h> // Windows Header Files
#endif

#include <boost/noncopyable.hpp>
#include <boost/function.hpp>

#include "base_types.h"
