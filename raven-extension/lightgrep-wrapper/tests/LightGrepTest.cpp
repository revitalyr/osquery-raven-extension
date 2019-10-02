//LightGrepTest.cpp

#include "tests_pch.h"

#include <iostream>
#include <sstream>
#include <regex>

#include <boost/dll.hpp>
#include <boost/filesystem.hpp>
#include <boost/function.hpp>
#include <boost/range.hpp>
#include <boost/thread.hpp>
#include <boost/tokenizer.hpp>
#include <boost/thread.hpp>

#include <unicode/ucnv.h>
#include <unicode/stringpiece.h>
#include <unicode/regex.h>

#include "gtest/gtest.h"

#include "LightGrep.h"
#include "RavenUtils.h"
#include "res_extract.h"
#include "colored_ostream.h"

using namespace raven_color_ns;
using namespace finder;

size_t	count(LG_Error const* err) {
	size_t	cnt{ 0 };

	for (; err; err = err->Next)
		++cnt;

	return cnt;
}

AnsiString	to_string(PatternKind const& x) {
	switch (x) {
		case PatternKind::FixedString:	return "FixedString";
		case PatternKind::GREP:			return "GREP";
	}

	return "Unknown";
}

AnsiString	to_string(CaseSensitive const& x) {
	switch (x) {
		case CaseSensitive::No:			return "No";
		case CaseSensitive::Yes:		return "Yes";
	}

	return "Unknown";
}

AnsiString	to_string(Automaton const& x) {
	switch (x) {
		case Automaton::DFA:			return "DFA";
		case Automaton::NFA:			return "NFA";
	}

	return "Unknown";
}

AnsiString	to_string(PatternDef const& pat_def) {
	std::ostringstream	buf;

	buf << "pattern '" << pat_def._pattern << "'"
		<< ", Kind: " << to_string(pat_def._kind)
		<< ",  CaseSensitive: " << to_string(pat_def._case_sensitive) << '\n';

	return buf.str();
}

AnsiString	to_string(AnsiString const& s) {
	return s;
}

AnsiString	to_string(size_t v) {
	return std::to_string(v);
}

template<class Container, typename = typename Container::iterator >
AnsiString	to_string(Container const& container, const char * delim = "\n") {
	std::ostringstream	buf;
	bool				first = true;

	for (auto const& item : container) {
		if (first)		first = false;
		else			buf << delim;

		buf << to_string(item);
	}

	return buf.str();
}

//----------------------------------------------------------------------------------------------
using	Counts	= std::vector<size_t>;
using	Data	= std::vector<char>;

struct TestParams {
	AnsiStringArray	_encodings;
	Automaton		_automaton_kind;
	Patterns		_patterns;
	Data			_data_holder;
	Counts			_expected_hits;
};

std::ostream& operator<<(std::ostream& os, TestParams const& params) {
	return os
		<< "encodings: '" << to_string(params._encodings, ",") << "'"
		<< ", _automaton_kind: " << to_string(params._automaton_kind)
		<< ", _patterns: '" << to_string(params._patterns, ",") << "'"
		<< ", _search_region: '" << AnsiString{params._data_holder.begin(), params._data_holder.end()} << "'"
		<< ", _expected_hits: " << to_string(params._expected_hits)
		;
}

struct LightGrepTest : public ::testing::TestWithParam<TestParams> {
	using			Creator = boost::function<LightGrepPtr()>;
	Creator			_creator;
	LightGrepPtr	_worker;
	LG_ErrorPtr		_err;

	void SetUp() override {
		using		namespace boost;
		FilePath	bin_path{ boost::dll::program_location().parent_path() / LightGrep::BINARY_NAME };

		try
		{
			_creator = dll::import_alias<LightGrepPtr()>(bin_path, "create_instance", dll::load_mode::append_decorations);
			_worker = _creator();
			//std::cout << "loaded '" << _worker->name() << "' " << std::hex << _worker.get() << "\n";
		}
		catch (const std::exception & ex)
		{
			FAIL() << Ctrl(Color::FG_RED) << typeid(ex).name() << ": " << ex.what() << "(bin_path '" << bin_path.string() << "')" << std::endl;
		}
	}
	void TearDown() override {
		_worker.reset();
	}

	struct CallbackImpl : public finder::Callback {
		Counts			_hit_count;

