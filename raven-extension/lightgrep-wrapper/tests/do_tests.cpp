//do_tests.cpp

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <Wincon.h>

#include <iostream>
#include <sstream>

#include <boost/dll/import.hpp>
#include <boost/dll/runtime_symbol_info.hpp>
#include <boost/filesystem.hpp>
#include <boost/function.hpp>
#include <boost/range.hpp>
#include <boost/thread.hpp>
#include <boost/tokenizer.hpp>
#include <boost/process.hpp>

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
		", Kind: " << to_string(pat_def._kind)
		<< ",  CaseSensitive: " << to_string(pat_def._case_sensitive) << '\n';

	return buf.str();
}

AnsiString	to_string(Patterns const& pats) {
	std::ostringstream	buf;

	for (auto const& pat : pats)
		buf << to_string(pat) << '\n';

	return buf.str();
}

//----------------------------------------------------------------------------------------------
using namespace boost;
namespace		bp = boost::process;

struct RavenMemLightgrepTest : public ::testing::Test {
	bp::child	_raven_extension;

	void SetUp() override {
		FilePath	bin_path{ dll::program_location().parent_path() / "raven-extension" };

		_raven_extension = bp::child(bin_path);
	}

	void TearDown() override {
		_raven_extension.terminate();
	}

};

TEST_F(RavenMemLightgrepTest, Search) {
	PROCESSENTRY32	entry{ sizeof(PROCESSENTRY32) };
	HANDLE			snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL);

	if (Process32First(snapshot, &entry) == TRUE) {
		while (Process32Next(snapshot, &entry) == TRUE) {
			if (_stricmp(entry.szExeFile, "osqueryi.exe") == 0) {
				???
				if (AttachConsole(entry.th32ProcessID)) {

				}
			}
		}
	}

	CloseHandle(snapshot);

}

//----------------------------------------------------------------------------------------------
struct TestParams {
	AnsiStringArray	_default_encodings;
	Automaton		_automaton_kind;
	Patterns		_patterns;
	AnsiString		_search_region;
	size_t			_expected_hits;
};

struct LightGrepTest : public ::testing::TestWithParam<TestParams> {
	using			Creator = boost::function<LightGrepPtr()>;
	Creator			_creator;
	LightGrepPtr	_worker;
	LG_ErrorPtr		_err;

	void SetUp() override {
		FilePath	bin_path{ dll::program_location().parent_path() / "lightgrep-wrapper-msvc" };

		_creator = dll::import_alias<LightGrepPtr()>(bin_path, "create_instance", dll::load_mode::append_decorations);
		_worker = _creator();

		std::cout << "loaded '" << _worker->name() << "' " << std::hex << _worker.get() << "\n";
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

TEST_P(LightGrepTest, Search) {
	TestParams const& params{ GetParam() };
	LG_ProgramOptions	prog_opts{ static_cast<char>(params._automaton_kind) };
	char const* beg = &*params._search_region.begin();
	CallbackImpl		cb;

	std::cout << "_worker: " << std::hex << _worker.get() << "\n";
	EXPECT_FALSE((_err = _worker->setup(params._patterns, params._default_encodings, prog_opts))) << to_string(_err.get());
	EXPECT_FALSE((_err = _worker->search(MemoryRegion(beg, beg + params._search_region.length()), 0, cb))) << to_string(_err.get());
	EXPECT_EQ(cb._hit_count, params._expected_hits);
}

TestParams	t{
			{"ASCII"},
			Automaton::DFA,
			{
				{"123", PatternKind::FixedString, CaseSensitive::No},
				{"abc", PatternKind::FixedString, CaseSensitive::No},
			},
			"123abcABC",
			3
};

std::list<TestParams>	g_params
{
	{
		{"ASCII"},
			Automaton::DFA,
		{
			{"123", PatternKind::FixedString, CaseSensitive::No},
			{"abc", PatternKind::FixedString, CaseSensitive::No},
		},
		"123abcABC",
		3
	}
};


INSTANTIATE_TEST_CASE_P(SearchInstantiation, LightGrepTest, ::testing::ValuesIn(g_params));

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