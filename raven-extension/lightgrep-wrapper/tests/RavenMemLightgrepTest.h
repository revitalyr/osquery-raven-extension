//RavenMemLightgrepTest.h
#pragma once

#include <boost/process.hpp>
#include <boost/asio.hpp>

#include "gtest/gtest.h"

#include "base_types.h"

namespace	bp = boost::process;

struct RavenMemLightgrepTest 
	: public ::testing::Test 
{
	using			IO_Service	= boost::asio::io_service;
	using			CmdStream	= bp::opstream;
	using			CatchStream	= bp::ipstream;

	bp::child		_osqueryi;
	CmdStream		_osq_cmd;
	CatchStream		_osq_log;
	CatchStream		_osq_out;
	//IO_Service		_svc;

	void			SetUp()	override;
	void			TearDown() override;
};

