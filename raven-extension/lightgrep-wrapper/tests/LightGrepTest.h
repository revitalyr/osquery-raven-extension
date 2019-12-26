//LightGrepTest.h
#pragma once

#include "LightGrep.h"

using namespace	finder;

struct EncodedZone {
	AnsiString		_encoding;
	MemoryRegion	_data;
};

using	EncodedZones= std::vector<EncodedZone>;
using	Data		= std::vector<byte>;
using	Counts		= std::vector<size_t>;

struct TestParams {
	Automaton		_automaton_kind;
	Patterns		_patterns;
	Data			_data_holder;
	EncodedZones	_zones;
	Counts			_expected_hits;
};

struct LightGrepTest : public ::testing::TestWithParam<TestParams> {
	LightGrepPtr	_worker = finder::create();
	ErrorInfo::Ptr	_err;

	void SetUp() override;

	struct CallbackImpl : public finder::Callback {
		Counts			_hit_count;
		Patterns const& _patterns;
		Counts			_enc_sizes;

							CallbackImpl(Patterns const& patterns);
		PatternDef const  &	get_pattern(uint32_t keyword_index, size_t* enc_no) const;
		AnsiString			pattern(uint32_t keyword_index) const;
		AnsiString			encoding(uint32_t keyword_index) const;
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
