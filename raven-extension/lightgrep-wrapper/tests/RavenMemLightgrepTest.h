//RavenMemLightgrepTest.h
#pragma once

#include <future>
#include <fstream>

#include <boost/process.hpp>

#include "gtest/gtest.h"

#include "base_types.h"

namespace	bp = boost::process;

struct RavenMemLightgrepTest 
	: public ::testing::Test 
{
	using			ExtLogLine	= std::promise<AnsiString>;
	using			CmdStream	= bp::opstream;
	using			CatchStream	= bp::ipstream;

	bp::child		_osqueryi;
	CmdStream		_osq_cmd;
	CatchStream		_osq_log;
	CatchStream		_osq_out;
	std::ifstream	_ext_log;

	void			SetUp()	override;
	void			TearDown() override;

	void			clean();
};

