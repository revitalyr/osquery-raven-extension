//LightGrep.cpp
#include "pch.h"

#include <boost/dll/alias.hpp>
#include <boost/make_shared.hpp>

#include "LightGrep.h"


LightGrep::LightGrep() 
	: _fsm{ lg_create_fsm(0), lg_destroy_fsm }
{ }

char const * LightGrep::name() const {
	return "LightGrep";
}

LightGrepPtr LightGrep::create() {
	return boost::make_shared<LightGrep>();
}

BOOST_DLL_ALIAS(LightGrep::create, create_instance)
