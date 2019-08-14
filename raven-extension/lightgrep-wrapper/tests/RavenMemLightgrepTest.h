//RavenMemLightgrepTest.h
#pragma once

#include <boost/process.hpp>

#include "gtest/gtest.h"

#include "base_types.h"
#include "ShadowLoggerPlugin.h"

namespace	bp = boost::process;

struct RavenMemLightgrepTest 
	: public ::testing::Test 
{
	using			CmdStream	= bp::opstream;
	using			LoggerPlugin= osquery_ext::ShadowLoggerPlugin;

	bp::child		_osqueryi;
	CmdStream		_osq_cmd;
	LoggerPlugin	_logger;
	

	void			SetUp()	override;
	void			TearDown() override;

	void			clean();
};

