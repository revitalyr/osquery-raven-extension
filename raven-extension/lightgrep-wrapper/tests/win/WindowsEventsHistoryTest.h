//RavenMemLightgrepTest.h
#pragma once

#include <thread>
#include <boost/process.hpp>
#include <osquery/extensions/interface.h>

#include "RavenMemLightgrepTest.h"
#include "base_types.h"
#include "TempFiles.h"

namespace bp = boost::process;

struct WindowsEventsHistoryTest 
	: public RavenMemLightgrepTest
{
	using			ClientOSQPtr= std::unique_ptr<osquery::ExtensionManagerClient>;
	using			CmdStream = bp::opstream;

	WindowsEventsHistoryTest();

	void			SetUp()	override;
	void			TearDown() override;

	TempFile::Ptr	generate_evtx(std::string const& resname);

	TempDir::Ptr	_temp_dir;
};
