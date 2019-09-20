//RavenMemLightgrepTest.h
#pragma once

#include <boost/process.hpp>

#include <osquery/extensions/interface.h>

#include "gtest/gtest.h"

#include "base_types.h"
#include "TempFiles.h"
//#include "ShadowLoggerPlugin.h"

namespace	bp = boost::process;
using		Rows = osquery::QueryData;

#undef IN
enum class Where {
	EQ, IN, LIKE, REGEXP
};

struct RavenMemLightgrepTest 
	: public ::testing::Test 
{
	using           Pointers = std::set<void const*>;
	using			CmdStream	= bp::opstream;
	using			OutStream	= bp::ipstream;
	using			ClientOSQPtr= std::unique_ptr<osquery::ExtensionManagerClient>;
	//using			Logger		= osquery_ext::ShadowLoggerPlugin;
	//using			LoggerPtr	= std::unique_ptr<Logger>;

	bp::child		_osqueryi;
	bp::child		_memkeeper;
	CmdStream		_osq_cmd;
	ClientOSQPtr	_osq_client;
	//LoggerPtr		_logger;

	TempDir::Ptr	_memkeeper_dir;
	

	void			SetUp()	override;
	void			TearDown() override;

	void			start_memkeeper(AnsiStringArray const& args, Pointers& pointers);

	void			clean();
	void			query(AnsiStringArray const&patterns, 
						  Where					expr, 
						  Pointers const&		known,
						  Rows				   &result);
	static
		AnsiString	make_sql(AnsiStringArray const& patterns, Where expr);
};

