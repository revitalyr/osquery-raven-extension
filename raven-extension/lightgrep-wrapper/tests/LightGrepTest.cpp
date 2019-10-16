//LightGrepTest.cpp

#include "tests_pch.h"

#include <iostream>
#include <sstream>
#include <regex>
#include <numeric> 

#include <boost/dll.hpp>
#include <boost/filesystem.hpp>
#include <boost/function.hpp>
#include <boost/range.hpp>
#include <boost/thread.hpp>
#include <boost/tokenizer.hpp>
#include <boost/thread.hpp>

#include <unicode/stringpiece.h>
#include <unicode/regex.h>
#include <unicode/udata.h>

#include "gtest/gtest.h"
#include "bin_obj.h"
#include "LightGrep.h"
#include "RavenUtils.h"
#include "lg_tests_utils.h"
#include "res_extract.h"
#include "colored_ostream.h"
#include "UniConv.h"

#ifdef __linux__
RAVEN_INC_BIN_RES(lightgrep_wrapper, "../liblightgrep_wrapper.so");
#endif

using namespace raven_color_ns;
using namespace finder;

//----------------------------------------------------------------------------------------------
using	namespace raven_utils_ns;
using	Buffer = UniConv::Buffer;

MemoryRegion as_MemoryRegion(Buffer const & data_holder) {
	return { &*data_holder.begin(), &*data_holder.begin() + data_holder.size() };
}

struct TestParams {
	AnsiStringArray	_encodings;
	Automaton		_automaton_kind;
	Patterns		_patterns;
	Buffer			_search_region;
	Counts			_expected_hits;
};

inline std::ostream& operator<<(std::ostream& os, TestParams const& params) {
	return os
		<< "encodings: '" << to_string(params._encodings, ",") << "'"
		<< "\n_search_region: " << as_MemoryRegion(params._search_region)
		<< "\n_automaton_kind: " << to_string(params._automaton_kind)
		<< "\n_patterns: '" << to_string(params._patterns, ",") << "'"
		<< "\n_expected_hits: " << to_string(params._expected_hits, ",")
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
			FAIL() << Ctrl(Color::FG_RED) << typeid(ex).name() << ": " << ex.what() << "(bin_path '" << bin_path.string() << "')" << Ctrl(Color::FG_DEFAULT);
		}
	}
	void TearDown() override {
		_worker.reset();
	}

};

TEST_P(LightGrepTest, Search) {
	TestParams const  &	params{ GetParam() };
	auto				encodings_cnt{ params._encodings.size() };
	MemoryRegion		search_region{ as_MemoryRegion(params._search_region) };
	CallbackImpl		cb(params._encodings, params._patterns);

	std::clog << search_region << std::endl;

	EXPECT_FALSE((_err = _worker->setup(params._patterns, params._encodings, params._automaton_kind)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_FALSE((_err = _worker->search(search_region, 0, cb)))
		<< Ctrl(Color::FG_RED) << _worker->to_string(_err) << Ctrl(Color::FG_DEFAULT);;
	EXPECT_EQ(cb._hit_count, params._expected_hits) << Ctrl(Color::FG_RED) << "params: " << params << Ctrl(Color::FG_DEFAULT);;
}

std::list<TestParams>	g_params;

void fill_case(AnsiStringArray const& str_patterns, PatternKind kind, CaseSensitive case_sens, AnsiString const& search_area, TestParams params) {

	// init icu data
	static boost::once_flag once = BOOST_ONCE_INIT;
	boost::call_once(once, [&]() {
		return res_to_file("icudata", [](void* buf, size_t size) -> bool {
			UErrorCode  status = U_ZERO_ERROR;
			udata_setCommonData(buf, &status);
			assert(status == U_ZERO_ERROR);
			return true;
		});
	});

	auto				get_flags		{ [case_sens, kind]()->uint32_t {
											uint32_t flags = 0;
											if (case_sens == CaseSensitive::No)		flags |= UREGEX_CASE_INSENSITIVE;
											if (kind == PatternKind::FixedString)	flags |= UREGEX_LITERAL;
											return flags;
										} };
	auto			  &	patterns		{ params._patterns };
	auto const		  &	encodings		{ params._encodings };
	auto			  &	data_holder		{ params._search_region};
	auto			  &	expected_hits	{ params._expected_hits };
	UErrorCode			status			{ U_ZERO_ERROR };
	auto				encodings_cnt	{ encodings.size() };
	std::list<Buffer>	buffers;

	expected_hits.resize(str_patterns.size() * encodings_cnt);

	for (auto const& pat : str_patterns)
		patterns.push_back({ pat, kind, case_sens });

	for (size_t enc_no = 0; enc_no < encodings_cnt; ++enc_no) {
		buffers.emplace_back(UniConv{ encodings[enc_no] }.fromUTF8(search_area));
	}

	data_holder.resize(
		std::accumulate(buffers.begin(), buffers.end(), 0, [](size_t sum, Buffer const& buffer) { return sum + buffer.size(); })
	);

	char			  *	dst				{ const_cast<char *>(data_holder.data())};
	for (auto const& buffer : buffers) {
		memcpy(dst, &*buffer.data(), buffer.size());
		dst += buffer.size();
	}

	using					icu::UnicodeString;
	for (size_t pat_no = 0; pat_no < patterns.size(); ++pat_no) {
		auto const		  &	pattern	{ patterns[pat_no] };
		uint32_t			flags	{ get_flags() };
		UnicodeString		re_str	{ icu::UnicodeString::fromUTF8(pattern._pattern) };
		icu::RegexMatcher	re		{ re_str, flags, status };
		size_t				enc_no	{ 0 };

		ASSERT_TRUE(U_SUCCESS(status)) << "RegexMatcher fail";

		for (auto const& buffer : buffers) {
			UnicodeString	test	{ &buffer[0], int642int32_t::convert(buffer.size()), encodings[enc_no].c_str() };

			re.reset(test);
			while (re.find(status)) {
				ASSERT_TRUE(U_SUCCESS(status));
				++expected_hits[pat_no * encodings_cnt + enc_no];
			}
			++enc_no;
		}

	}

	g_params.push_back(params);
}

struct ParamHelper {
	ParamHelper() {
		using				ListOfArrays = std::list<AnsiStringArray>;
		ListOfArrays		encodings		{ {u8"UTF-16LE"/*, u8"UTF-8"*/}/*, {u8"ASCII"} */};
		AnsiStringArray		simple_strings	{ u8"123", u8"abc", u8"ABC" };
		AnsiString			simple_region	{ u8"***** 123 abc ABC aBc *****" };
		AnsiStringArray		regex_strings	{ /*u8R"(\D{3})", u8R"(\d{3})"*/"[^0-9]{3}" };
		AnsiString			regex_region	{ u8"*123 abc ABC*" };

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

