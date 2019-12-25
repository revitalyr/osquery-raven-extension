//TestEnv.h
#pragma once

#include <memory>

#include <boost/interprocess/shared_memory_object.hpp>
#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/sync/named_mutex.hpp>
#include <boost/interprocess/sync/named_condition.hpp>
#include <boost/interprocess/sync/scoped_lock.hpp>

#include <gtest/gtest.h>

#include "Notifier.h"
#include "message_queue.h"

namespace	ipc = boost::interprocess;

struct TestEnv
	: ::testing::Environment
{
	using			NotifierPtr	= std::unique_ptr<raven_ipc_ns::Notifier>;
	using			ReportPipe	= raven_ipc_ns::message_queue<AnsiString>;
	using			SharedMem	= ipc::shared_memory_object;
	using			SharedRange = ipc::mapped_region;
	using			EventPtr	= std::unique_ptr<ipc::named_condition>;

	NotifierPtr		_listener;
	ReportPipe		_report_pipe;
	SharedMem		_shared_mem;
	SharedRange		_shared_range;
	AnsiString		_shared_name;
	EventPtr		_done_event;

					TestEnv();
	void			SetUp() override;
	void			TearDown() override;
	char const	  *	shared_name() const;
	AnsiString		event_name() const;

	static TestEnv*	instance;
};
