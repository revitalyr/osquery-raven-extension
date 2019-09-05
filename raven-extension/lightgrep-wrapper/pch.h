// pch.h: This is a precompiled header file.
// Files listed below are compiled only once, improving build performance for future builds.
// This also affects IntelliSense performance, including code completion and many code browsing features.
// However, files listed here are ALL re-compiled if any one of them is updated between builds.
// Do not add files here that you will be updating frequently as this negates the performance advantage.

#ifndef PCH_H
#define PCH_H

// add headers that you want to pre-compile here
#include "framework.h"

#define BOOST_AUTO_LINK_TAGGED
#define	NOMINMAX

#ifdef _WIN32

// MinGW related workaround
#define BOOST_DLL_FORCE_ALIAS_INSTANTIATION

#include <minwindef.h>
#endif

#include <memory>
#include <string>
#include <iostream>
#include <sstream>
#include <vector>
#include <list>
#include <limits>

#include <boost/dll/alias.hpp>
#include <boost/filesystem.hpp>
#include <boost/function.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/make_shared.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/numeric/conversion/converter.hpp>
#include <boost/range/iterator_range.hpp>
#include <boost/range/begin.hpp>
#include <boost/range/end.hpp>
#include <boost/iostreams/stream_buffer.hpp>
#include <boost/iostreams/device/mapped_file.hpp>

#undef	max
#include "basic.h"
#include "parser.h"
#include "program.h"
#include "parsetree.h"
#include "pattern.h"
#include "lightgrep/api.h"

#include "gtest/gtest.h"

#endif //PCH_H
