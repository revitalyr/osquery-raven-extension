//LightGrepTest.cpp

#include "tests_pch.h"

#include <exception>
#include <random> 
//#include <algorithm> 

#include <boost/thread/once.hpp>

#include <unicode/regex.h>
#include <unicode/udata.h>

#include "LightGrepTest.h"
#include "TestEnv.h"

#include "bin_obj.h"
#include "UniConv.h"
#include "lg_tests_utils.h"

namespace {
	void initICUData() {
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
	}
}

//----------------------------------------------------------------------------------------------

inline std::ostream& operator<<(std::ostream& ostr, LG_SearchHit const& hit) {
	return ostr << boost::format("Start=0x%|1$x| (%|1$d|), End=0x%|2$x| (%|2$d|), KeywordIndex=%|3$d|") % hit.KeywordIndex % hit.Start % hit.End;
}

inline std::ostream& operator<<(std::ostream& ostr, EncodedZone const& zone) {
	return ostr << "_encoding: " << zone._encoding << ", _data: '" << zone._data << "'";
}

inline std::ostream& operator<<(std::ostream& os, TestParams const& params) {
	return os
		<< "\n_zones: " << ::testing::PrintToString(params._zones)
		<< "\n_automaton_kind: " << to_string(params._automaton_kind)
		<< "\n_patterns: '" << ::testing::PrintToString(params._patterns) << "'"
		//<< "\n_expected_hits: " << ::testing::PrintToString(params._expected_hits)
		;
}

void LightGrepTest::SetUp() {
	initICUData();
}

LightGrepTest::CallbackImpl::CallbackImpl(Patterns const& patterns)
	: _patterns{ patterns }
{ }

void LightGrepTest::CallbackImpl::operator()(MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) {
	_hits.push_back({start, end, keyword_index});
	//++_hit_count.at(keyword_index);
	//AnsiString	text{ region.begin() + start, region.begin() + end };
	//std::clog	<< "_hit_count[" << encoding(keyword_index) 
	//			<< ": " << pattern(keyword_index) << "]: " << _hit_count[keyword_index] 
	//			<< ", start: " << start << ", end: " << end << ", text: '" << text << "'\n";
}

LightGrepTest::TearDownGuard::TearDownGuard(LightGrepTest& inst)
	: _excpt_cnt(std::uncaught_exceptions())
	, _inst(inst)
{ }

LightGrepTest::TearDownGuard::~TearDownGuard() {
	if (std::uncaught_exceptions() > _excpt_cnt) {
		_inst.TearDown();
		TestEnv::instance->TearDown();
	}
}

AnsiString	LightGrepTest::rand_str(size_t len, unsigned int seed) {
	using			UniformDistr = std::uniform_int_distribution<int>;
	std::mt19937	gen{ seed };
	UniformDistr	uid('0', 'z');
	AnsiString		result(len, '\0');
	
	for (auto& ch : result)
		ch = uid(gen);

	return result;
}

TEST_P(LightGrepTest, Search) {
	TestParams const  &	params{ GetParam() };
	CallbackImpl		cb(params._patterns);

	EXPECT_FALSE((_err = _worker->setup(params._patterns, params._automaton_kind))) << *_err;

	for (auto const& zone : params._zones) {
		auto const& search_region{ zone._data };

//		std::clog << zone._encoding << ": '" << search_region << "'" << std::endl;

		EXPECT_FALSE((_err = _worker->search(search_region, 0, cb))) << *_err;
	}
	//EXPECT_GE(cb._hit_count, params._expected_hits) << "params: " << params;
}

std::list<TestParams>	g_params;

uint32_t get_icu_flags(CaseSensitive case_sens, PatternKind kind) {
	uint32_t flags = 0;
	if (case_sens == CaseSensitive::No)		flags |= UREGEX_CASE_INSENSITIVE;
	if (kind == PatternKind::FixedString)	flags |= UREGEX_LITERAL;
	return flags;
}

