#include "stdafx.h"

#include <boost/thread.hpp>
//#include <thrift/TOutput.h>

#include <osquery/sql/sqlite_util.h>

#include "memlightgrep.h"
#include "quick_hash.h"

using namespace osquery;

REGISTER_EXTERNAL(LightgrepMem, "table", "lightgrep_mem");
REGISTER_EXTERNAL(QuickHash, "table", "quick_hash");

int main(int argc, char* argv[]) {
	osquery::Initializer runner(argc, argv, ToolType::EXTENSION);

#ifdef _DEBUG
	if (FLAGS_logtostderr) {
		FLAGS_logtostderr = false;
		LOG(WARNING) << "'--logtostderr=true' prevents logging to file";
	}
#endif // _DEBUG

	auto status = startExtension("lightgrep_mem_extension", "1.0");
	if (!status.ok()) {
		LOG(ERROR) << status.getMessage();
		return -1;
	}

	// Finally wait for a signal / interrupt to shutdown.
	runner.waitForShutdown();

	return 0;
}
