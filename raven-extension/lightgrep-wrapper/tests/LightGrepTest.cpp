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

#include "gtest/gtest.h"

#include "LightGrep.h"
#include "res_extract.h"
#include "bin_obj.h"

using namespace finder;

#ifdef __linux__
RAVEN_INC_BIN_RES(lightgrep_wrapper, "../liblightgrep_wrapper.so");
#endif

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
using	Counts = std::vector<size_t>;

struct TestParams {
	AnsiStringArray	_default_encodings;
	Automaton		_automaton_kind;
	Patterns		_patterns;
	AnsiString		_search_region;
	Counts			_expected_hits;
};

std::ostream& operator<<(std::ostream& os, TestParams const & params) {
	return os	
		<< "encodings: '" << to_string(params._default_encodings, ",") << "'"
		<< ", _automaton_kind: " << to_string(params._automaton_kind)
		<< ", _patterns: '" << to_string(params._patterns, ",") << "'"
		<< ", _search_region: '" << params._search_region << "'"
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
		FilePath	bin_path{ boost::dll::program_location().parent_path() / BINARY_FN };

		try
		{
			_creator = dll::import_alias<LightGrepPtr()>(bin_path, "create_instance", dll::load_mode::append_decorations);
			_worker = _creator();

			std::cout << "loaded '" << _worker->name() << "' " << std::hex << _worker.get() << "\n";
		}
		catch (const std::exception & ex)
		{
			FAIL() << typeid(ex).name() << ": " << ex.what() << "(bin_path '" << bin_path.string() << "')" << std::endl;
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
			AnsiString	text{ region.begin() + start, region.begin() + end };
			std::cout << std::dec << "\n_hit_count[" << keyword_index << "]: " << _hit_count[keyword_index] << ", start: " << start << ", end: " << end << ", text: '" << text << "'\n";
		}
	};
};

TEST_F(LightGrepTest, NFAFixedStringTwoEncodings) {
	using namespace		boost;

	AnsiStringArray		patterns{ "abc", "123", "ABC" };
	AnsiStringArray		encodings{ "UTF-8", "UTF-16LE"};
	AnsiString			search_region{ "***** 123 abc ABC *****" };
	Counts				expected_hits{ 1, 0, 1, 0, 1, 0};
	LG_ProgramOptions	prog_opts{ static_cast<char>(Automaton::NFA) };
	char const		  *	beg = &*search_region.begin();
	CallbackImpl		cb(patterns.size() * encodings.size());
	Patterns			patts;

	for (auto const& s : patterns)
		patts.push_back({ s, PatternKind::FixedString, CaseSensitive::Yes });

	using				Creator = boost::function<LightGrepPtr()>;
	Creator				creator = dll::import_alias<LightGrepPtr()>(boost::dll::program_location().parent_path() / BINARY_FN,
																	"create_instance", dll::load_mode::append_decorations);
	LightGrepPtr		worker = creator();
	LG_ErrorPtr			err;

	EXPECT_FALSE((err = _worker->setup(patts, encodings, prog_opts))) << _worker->to_string(err);
	EXPECT_FALSE((err = _worker->search(MemoryRegion(beg, beg + search_region.length()), 0, cb))) << _worker->to_string(err);
	EXPECT_EQ(cb._hit_count, expected_hits);
}

TEST_P(LightGrepTest, DISABLED_Search) {
	TestParams const  &	params{ GetParam() };
	LG_ProgramOptions	prog_opts{ static_cast<char>(params._automaton_kind) };
	char const		  *	beg = &*params._search_region.begin();
	CallbackImpl		cb(params._patterns.size());

	//std::cout << "_worker: " << std::hex << _worker.get() << "\n";
	EXPECT_FALSE((_err = _worker->setup(params._patterns, params._default_encodings, prog_opts))) << _worker->to_string(_err);
	EXPECT_FALSE((_err = _worker->search(MemoryRegion(beg, beg + params._search_region.length()), 0, cb))) << _worker->to_string(_err);
	EXPECT_EQ(cb._hit_count, params._expected_hits);
}

std::list<TestParams>	g_params;

void fill_case(AnsiStringArray const& strings, PatternKind kind, CaseSensitive case_sens, TestParams params) {
	using namespace std;
	auto		& patterns{ params._patterns };
	auto		& expected_hits{ params._expected_hits };
	auto const	& search_region{ params._search_region };

	for (auto const& s : strings) 
		patterns.push_back({ s, kind, case_sens });

	expected_hits.resize(patterns.size());
	for (size_t i = 0; i < patterns.size(); ++i) {
		auto const		  &	pattern{ patterns[i] };
		regex::flag_type	flags = regex::ECMAScript | (pattern._case_sensitive == CaseSensitive::No ? regex::icase : regex::optimize);
		regex				re{ pattern._pattern, flags };
		
		for (auto it = sregex_iterator(search_region.begin(), search_region.end(), re), end = sregex_iterator(); it != end; ++it)
			++expected_hits[i];
	}

	g_params.push_back(params);
}

struct ParamHelper {
	ParamHelper() {
		using				ListOfArrays = std::list<AnsiStringArray>;
		ListOfArrays		encodings{ {"ASCII"}, {"UTF-8", "UTF-16LE"} };
		AnsiStringArray		simple_strings{ "123", "abc", "ABC" };
		AnsiString			simple_region{ "***** 123 abc ABC *****" };
		AnsiStringArray		regex_strings{ R"(\d{3})", R"(\D{3})" };
		AnsiString			regex_region{ "***** 123 abc ABC *****" };

		for (auto const& encoding : encodings) {
			for (auto automaton : std::set<Automaton>{ Automaton::NFA, Automaton::DFA }) {
				for (auto case_sens: std::set<CaseSensitive>{ CaseSensitive::No, CaseSensitive::Yes }) {
					fill_case(regex_strings, PatternKind::GREP, case_sens, { encoding, automaton, {}, regex_region, {} });
					fill_case(simple_strings, PatternKind::FixedString, case_sens, { encoding, automaton, {}, simple_region, {} });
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
