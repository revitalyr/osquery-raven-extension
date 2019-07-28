//do_tests.cpp

#include <iostream>
#include <sstream>

#include <boost/function.hpp>
#include <boost/range.hpp>
#include <boost/thread.hpp>
#include <boost/tokenizer.hpp>

#include <unicode/udata.h>

#include "bin_obj.h"
#include "gtest/gtest.h"
#include "LightGrep.h"

using namespace boost;
using namespace finder;

size_t	count(LG_Error const* err) {
	size_t	cnt{ 0 };

	for (; err; err = err->Next) 
		++cnt;

	return cnt;
}

AnsiString	to_string(PatternKind const& x) {
	switch (x)	{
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

AnsiString	to_string(PatternDef const & pat_def) {
	std::ostringstream	buf;

	buf <<	"pattern '" << pat_def._pattern << "'"
			", Kind: " << to_string(pat_def._kind) 
		<<	",  CaseSensitive: " << to_string(pat_def._case_sensitive) << '\n';

	return buf.str();
}

AnsiString	to_string(Patterns const& pats) {
	std::ostringstream	buf;

	for(auto const & pat : pats)
		buf << to_string(pat) << '\n';

	return buf.str();
}

//----------------------------------------------------------------------------------------------
struct TestParams {
	AnsiStringArray	_default_encodings;
	Automaton		_automaton_kind;
	Patterns		_patterns;
	AnsiString		_search_region;
	size_t			_expected_hits;
};

struct LightGrepTest : public ::testing::Test, public TestParams {
	LightGrepPtr		_worker;
	LG_ErrorPtr			_err;

	void SetUp() override {
		static boost::once_flag once = BOOST_ONCE_INIT;
		boost::call_once(once, [&]() {
			return res_to_file("icudata", [](void* buf, size_t size) -> bool {
				UErrorCode  status = U_ZERO_ERROR;
				udata_setCommonData(buf, &status);
				EXPECT_TRUE(status == U_ZERO_ERROR);
				return true;
			});
		});

		_worker = finder::create();
	}
	void TearDown() override {
		_worker.reset();
	}

	struct CallbackImpl : public finder::Callback {
		size_t	_hit_count = 0;

		void operator()(MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) override {
			++_hit_count;
			AnsiString	text{ region.begin() + start, region.begin() + end };
			std::cout << "start: " << start << ", end: " << end << ", text: '" << text << "', keyword_index: " << keyword_index << ", _hit_count: " << _hit_count << "\n";
		}
	};
};

TEST_F(LightGrepTest, Search) {
	TestParams const  &	params{ *(TestParams*)this };
	LG_ProgramOptions	prog_opts{ static_cast<char>(params._automaton_kind) };
	char const		  * beg = &*params._search_region.begin();
	LightGrepTest::CallbackImpl cb;

	EXPECT_FALSE((_err = _worker->setup(params._patterns, params._default_encodings, prog_opts))) << to_string(_err.get());
	EXPECT_FALSE((_err = _worker->search(MemoryRegion(beg, beg + params._search_region.length()), 0, cb))) << to_string(_err.get());
	EXPECT_EQ(cb._hit_count, params._expected_hits);
}

/*
INSTANTIATE_TEST_CASE_P(SearchInstantiation, LightGrepTest,
	(std::list<TestParams>{
			{"ASCII"}, 
			Automaton::DFA, {
				{"123", PatternKind::FixedString, CaseSensitive::No},
				{"abc", PatternKind::FixedString, CaseSensitive::No},
			},
			"123abcABC",
			3
		}
	)
)
*/

TEST_F(LightGrepTest, SimpleSearch) {
	using			Tokenizer = boost::tokenizer<boost::char_separator<char>>;
	CallbackImpl	cb;
	Patterns		patterns;
	AnsiString		strs{ "123 abc cba 321 ABC CBA" };
	char const* beg = &*strs.begin();
	Tokenizer		tokenizer(strs);
	LG_ProgramOptions	prog_opts{ static_cast<char>(_automaton_kind) };

	for (auto it = tokenizer.begin(), end = tokenizer.end(); it != end; ++it)
		patterns.emplace_back(*it, PatternKind::FixedString, CaseSensitive::No);

	EXPECT_FALSE((_err = _worker->setup(patterns, _default_encodings, prog_opts))) << to_string(_err.get());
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
	LG_ProgramOptions	prog_opts{ static_cast<char>(_automaton_kind) };

	EXPECT_TRUE((_err = _worker->setup(patterns, _default_encodings, prog_opts))) << "pattern: " << to_string(patterns);
	EXPECT_EQ(count(_err.get()), patterns.size());
}

TEST_F(LightGrepTest, RegexWideHexCharacters) {
	PatternDef		pattern{ R"(\x{1D11E})", PatternKind::GREP, CaseSensitive::Yes };
	char16_t		str[]{ u"𝄞" };
	char const* b = reinterpret_cast<char const*>(begin(str));
	char const* e = reinterpret_cast<char const*>(end(str));
	CallbackImpl	cb;
	LG_ProgramOptions	prog_opts{ static_cast<char>(_automaton_kind) };

	EXPECT_FALSE((_err = _worker->setup(Patterns{ pattern }, _default_encodings, prog_opts))) << to_string(_err.get()) << ", pattern: " << to_string(pattern);
	EXPECT_FALSE((_err = _worker->search(finder::MemoryRegion(b, e), 0, cb))) << to_string(_err.get()) << ", pattern: " << to_string(pattern);
	EXPECT_EQ(cb._hit_count, 1);
}