void fill_case(	AnsiStringArray const& str_patterns, 
				AnsiStringArray	encodings, 
				PatternKind kind, 
				CaseSensitive case_sens, 
				AnsiString const& search_area, 
				Automaton automaton,
				TestParams **test_params_ptr)
{
	using			namespace icu;
	using			namespace raven_utils_ns;
	using			CallbackImpl = LightGrepTest::CallbackImpl;

	initICUData();

	g_params.emplace_back();
	*test_params_ptr = &g_params.back();

	if(encodings.empty())
		encodings.emplace_back("UTF-8");

	TestParams	  &	params			{ **test_params_ptr };
	auto		  &	patterns		{ params._patterns };
	auto		  &	data_holder		{ params._data_holder};
	EncodedZones  &	zones			{ params._zones };
	size_t			encodings_cnt	{ encodings.size() };
	UErrorCode		status			{ U_ZERO_ERROR };
	size_t			max_char_size	{ 4 };
	size_t			holder_offset	{ 0 };

	ASSERT_GT(str_patterns.size(), 0);
	ASSERT_GT(encodings_cnt, 0);

	for (auto const& pat : str_patterns)
		patterns.push_back({ pat, encodings, kind, case_sens });

	params._automaton_kind = automaton;
	data_holder.resize(search_area.length() * patterns.size() * encodings_cnt * max_char_size);
	zones.resize(encodings_cnt);

	for (size_t enc_no = 0; enc_no < encodings_cnt; ++enc_no) {
		AnsiString const  &	encoding	{ encodings[enc_no] };
		EncodedZone		  &	zone		{ zones[enc_no] };
		UniConv				uni_conv	{ encoding };
		CharBuffer			chars		{ uni_conv.fromUTF8(search_area) };

		std::copy(chars.begin(), chars.end(), &data_holder[holder_offset]);
		zone._encoding = encoding;
		zone._data = MemoryRegion{ &data_holder[holder_offset], &data_holder[holder_offset + chars.size()] };
		zone._char_size = chars.size() / search_area.size();
		zone._holder_offset = holder_offset;
		holder_offset += chars.size();
	}

	for (size_t pat_no = 0; pat_no < patterns.size(); ++pat_no) {
		auto const		  &	pattern		{ patterns[pat_no] };
		uint32_t			flags		{ get_icu_flags(case_sens, kind) };
		UnicodeString		re_str		{ UnicodeString::fromUTF8(pattern._pattern) };
		RegexMatcher		re			{ re_str, flags, status };

		ASSERT_TRUE(U_SUCCESS(status)) << "RegexMatcher fail: " << u_errorName(status);
		for (size_t enc_no = 0; enc_no < encodings_cnt; ++enc_no) {
			auto const	  &	zone		{ zones[enc_no] };
			const char	  *	codepage_data{reinterpret_cast<const char*>(zone._data.begin()) };
			int32_t			data_length	{ static_cast<int32_t>(zone._data.size()) };
			UnicodeString	u_str		{ codepage_data, data_length, zone._encoding.c_str() };

			ASSERT_TRUE(U_SUCCESS(status)) << "ucnv_fromUnicode fail: " << u_errorName(status);

			re.reset(u_str);
			while (re.find(status)) {
				ASSERT_TRUE(U_SUCCESS(status)) << "re.find fail: " << u_errorName(status);
				auto		start		{ re.start(status) * zone._char_size + zone._holder_offset };
				auto		end			{ re.end(status) * zone._char_size + zone._holder_offset };
				auto		keyword_ind	{ uint32_t(pat_no * encodings_cnt + enc_no) };

				zones[enc_no]._expected_hits.push_back({ start, end, keyword_ind});
				LOG(INFO) << "'" << zone._encoding << "' _expected_hits: " << zones[enc_no]._expected_hits.back();
				ASSERT_TRUE(U_SUCCESS(status)) << "re.start fail: " << u_errorName(status);
			}
		}
	}
}

struct ParamHelper {
	void	generate() {
		AnsiStringArray		encodings{ u8"UTF-8", u8"UTF-16LE", u8"ASCII", u8"UTF-32BE" };
		AnsiStringArray		simple_strings{ u8"123", u8"abc", u8"ABC" };
		AnsiString			simple_region{ u8"***** 123 abc ABC aBc *****" };
		AnsiStringArray		regex_strings{ u8R"(\d{3})", u8R"(\D{3})" };
		AnsiString			regex_region{ u8"***** 123 abc ABC *****" };
		TestParams* dummy;

		try {
			for (auto const& encoding : encodings) {
				for (auto automaton : std::set<Automaton>{ Automaton::NFA, Automaton::DFA }) {
					for (auto case_sens : std::set<CaseSensitive>{ CaseSensitive::No, CaseSensitive::Yes }) {
						fill_case(regex_strings, encodings, PatternKind::GREP, case_sens, regex_region, automaton, &dummy);
						fill_case(simple_strings, encodings, PatternKind::FixedString, case_sens, simple_region, automaton, &dummy);
					}
				}
			}
		}
		catch (std::exception const& ex) {
			std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
		}
	}
	
	template <class ParamType>
	AnsiString operator()(const ::testing::TestParamInfo<ParamType>& info) {
		static size_t		g_count;
		std::stringstream	ss;
		TestParams const  & param { info.param };
		auto const		  &	p{ param._patterns[0]};

		if(g_params.empty())
			generate();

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

