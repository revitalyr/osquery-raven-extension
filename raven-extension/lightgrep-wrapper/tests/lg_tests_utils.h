//lg_tests_utils.h
#pragma once

#include <future> 

#include <boost/format.hpp>

#include <osquery/sdk.h>

#include "base_types.h"

using			Clock = std::chrono::steady_clock;
using			Duration = Clock::duration;
using			PointInTime = Clock::time_point;

inline PointInTime	now() {
	return PointInTime::clock::now();
}

inline AnsiString	to_string(Duration const& v) {
	std::stringstream	buf;
	buf << std::chrono::duration_cast<std::chrono::seconds>(v).count() << "sec";
	return buf.str();
}

inline AnsiString	to_string(AnsiStringArray const& v) {
	return boost::join(v, ",");
}

inline AnsiString	to_string(osquery::Row const& v) {
	AnsiString	result;

	for (auto const& kv : v) {
		result += (boost::format("'%s' = '%s'") % kv.first % kv.second).str();
	}

	return result;
}

inline AnsiString	to_string(void const* v) {
	std::stringstream	buf;
	buf << "0x" << v << " (" << reinterpret_cast<std::uintmax_t>(v) << ")";
	return buf.str();
}

template <typename T, typename = typename T::iterator>
inline AnsiString	to_string(T const& container, AnsiString const & delim = "\n") {
	AnsiString	result;

	for (auto const& v : container) {
		result += to_string(v) + delim;
	}

	return result;
}

//template <typename T, typename = typename T::key_type>
inline AnsiString	to_string(osquery::RegistryBroadcast const& map) {
	AnsiString	result;

	for (auto const& kv : map) {
		result += kv.first + ", ";
		//+to_string(kv.second) + delim;
	}

	return result;
}

inline std::ostream& operator<<(std::ostream& str, std::future_status v) {
	switch (v) {
		case std::future_status::ready:		str << "ready";		break;
		case std::future_status::timeout:	str << "timeout";	break;
		case std::future_status::deferred:	str << "deferred";	break;
		default:							str << static_cast<int>(v) << "???";
	}
	return str;
}
