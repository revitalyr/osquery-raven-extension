#include "stdafx.h"

#include <boost/thread.hpp>
#include <thrift/TOutput.h>

#include <osquery/sql/sqlite_util.h>

#include "memlightgrep.h"
#include "quick_hash.h"
#include "lightgrep_host.h"

using namespace osquery;

REGISTER_EXTERNAL(LightgrepMem, "table", "lightgrep_mem");
REGISTER_EXTERNAL(LightgrepHost, "table", "lightgrep_host");
REGISTER_EXTERNAL(QuickHash, "table", "quick_hash");

int main(int argc, char* argv[]) {

	osquery::Initializer runner(argc, argv, ToolType::EXTENSION);

	auto status = startExtension("lightgrep_mem_extension", "1.0");
	if (!status.ok()) {
		LOG(ERROR) << status.getMessage();
		TRACE(status.getMessage());
		return -1;
	}

	apache::thrift::GlobalOutput.setOutputFunction([](const char*) {});

	TRACE("lightgrep_mem_extension started");

	// Finally wait for a signal / interrupt to shutdown.
	runner.waitForShutdown();

	return 0;
}
