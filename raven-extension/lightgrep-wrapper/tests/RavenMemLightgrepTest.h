//RavenMemLightgrepTest.h
#pragma once

#include <thread>

#include <boost/process.hpp>
#include <boost/interprocess/shared_memory_object.hpp>
#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/sync/named_mutex.hpp>
#include <boost/interprocess/sync/named_condition.hpp>
#include <boost/interprocess/sync/scoped_lock.hpp>

#include <osquery/extensions/interface.h>

#include "gtest/gtest.h"

#include "base_types.h"
#include "TempFiles.h"
#include "Notifier.h"
#include "message_queue.h"

namespace	ipc = boost::interprocess;
namespace	bp = boost::process;
using		Rows = osquery::QueryData;

struct TestEnv
	: ::testing::Environment
{
	using			NotifierPtr	= std::unique_ptr<raven_ipc_ns::Notifier>;
	using			ReportPipe	= raven_ipc_ns::message_queue<AnsiString>;
	using			SharedMem	= ipc::shared_memory_object;
	using			SharedRange = ipc::mapped_region;
	using			SharedEvent	= ipc::named_condition;

	NotifierPtr		_listener;
	ReportPipe		_report_pipe;
	SharedMem		_shared_mem;
	SharedRange		_shared_range;
	SharedEvent		_done_event;

					TestEnv();
	void			SetUp() override;
	void			TearDown() override;
	char const	  *	shared_name() const;

	static TestEnv*	instance;
};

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

	bp::child		_osqueryi;
	bp::child		_memkeeper;
	CmdStream		_osq_cmd;
	ClientOSQPtr	_osq_client;
	FilePath		_memkeeper_path;
	
					RavenMemLightgrepTest();
					~RavenMemLightgrepTest();
	void			SetUp()	override;
	void			TearDown() override;

	void			start_memkeeper(AnsiStringArray const& args, AnsiStringArray const& encodings, Pointers * pointers);

	void			query(AnsiStringArray const&patterns, 
						  AnsiStringArray const&encodings, 
						  Where					expr, 
						  Pointers const	   &known,
						  Rows				   &result);

	static
		AnsiString	make_sql(AnsiStringArray const& patterns, AnsiStringArray const& encodings, Where expr);

	void			compare_qh(FilePath const& f, std::string qh);
};
