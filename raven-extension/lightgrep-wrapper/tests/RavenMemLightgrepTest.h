//RavenMemLightgrepTest.h
#pragma once

#include <thread>

#include <boost/process.hpp>

#include <osquery/extensions/interface.h>

#include "gtest/gtest.h"

#include "base_types.h"
#include "TempFiles.h"
#include "Notifier.h"
#include "message_queue.h"

namespace	bp = boost::process;
using		Rows = osquery::QueryData;

#undef IN
enum class Where {
	EQ, IN, REGEXP
};

struct RavenMemLightgrepTest 
	: public ::testing::Test 
{
	using           Pointers	= std::set<void const*>;
	using			CmdStream	= bp::opstream;
	using			OutStream	= bp::ipstream;
	using			ClientOSQPtr= std::unique_ptr<osquery::ExtensionManagerClient>;
	using			Notifier	= raven_ipc_ns::Notifier;
	using			ReportPipe	= raven_ipc_ns::message_queue<AnsiString>;

	bp::child		_osqueryi;
	bp::child		_memkeeper;
	CmdStream		_osq_cmd;
	ClientOSQPtr	_osq_client;
	FilePath		_memkeeper_path;
	Notifier		_listener;
	ReportPipe		_report_pipe;
	

					RavenMemLightgrepTest();
					~RavenMemLightgrepTest();
	void			SetUp()	override;
	void			TearDown() override;

	void			start_memkeeper(AnsiStringArray const& args, Pointers& pointers);

	void			query(AnsiStringArray const&patterns, 
						  AnsiStringArray const&encodings, 
						  Where					expr, 
						  Pointers const	   &known,
						  Rows				   &result);

	static void		clean();
	static
		AnsiString	make_sql(AnsiStringArray const& patterns, AnsiStringArray const& encodings, Where expr);

	void			compare_qh(FilePath const& f, std::string qh);
};
