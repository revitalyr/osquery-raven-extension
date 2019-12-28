//LightGrepTest.h
#pragma once

#include <vector>

#include <unicode/unistr.h>
#include "LightGrep.h"

using namespace	finder;

using Hits = std::list<LG_SearchHit>;

struct EncodedZone {
	AnsiString		_encoding;
	Hits			_expected_hits;
	MemoryRegion	_data;
};

using	EncodedZones= std::vector<EncodedZone>;
using	Data		= std::vector<byte>;

struct TestParams {
	Automaton		_automaton_kind;
	Patterns		_patterns;
	Data			_data_holder;
	EncodedZones	_zones;
};

struct LightGrepTest : public ::testing::TestWithParam<TestParams> {
	LightGrepPtr	_worker = finder::create();
	ErrorInfo::Ptr	_err;

	void SetUp() override;

	struct CallbackImpl : public finder::Callback {
		Patterns const	  &	_patterns;
		Hits				_hits;

							CallbackImpl(Patterns const& patterns);
		//PatternDef const  &	get_pattern(uint32_t keyword_index, size_t* enc_no) const;
		//AnsiString			pattern(uint32_t keyword_index) const;
		//AnsiString			encoding(uint32_t keyword_index) const;
		void				operator()(MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) override;
	};
};

uint32_t	get_icu_flags	(CaseSensitive case_sens, 
							PatternKind kind);
void		fill_case		(AnsiStringArray const&	str_patterns,
							AnsiStringArray const &	encodings,
							PatternKind				kind,
							CaseSensitive			case_sens,
							AnsiString const	  &	search_area,
							Automaton				automaton, 
							TestParams			 ** test_params_ptr);
