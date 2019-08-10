// tests_pch.h: This is a precompiled header file.

#pragma once

#include "framework.h"

#define BOOST_AUTO_LINK_TAGGED
#define	NOMINMAX

#include <minwindef.h>

#include <memory>
#include <string>
#include <iostream>
#include <sstream>
#include <vector>
#include <list>
#include <limits>
#include <chrono>
#include <thread>
#include <future>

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
#include <boost/process.hpp>
#include <boost/process/search_path.hpp>
#include <boost/asio.hpp>

#undef	max
#undef	min
#include <rapidjson/rapidjson.h>

#include <osquery/remote/http_client.h>

#include "gtest/gtest.h"
