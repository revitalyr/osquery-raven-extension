//LightGrepTest.cpp

#include "tests_pch.h"

#include <boost/thread/once.hpp>

#include <unicode/regex.h>
#include <unicode/udata.h>

#include "bin_obj.h"
#include "UniConv.h"
#include "lg_tests_utils.h"
#include "colored_ostream.h"

using namespace raven_color_ns;
using namespace finder;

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
struct EncodedZone {
	AnsiString		_encoding;
	MemoryRegion	_data;
	friend std::ostream& operator<<(std::ostream& ostr, EncodedZone const& zone) {
		return ostr << "_encoding: " << zone._encoding << ", _data: '" << zone._data << "'";
	}
};
using	EncodedZones = std::vector<EncodedZone>;
using	Counts	= std::vector<size_t>;
using	Data	= std::vector<byte>;

MemoryRegion as_MemoryRegion(Data const & data_holder) {
	return { &*data_holder.begin(), &*data_holder.begin() + data_holder.size() };
}

struct TestParams {
	Automaton		_automaton_kind;
	Patterns		_patterns;
	Data			_data_holder;
	EncodedZones	_zones;
	Counts			_expected_hits;
};

inline std::ostream& operator<<(std::ostream& os, TestParams const& params) {
	return os
		<< "\n_zones: " << ::testing::PrintToString(params._zones)
		<< "\n_automaton_kind: " << to_string(params._automaton_kind)
		<< "\n_patterns: '" << ::testing::PrintToString(params._patterns) << "'"
		<< "\n_expected_hits: " << ::testing::PrintToString(params._expected_hits)
		;
}

struct LightGrepTest : public ::testing::TestWithParam<TestParams> {
	LightGrepPtr	_worker = finder::create();
	ErrorInfo::Ptr	_err;

	void SetUp() override {
		initICUData();
	}

	struct CallbackImpl : public finder::Callback {
		Counts			_hit_count;
		Patterns const&	_patterns;
		Counts			_enc_sizes;

								CallbackImpl(Patterns const& patterns) 
									: _patterns{ patterns }
								{
									size_t		total{ 0 };

									_enc_sizes.reserve(_patterns.size());
									for (auto const& pat : _patterns) {
										_enc_sizes.push_back(pat._encodings.size());
										total += pat._encodings.size();
									}

									_hit_count.resize(total);
								}

			PatternDef const &	get_pattern(uint32_t keyword_index, size_t *enc_no) const {
				size_t	i{ keyword_index };
				auto	it{	std::find_if(_patterns.begin(), _patterns.end(), [&i](auto const& pat) {
								auto	n{ pat._encodings.size() };

								if (i < n)
									return true;
								i -= n;
								return false;
							})};

							if (it == _patterns.end())
								BOOST_THROW_EXCEPTION(std::out_of_range(std::to_string(keyword_index)));

							*enc_no = i;
							return *it;
						}

			AnsiString	pattern(uint32_t keyword_index) const {
							size_t	enc_no;
							auto	pat{ get_pattern(keyword_index, &enc_no) };
							return pat._pattern;
						}

			AnsiString	encoding(uint32_t keyword_index) const {
							size_t	enc_no;
							auto	pat{ get_pattern(keyword_index, &enc_no) };
							return pat._encodings[enc_no];
						}

			void		operator()(MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) override {
							++_hit_count.at(keyword_index);
							//AnsiString	text{ region.begin() + start, region.begin() + end };
							//std::clog	<< "_hit_count[" << encoding(keyword_index) 
							//			<< ": " << pattern(keyword_index) << "]: " << _hit_count[keyword_index] 
							//			<< ", start: " << start << ", end: " << end << ", text: '" << text << "'\n";
						}
	};
};

TEST_P(LightGrepTest, Search) {
	TestParams const  &	params{ GetParam() };
	CallbackImpl		cb(params._patterns);

	EXPECT_FALSE((_err = _worker->setup(params._patterns, params._automaton_kind)))
					<< Ctrl(Color::FG_RED) << *_err << Ctrl(Color::FG_DEFAULT);

	for (auto const& zone : params._zones) {
		auto const& search_region{ zone._data };

//		std::clog << zone._encoding << ": '" << search_region << "'" << std::endl;

		EXPECT_FALSE((_err = _worker->search(search_region, 0, cb)))
					<< Ctrl(Color::FG_RED) << *_err << Ctrl(Color::FG_DEFAULT);
	}
	EXPECT_GE(cb._hit_count, params._expected_hits) << Ctrl(Color::FG_RED) << "params: " << params << Ctrl(Color::FG_DEFAULT);;
}

