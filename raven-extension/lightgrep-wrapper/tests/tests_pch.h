// tests_pch.h: This is a precompiled header file.

#pragma once
#ifdef _WIN32
#   ifndef _HAS_DEPRECATED_RESULT_OF
#       define _HAS_DEPRECATED_RESULT_OF 1
#   endif
#	  ifndef WIN32_LEAN_AND_MEAN
#		    define WIN32_LEAN_AND_MEAN
#   endif
#   include <windows.h>
#   include <minwindef.h>
#   undef   GetMessage
#   define  GetMessage(x0, x1, x2, x3)   0
#   include <atlbase.h>
#endif

#define BOOST_AUTO_LINK_TAGGED
#define	NOMINMAX

#include <memory>
#include <string>
#include <iostream>
#include <sstream>
#include <vector>
#include <list>
#include <set>
#include <limits>
#include <chrono>
#include <thread>
#include <future>
#include <regex>
#include <numeric> 
#include <algorithm> 

#pragma warning( push)
#pragma warning( disable : 4244 )
#include <boost/process.hpp>
#pragma warning( pop )

#include <boost/process.hpp>
#include <boost/filesystem.hpp>
#include <boost/function.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/make_shared.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/numeric/conversion/converter.hpp>
#include <boost/range/iterator_range.hpp>
#include <boost/range/begin.hpp>
#include <boost/range/end.hpp>
#include <boost/range/adaptors.hpp>
#include <boost/range/algorithm.hpp>
#include <boost/asio.hpp>
#include <boost/format.hpp>

#undef	max
#undef	min
#include <rapidjson/rapidjson.h>

//#include <osquery/sdk/sdk.h>
#include <osquery/extensions/interface.h>

#include "gtest/gtest.h"
