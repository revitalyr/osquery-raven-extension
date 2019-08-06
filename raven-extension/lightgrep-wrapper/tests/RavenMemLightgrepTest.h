//RavenMemLightgrepTest.h
#pragma once

#include <boost/process.hpp>

#include "gtest/gtest.h"

#include "base_types.h"

namespace	bp = boost::process;

struct RavenMemLightgrepTest 
	: public ::testing::Test 
{
	bp::child	_osqueryi;
	//bp::child	_raven_extension;

	void		SetUp()	override;
	void		TearDown() override;
};

