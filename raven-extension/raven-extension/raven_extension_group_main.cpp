#include "stdafx.h"

#include <boost/thread.hpp>
#include <assert.h>

#include "memlightgrep.h"
#include "bin_obj.h"

using namespace osquery;

REGISTER_EXTERNAL(LightgrepMem, "table", "lightgrep_mem");

int main(int argc, char* argv[]) {

	osquery::Initializer runner(argc, argv, ToolType::EXTENSION);

	auto status = startExtension("lightgrep_mem_extension", "1.0");
	if (!status.ok()) {
		LOG(ERROR) << status.getMessage();
		return -1;
	}

	TRACE("lightgrep_mem_extension started");

	// Finally wait for a signal / interrupt to shutdown.
	runner.waitForShutdown();

	return 0;
}
