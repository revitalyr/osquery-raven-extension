//do_tests.cpp

#include "pch.h"

#include <iostream>
#include <sstream>

#include <boost/function.hpp>
#include <boost/range.hpp>
#include <boost/thread.hpp>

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

AnsiString	to_string(LG_Error const* err) {
	std::ostringstream	buf;

	for (; err; err = err->Next) 
		buf << "pattern #" << err->Index << ": " << err->Message << '\n';

	return buf.str();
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

struct LightGrepTest : public ::testing::Test {
	AnsiStringArr		_default_encodings{ "UTF-16LE", "UTF-32BE" };
	LG_ProgramOptions	_prog_opts{ static_cast<char>(Automaton::NFA) };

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
};

TEST_F(LightGrepTest, RegexWideHexCharacters) {
	PatternDef	pattern{ R"(\x{1D11E})", PatternKind::GREP, CaseSensitive::Yes };
	char16_t	str[]{ u"𝄞" };
	char const* b = reinterpret_cast<char const*>(begin(str));
	char const* e = reinterpret_cast<char const*>(end(str));

	struct {
		size_t	_hit_count = 0;

		void operator()(uint64_t start, uint64_t end, uint32_t keyword_index) {
			++_hit_count;
			std::cout << "start: " << start << ", end: " << end << ", keyword_index: " << keyword_index << ", _hit_count: " << _hit_count << "\n";
		}
	} cb;

	EXPECT_FALSE( (_err = _worker->setup(Patterns{ pattern }, _default_encodings, _prog_opts)) ) << "pattern: " << to_string(pattern);
	EXPECT_FALSE( (_err = _worker->search(finder::MemoryRegion(b, e), 0, cb)) ) << "pattern: " << to_string(pattern);
	EXPECT_EQ(cb._hit_count, 1);
}
	
TEST_F(LightGrepTest, ForbiddenRegexStringLineMatchAnchors) {
	Patterns	patterns{ 
							{ R"(^123)", PatternKind::GREP, CaseSensitive::Yes },
							{ R"(123$)", PatternKind::GREP, CaseSensitive::Yes },
							{ R"(123\A456)", PatternKind::GREP, CaseSensitive::Yes },
							{ R"(123\Z456)", PatternKind::GREP, CaseSensitive::Yes },
							{ R"(123\z456)", PatternKind::GREP, CaseSensitive::Yes },
							{ R"(123\G456)", PatternKind::GREP, CaseSensitive::Yes },
				};

	EXPECT_TRUE((_err = _worker->setup(patterns, _default_encodings, _prog_opts))) << "pattern: " << to_string(patterns);
	EXPECT_EQ(count(_err.get()), patterns.size());
}


/*
namespace finder {
bool do_tests(LightGrepPtr plugin) {
		LightGrepPtr	plugin{ finder::create() };

		if (auto err = finder::do_tests(plugin))

			std::cout << "Done\n";

		LG_ErrorPtr				err;
		Patterns				patterns{
											{ "^123\tUTF-8", PatternKind::GREP, CaseSensitive::Yes },
											{ "abc\tASCII", PatternKind::FixedString, CaseSensitive::No },
								};
		AnsiStringArr			default_encodings{ "UTF-16", "UTF-32" };
		LG_ProgramOptions		prog_opts{ static_cast<char>(Automaton::NFA) };

		try {
			std::cout << "Loaded '" << plugin->name() << "'" << std::endl;

			if (!(err = plugin->setup(patterns, default_encodings, prog_opts))) {
				std::cerr << "test failed: " << finder::to_string(err.get()) << std::endl;
				return false;
			}
		}
		catch (std::exception const& ex) {
			std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
		}

		return !err;
	}

}//namespace finder
*/