		CallbackImpl(size_t N) : _hit_count(N) {}
		void operator()(MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) override {
			++_hit_count.at(keyword_index);
			//AnsiString	text{ region.begin() + start, region.begin() + end };
			//std::cout << "_hit_count[" << keyword_index << "]: " << _hit_count[keyword_index] << ", start: " << start << ", end: " << end << ", text: '" << text << "'\n";
		}
	};
};

TEST_P(LightGrepTest, Search) {
	TestParams const  &	params{ GetParam() };
	LG_ProgramOptions	prog_opts{ static_cast<char>(params._automaton_kind) };
	CallbackImpl		cb(params._patterns.size() * params._encodings.size());
	MemoryRegion		search_region{ &*params._data_holder.begin(), &*params._data_holder.begin() + params._data_holder.size() };

	//std::cout << "_worker: " << std::hex << _worker.get() << "\n";
	EXPECT_FALSE((_err = _worker->setup(params._patterns, params._encodings, prog_opts))) 
				<< Ctrl(Color::FG_RED) << _worker->to_string(_err);
	EXPECT_FALSE((_err = _worker->search(search_region, 0, cb))) 
				<< Ctrl(Color::FG_RED) << _worker->to_string(_err);
	EXPECT_EQ(cb._hit_count, params._expected_hits);
}

std::list<TestParams>	g_params;

void fill_case(AnsiStringArray const& strings, PatternKind kind, CaseSensitive case_sens, AnsiString const& search_area, TestParams params) {
	using		  namespace icu;
	using		  namespace raven_utils_ns;
	using		  ConverterPtr = std::shared_ptr<UConverter>;
	auto		  get_flags{ [case_sens, kind]()->uint32_t {
								uint32_t flags = 0;
								if (case_sens == CaseSensitive::No)		flags |= UREGEX_CASE_INSENSITIVE;
								if (kind == PatternKind::FixedString)	flags |= UREGEX_LITERAL;
								return flags;
							} };
	auto		& patterns{ params._patterns };
	auto		& expected_hits{ params._expected_hits };
	auto		& data_holder{ params._data_holder };
	auto const	& encodings{ params._encodings };
	auto		  encodings_cnt{ encodings.size() };
	const UChar	* source;
	const UChar	* sourceLimit;
	char		* recoded;
	char		* target;
	char		* targetLimit;

	for (auto const& s : strings) 
		patterns.push_back({ s, kind, case_sens });

	expected_hits.resize(patterns.size() * encodings_cnt);
	for (size_t pat_no = 0; pat_no < patterns.size(); ++pat_no) {
		auto const		  &	pattern	{ patterns[pat_no] };
		UErrorCode			status	{ U_ZERO_ERROR };
		uint32_t			flags	{ get_flags() };
		UnicodeString		re_str	{ UnicodeString::fromUTF8(pattern._pattern) };
		RegexMatcher		re		{ re_str, flags, status };
		
		ASSERT_TRUE(U_SUCCESS(status)) << "RegexMatcher fail";
		for (size_t enc_no = 0; enc_no < encodings_cnt; ++enc_no) {
			ConverterPtr	conv{ ucnv_open(encodings[enc_no].c_str(), &status), ucnv_close };
			UnicodeString	str{ UnicodeString::fromUTF8(search_area) };

			ASSERT_TRUE(U_SUCCESS(status)) << "Converter fail";

			data_holder.resize(search_area.length() * ucnv_getMaxCharSize(conv.get()));

			source = str.getBuffer();
			sourceLimit = source + str.length();
			target = recoded = &*data_holder.begin();
			targetLimit = target + data_holder.size();

			ucnv_fromUnicode(conv.get(), &target, targetLimit,
							 &source, sourceLimit, NULL,
							 TRUE, &status);

			ASSERT_TRUE(U_SUCCESS(status)) << "ucnv_fromUnicode fail";

			re.reset(str);
			while (re.find(status)) {
				ASSERT_TRUE(U_SUCCESS(status));
				++expected_hits[pat_no * encodings_cnt + enc_no];
			}
		}
	}

	g_params.push_back(params);
}

