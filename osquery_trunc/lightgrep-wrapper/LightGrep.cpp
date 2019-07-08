//LightGrep.cpp
#include "pch.h"

#include <memory>

#include <boost/dll/alias.hpp>
#include <boost/make_shared.hpp>
#include <boost/range/algorithm.hpp>

#include "LightGrep.h"

#include "program.h"

LightGrep::LightGrep()
	: _fsm			{ lg_create_fsm(0), lg_destroy_fsm }
	, _pattern_map	{ lg_create_pattern_map(0), lg_destroy_pattern_map }
{ }

bool LightGrep::setup(PatternDefRange const& patterns, LG_ProgramOptions* prog_opts) {
	boost::for_each(patterns, [](PatternDef const& pd) {
		//		PatternHandle	pattern_handle{};

		//		_program.reset(ProgramHandle(lg_create_program(_fsm.get(), prog_opts)), lg_destroy_program);
		}
	);
}

char const * LightGrep::name() const {
	return "LightGrep";
}

LightGrepPtr LightGrep::create() {
	return boost::make_shared<LightGrep>();
}

BOOST_DLL_ALIAS(LightGrep::create, create_instance)
