//lg_tests_utils.h
#pragma once

#include <future> 

#include <boost/format.hpp>
#include <boost/algorithm/string.hpp>

#include <osquery/sdk.h>

#include "LightGrep.h"

using	Clock		= std::chrono::steady_clock;
using	Duration	= Clock::duration;
using	PointInTime	= Clock::time_point;
using	Counts		= std::vector<size_t>;

struct CallbackImpl : public finder::Callback {
	using	MemoryRegion = finder::MemoryRegion;
	Counts					_hit_count;
	AnsiStringArray const&	_encodings;
	finder::Patterns const&	_patterns;

	CallbackImpl(AnsiStringArray const& encodings, finder::Patterns const& patterns) 
		: _encodings{ encodings }
		, _patterns{ patterns }
	{
		_hit_count.resize(encodings.size() * patterns.size());
	}
	void operator()(MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) override {
		++_hit_count.at(keyword_index);

		MemoryRegion	text{ region.begin() + start, region.begin() + end };
		size_t			enc_no{ keyword_index % _encodings.size() };
		size_t			pat_no{ keyword_index / _encodings.size() };
		std::clog << "_hit_count[" << _encodings[enc_no] << ": " << _patterns[pat_no]._pattern << "]: " << _hit_count[keyword_index] << ", start: " << start << ", end: " << end << ", text: '" << text << "'\n";
	}
};

inline PointInTime	now() {
	return PointInTime::clock::now();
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

inline size_t	count(LG_Error const* err) {
	size_t	cnt{ 0 };

	for (; err; err = err->Next)
		++cnt;

	return cnt;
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

inline AnsiString	to_string(osquery::RegistryBroadcast const& map) {
	AnsiString	result;

	for (auto const& kv : map) {
		result += kv.first + ", ";
		//+to_string(kv.second) + delim;
	}

	return result;
}

inline AnsiString	to_string(finder::PatternKind const& x) {
	switch (x) {
		case finder::PatternKind::FixedString:	return "FixedString";
		case finder::PatternKind::GREP:			return "GREP";
	}

	return "Unknown";
}

inline AnsiString	to_string(finder::CaseSensitive const& x) {
	switch (x) {
		case finder::CaseSensitive::No:			return "No";
		case finder::CaseSensitive::Yes:		return "Yes";
	}

	return "Unknown";
}

inline AnsiString	to_string(finder::Automaton const& x) {
	switch (x) {
		case finder::Automaton::DFA:			return "DFA";
		case finder::Automaton::NFA:			return "NFA";
	}

	return "Unknown";
}

inline AnsiString	to_string(finder::PatternDef const& pat_def) {
	std::ostringstream	buf;

	buf << "pattern '" << pat_def._pattern << "'"
		<< ", Kind: " << to_string(pat_def._kind)
		<< ",  CaseSensitive: " << to_string(pat_def._case_sensitive) << '\n';

	return buf.str();
}

inline AnsiString	to_string(AnsiString const& s) {
	return s;
}

inline AnsiString	to_string(size_t v) {
	return std::to_string(v);
}

template<class Container, typename = typename Container::iterator >
inline AnsiString	to_string(Container const& container, const char * delim = "\n") {
	std::ostringstream	buf;
	bool				first = true;

	for (auto const& item : container) {
		if (first)		first = false;
		else			buf << delim;

		buf << to_string(item);
	}

	return buf.str();
}