struct ParamHelper {
	ParamHelper() {
		using				ListOfArrays = std::list<AnsiStringArray>;
		ListOfArrays		encodings{ {"ASCII"}, {"UTF-8", "UTF-16LE"} };
		AnsiStringArray		simple_strings{ "123", "abc", "ABC" };
		AnsiString			simple_region{ "***** 123 abc ABC aBc *****" };
		AnsiStringArray		regex_strings{ R"(\d{3})", R"(\D{3})" };
		AnsiString			regex_region{ "***** 123 abc ABC *****" };

		for (auto const& encoding : encodings) {
			for (auto automaton : std::set<Automaton>{ Automaton::NFA, Automaton::DFA }) {
				for (auto case_sens: std::set<CaseSensitive>{ CaseSensitive::No, CaseSensitive::Yes }) {
					fill_case(regex_strings, PatternKind::GREP, case_sens, regex_region, { encoding, automaton });
					fill_case(simple_strings, PatternKind::FixedString, case_sens, simple_region, { encoding, automaton });
				}
			}
		}
	}

	template <class ParamType>
	AnsiString operator()(const ::testing::TestParamInfo<ParamType>& info) const {
		static size_t		g_count;
		std::stringstream	ss;
		TestParams const  & param { info.param };
		auto const		  &	p{ param._patterns[0]};

		ss << to_string(p._kind) << "_" << to_string(param._automaton_kind) << "_" << to_string(p._case_sensitive) << "_" << to_string(p._pattern) << "_" << g_count++;

		AnsiString const  &	s{ ss.str() };
		AnsiString			result;

		std::remove_copy_if(s.begin(), s.end(), 
							std::back_inserter(result), 
							[](char c) { 
								return !(std::isalnum(c) || std::isdigit(c) || (c == '_')); 
							});
		return result;
	}
};

ParamHelper	g_param_helper;
INSTANTIATE_TEST_CASE_P(SearchInstantiation, LightGrepTest, ::testing::ValuesIn(g_params), g_param_helper);

/*
TEST_F(LightGrepTest, SimpleSearch) {
	using			Tokenizer = boost::tokenizer<boost::char_separator<char>>;
	CallbackImpl	cb;
	Patterns		patterns;
	AnsiString		strs{ "123 abc cba 321 ABC CBA" };
	char const* beg = &*strs.begin();
	Tokenizer		tokenizer(strs);

	for (auto it = tokenizer.begin(), end = tokenizer.end(); it != end; ++it)
		patterns.emplace_back(*it, PatternKind::FixedString, CaseSensitive::No);

	EXPECT_FALSE((_err = _worker->setup(patterns, _default_encodings, _prog_opts))) << to_string(_err.get());
	EXPECT_FALSE((_err = _worker->search(finder::MemoryRegion(beg, beg + strs.length()), 0, cb))) << to_string(_err.get());
	EXPECT_EQ(cb._hit_count, patterns.size());
}


TEST_F(LightGrepTest, ForbiddenRegexStringLineMatchAnchors) {
	Patterns	patterns{
							{ R"(^123)",		PatternKind::GREP, CaseSensitive::Yes },
							{ R"(123$)",		PatternKind::GREP, CaseSensitive::Yes },
							{ R"(\A\w+)",		PatternKind::GREP, CaseSensitive::Yes },
							{ R"(\w+\Z)",		PatternKind::GREP, CaseSensitive::Yes },
							{ R"(\w+\z)",		PatternKind::GREP, CaseSensitive::Yes },
							{ R"((?:123|\G))",	PatternKind::GREP, CaseSensitive::Yes },
	};

	EXPECT_TRUE((_err = _worker->setup(patterns, _default_encodings, _prog_opts))) << "pattern: " << to_string(patterns);
	EXPECT_EQ(count(_err.get()), patterns.size());
}

TEST_F(LightGrepTest, RegexWideHexCharacters) {
	PatternDef		pattern{ R"(\x{1D11E})", PatternKind::GREP, CaseSensitive::Yes };
	char16_t		str[]{ u"𝄞" };
	char const* b = reinterpret_cast<char const*>(begin(str));
	char const* e = reinterpret_cast<char const*>(end(str));
	CallbackImpl	cb;

	EXPECT_FALSE((_err = _worker->setup(Patterns{ pattern }, _default_encodings, _prog_opts))) << to_string(_err.get()) << ", pattern: " << to_string(pattern);
	EXPECT_FALSE((_err = _worker->search(finder::MemoryRegion(b, e), 0, cb))) << to_string(_err.get()) << ", pattern: " << to_string(pattern);
	EXPECT_EQ(cb._hit_count, 1);
}

*/
