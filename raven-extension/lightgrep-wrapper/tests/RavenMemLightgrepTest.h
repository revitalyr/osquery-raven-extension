//RavenMemLightgrepTest.h
#pragma once

#include <boost/process.hpp>

#include <osquery/extensions/interface.h>

#include "gtest/gtest.h"

#include "base_types.h"
//#include "ShadowLoggerPlugin.h"

namespace	bp = boost::process;
using		Rows = osquery::QueryData;

struct RavenMemLightgrepTest 
	: public ::testing::Test 
{
	using			CmdStream	= bp::opstream;
	using			OutStream	= bp::ipstream;
	using			ClientOSQPtr= std::unique_ptr<osquery::ExtensionManagerClient>;
	//using			Logger		= osquery_ext::ShadowLoggerPlugin;
	//using			LoggerPtr	= std::unique_ptr<Logger>;

	bp::child		_osqueryi;
	CmdStream		_osq_cmd;
	ClientOSQPtr	_osq_client;
	//LoggerPtr		_logger;
	

	void			SetUp()	override;
	void			TearDown() override;

	void			clean();
	void			query(AnsiStringArray const& patterns, Rows& result);
};

