#pragma once

#include <boost/dll.hpp>

#include <osquery/sdk.h>
#include <osquery/system.h>

#include "LightGrep.h"


#include <sstream>
#include "Pipe_IPC.h"
using namespace raven_ipc_ns;

#define	TRACE_PIPENAME	"LightgrepMem"
#define	PIPESIZE		1024

#ifdef TRACE_TO_PIPE
#	define	TRACE(x)		{std::ostringstream	buf; buf << x << std::endl; Pipe{TRACE_PIPENAME, PIPESIZE, 1, true}.send(buf.str(), Seconds(1)); }
#else
#	define	TRACE(x)
#endif // !RELEASE


class LightgrepMem : public osquery::TablePlugin {
	using 					shared_library = boost::dll::shared_library;
	shared_library			_module;
	FilePath				_path;

	osquery::TableColumns	columns() const override;
	osquery::QueryData		generate(osquery::QueryContext& request) override;
	osquery::Status			setUp() override;
	void					tearDown() override;

public:
	enum Error {
		temp_directory_path = 1,
		extract_from_resource,
		cannot_install_driver,
		cannot_unpack_lightgrep_wrapper,
		cannot_load_lightgrep_wrapper,
		exception
	};
};
