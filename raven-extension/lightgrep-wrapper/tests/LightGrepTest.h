//LightGrepTest.h
#pragma once

#include <vector>

#include <gtest/gtest.h>

#include "LightGrep.h"

using namespace	finder;

using Hits				= std::list<LG_SearchHit>;

struct EncodedZone {
	AnsiString			_encoding;
	Hits				_expected_hits;
	MemoryRegion		_data;
	size_t				_holder_offset;
	size_t				_char_size;
};

using	EncodedZones	= std::vector<EncodedZone>;
using	Data			= std::vector<char>;

struct TestParams {
	Automaton			_automaton_kind;
	Patterns			_patterns;
	Data				_data_holder;
	EncodedZones		_zones;
};

struct LightGrepTest : public ::testing::TestWithParam<TestParams> {
	LightGrepPtr		_worker = finder::create();
	ErrorInfo::Ptr		_err;

	void				SetUp() override;
	static AnsiString	rand_str(size_t len, unsigned int seed);

	struct CallbackImpl 
		: public finder::Callback 
	{
		Patterns const&	_patterns;
		Hits			_hits;

						CallbackImpl(Patterns const& patterns);
		void			operator()(MemoryRegion const& region, const LG_SearchHit* const hit, const LG_PatternInfo* info, std::string const& context) override;
	};

	struct TearDownGuard {
		LightGrepTest&	_inst;
		size_t			_excpt_cnt;

						TearDownGuard(LightGrepTest& inst);
						~TearDownGuard();
	};

};

uint32_t	get_icu_flags	(CaseSensitive case_sens, 
							PatternKind kind);
void		fill_case		(AnsiStringArray const&	str_patterns,
							AnsiStringArray			encodings,
							PatternKind				kind,
							CaseSensitive			case_sens,
							AnsiString const	  &	search_area,
							Automaton				automaton, 
							TestParams			 ** test_params_ptr);
