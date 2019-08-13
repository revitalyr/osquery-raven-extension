//RavenMemLightgrepTest.h
#pragma once

#include <boost/process.hpp>

#include "gtest/gtest.h"

#include "base_types.h"

namespace	bp = boost::process;

struct RavenMemLightgrepTest 
	: public ::testing::Test 
{
	using			CmdStream	= bp::opstream;

	bp::child		_osqueryi;
	CmdStream		_osq_cmd;

	void			SetUp()	override;
	void			TearDown() override;

	void			clean();
};