std::list<TestParams>	g_params;

void fill_case(	AnsiStringArray const& str_patterns, 
				AnsiStringArray const& encodings, 
				PatternKind kind, 
				CaseSensitive case_sens, 
				AnsiString const& search_area, 
				Automaton automaton)
{
	using			namespace icu;
	using			namespace raven_utils_ns;
	using			CallbackImpl = LightGrepTest::CallbackImpl;

	initICUData();

	g_params.emplace_back();

	auto			get_flags		{ [case_sens, kind]()->uint32_t {
										uint32_t flags = 0;
										if (case_sens == CaseSensitive::No)		flags |= UREGEX_CASE_INSENSITIVE;
										if (kind == PatternKind::FixedString)	flags |= UREGEX_LITERAL;
										return flags;
									} };
	TestParams	  &	params			{ g_params.back() };
	auto		  &	patterns		{ params._patterns };
	auto		  &	data_holder		{ params._data_holder};
	auto		  &	expected_hits	{ params._expected_hits };
	EncodedZones  &	zones			{ params._zones };
	size_t			hits_size		{ str_patterns.size() * encodings.size() };
	size_t			encodings_cnt	{ encodings.size() };
	UErrorCode		status			{ U_ZERO_ERROR };
	UnicodeString	u_str			{ UnicodeString::fromUTF8(search_area) };
	size_t			max_char_size	{ 4 };
	size_t			holder_offset	{ 0 };


	for (auto const& pat : str_patterns)
		patterns.push_back({ pat, encodings, kind, case_sens });

	params._automaton_kind = automaton;
	expected_hits.resize(hits_size);
	data_holder.resize(search_area.length() * hits_size * max_char_size);
	zones.resize(encodings_cnt);

	for (size_t enc_no = 0; enc_no < encodings_cnt; ++enc_no) {
		AnsiString const  &	encoding{ encodings[enc_no] };
		UniConv				uni_conv{ encoding };
		CharBuffer			chars	{ uni_conv.fromUTF8(search_area) };

		std::copy(chars.begin(), chars.end(), &data_holder[holder_offset]);
		zones[enc_no]._encoding = encoding;
		zones[enc_no]._data = MemoryRegion{ &data_holder[holder_offset], 
											&data_holder[ (holder_offset += chars.size()) ] };
	}

	for (size_t pat_no = 0; pat_no < patterns.size(); ++pat_no) {
		auto const		  &	pattern	{ patterns[pat_no] };
		uint32_t			flags	{ get_flags() };
		UnicodeString		re_str	{ UnicodeString::fromUTF8(pattern._pattern) };
		RegexMatcher		re		{ re_str, flags, status };
		
		ASSERT_TRUE(U_SUCCESS(status)) << "RegexMatcher fail: " << u_errorName(status);
		for (size_t enc_no = 0; enc_no < encodings_cnt; ++enc_no) {
			ASSERT_TRUE(U_SUCCESS(status)) << "ucnv_fromUnicode fail: " << u_errorName(status);

			re.reset(u_str);
			while (re.find(status)) {
				ASSERT_TRUE(U_SUCCESS(status)) << "re.find fail: " << u_errorName(status);
				++expected_hits[pat_no * encodings_cnt + enc_no];
			}
		}
	}
}

struct ParamHelper {
	ParamHelper() {
		AnsiStringArray		encodings		{ u8"UTF-8", u8"UTF-16LE", u8"ASCII", u8"UTF-32BE" };
		AnsiStringArray		simple_strings	{ u8"123", u8"abc", u8"ABC" };
		AnsiString			simple_region	{ u8"***** 123 abc ABC aBc *****" };
		AnsiStringArray		regex_strings	{ u8R"(\d{3})", u8R"(\D{3})" };
		AnsiString			regex_region	{ u8"***** 123 abc ABC *****" };

		try {
			for (auto const& encoding : encodings) {
				for (auto automaton : std::set<Automaton>{ Automaton::NFA, Automaton::DFA }) {
					for (auto case_sens : std::set<CaseSensitive>{ CaseSensitive::No, CaseSensitive::Yes }) {
						fill_case(regex_strings, encodings, PatternKind::GREP, case_sens, regex_region, automaton);
						fill_case(simple_strings, encodings, PatternKind::FixedString, case_sens, simple_region, automaton);
					}
				}
			}
		}
		catch (std::exception const& ex) {
			std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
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

