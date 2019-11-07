//LightGrepTest.cpp

#include "tests_pch.h"

#include <iostream>
#include <sstream>

#include <boost/tokenizer.hpp>
#include <boost/thread.hpp>

#include <unicode/ucnv.h>
#include <unicode/stringpiece.h>
#include <unicode/regex.h>
#include <unicode/udata.h>

#include "gtest/gtest.h"
#include "bin_obj.h"
#include "LightGrep.h"
#include "RavenUtils.h"
#include "colored_ostream.h"

using namespace raven_color_ns;
using namespace finder;

template<class Container, typename = typename Container::iterator >
AnsiString	to_string(Container const& container, const char* delim = "\n");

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
		<< ", encodings: " << to_string(pat_def._encodings)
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

template<class Container, typename>
AnsiString	to_string(Container const& container, const char * delim) {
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
struct  EncodedData;
using	Counts	= std::vector<size_t>;
using	Data	= std::vector<byte>;

MemoryRegion as_MemoryRegion(Data const & data_holder) {
	return { &*data_holder.begin(), &*data_holder.begin() + data_holder.size() };
}

struct TestParams {
	Automaton	_automaton_kind;
	Patterns	_patterns;
	Data		_search_region;	
	Counts		_expected_hits;
};

inline std::ostream& operator<<(std::ostream& os, TestParams const& params) {
	return os
		<< "\n_search_region: " << as_MemoryRegion(params._search_region)
		<< "\n_automaton_kind: " << to_string(params._automaton_kind)
		<< "\n_patterns: '" << to_string(params._patterns, ",") << "'"
		<< "\n_expected_hits: " << to_string(params._expected_hits, ",")
		;
}

struct LightGrepTest : public ::testing::TestWithParam<TestParams> {
	LightGrepPtr	_worker;
	ErrorInfo::Ptr	_err;

	void SetUp() override {
		using		namespace boost;

		try
		{
			_worker = finder::create();
			//std::cout << "loaded '" << _worker->name() << "' " << std::hex << _worker.get() << "\n";
		}
		catch (const std::exception & ex)
		{
			FAIL() << Ctrl(Color::FG_RED) << typeid(ex).name() << ": " << ex.what() << Ctrl(Color::FG_DEFAULT);
		}
	}
	void TearDown() override {
		_worker.reset();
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

			AnsiString const &	pattern(uint32_t keyword_index) const {
									size_t	enc_no;
									auto	pat{ get_pattern(keyword_index, &enc_no) };
									return pat._pattern;
								}

			AnsiString const &	encoding(uint32_t keyword_index) const {
									size_t	enc_no;
									auto	pat{ get_pattern(keyword_index, &enc_no) };
									return pat._encodings[enc_no];
								}

			void			operator()(MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) override {
			++_hit_count.at(keyword_index);
			AnsiString	text{ region.begin() + start, region.begin() + end };

			std::clog	<< "_hit_count[" << encoding(keyword_index) 
						<< ": " << pattern(keyword_index) << "]: " << _hit_count[keyword_index] 
						<< ", start: " << start << ", end: " << end << ", text: '" << text << "'\n";
		}
	};
};

TEST_P(LightGrepTest, Search) {
	TestParams const  &	params{ GetParam() };
	MemoryRegion		search_region{ as_MemoryRegion(params._search_region) };
	CallbackImpl		cb(params._patterns);

	std::clog << search_region << std::endl;

	EXPECT_FALSE((_err = _worker->setup(params._patterns, params._automaton_kind)))
		<< Ctrl(Color::FG_RED) << *_err << Ctrl(Color::FG_DEFAULT);;
	EXPECT_FALSE((_err = _worker->search(search_region, 0, cb)))
		<< Ctrl(Color::FG_RED) << *_err << Ctrl(Color::FG_DEFAULT);;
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

	using			namespace icu;
	using			namespace raven_utils_ns;
	using			CallbackImpl = LightGrepTest::CallbackImpl;

	struct EncodedZone
	{
		AnsiString	_encoding;
		char const*	_begin;
		char const*	_end;
	};
	using			EncodedZones = std::vector<EncodedZone>;

	auto			get_flags		{ [case_sens, kind]()->uint32_t {
										uint32_t flags = 0;
										if (case_sens == CaseSensitive::No)		flags |= UREGEX_CASE_INSENSITIVE;
										if (kind == PatternKind::FixedString)	flags |= UREGEX_LITERAL;
										return flags;
									} };
	auto		  &	patterns		{ params._patterns };
	auto		  &	data_holder		{ params._search_region};
	auto		  &	expected_hits	{ params._expected_hits };
	size_t			hits_size		{ CallbackImpl { patterns }._hit_count.size() };
	UErrorCode		status			{ U_ZERO_ERROR };
	UnicodeString	u_str			{ UnicodeString::fromUTF8(search_area) };
	size_t			max_char_size	{ 4 };
	size_t			holder_size		{ 0 };
	const UChar	  *	sourceLimit		{ u_str.getBuffer() + u_str.length() };

	expected_hits.resize(hits_size);
	data_holder.resize(search_area.length() * hits_size* max_char_size);

	for (auto const& pat : str_patterns)
		patterns.push_back({ pat, kind, case_sens });

	char		  *	recorded		{ &*data_holder.begin() };
	char		  *	targetLimit		{ recorded + data_holder.size() };
	EncodedZones	zones			{ encodings_cnt };

	for (size_t enc_no = 0; enc_no < encodings_cnt; ++enc_no) {
		AnsiString const  &	encoding	{ encodings[enc_no] };
		ConverterPtr		conv		{ ucnv_open(encoding.c_str(), &status), ucnv_close };
		const UChar		  *	source		{ u_str.getBuffer() };
		char			  *	target		{ recorded + holder_size };
		char			  *	targetLimit	{ recorded + data_holder.size() };

		ASSERT_TRUE(U_SUCCESS(status)) << "Converter fail";

		zones[enc_no]._encoding = encoding;
		zones[enc_no]._begin = target;

		ucnv_fromUnicode(conv.get(), &target, targetLimit, &source, sourceLimit, NULL, TRUE, &status);
		ASSERT_TRUE(U_SUCCESS(status)) << "ucnv_fromUnicode fail";

		zones[enc_no]._end = target;
		holder_size = std::distance(recorded, target);
	}

	data_holder.resize(holder_size);

	for (size_t pat_no = 0; pat_no < patterns.size(); ++pat_no) {
		auto const		  &	pattern	{ patterns[pat_no] };
		uint32_t			flags	{ get_flags() };
		UnicodeString		re_str	{ UnicodeString::fromUTF8(pattern._pattern) };
		RegexMatcher		re		{ re_str, flags, status };
		
		ASSERT_TRUE(U_SUCCESS(status)) << "RegexMatcher fail";
		for (size_t enc_no = 0; enc_no < encodings_cnt; ++enc_no) {
			ASSERT_TRUE(U_SUCCESS(status)) << "ucnv_fromUnicode fail";

			re.reset(u_str);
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
		ListOfArrays		encodings		{ {u8"UTF-8", u8"UTF-16LE"}, {u8"ASCII"} };
		AnsiStringArray		simple_strings	{ u8"123", u8"abc", u8"ABC" };
		AnsiString			simple_region	{ u8"***** 123 abc ABC aBc *****" };
		AnsiStringArray		regex_strings	{ u8R"(\d{3})", u8R"(\D{3})" };
		AnsiString			regex_region	{ u8"***** 123 abc ABC *****" };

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

