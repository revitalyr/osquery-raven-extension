#include "stdafx.h"

#include <boost/thread.hpp>
#include <thrift/TOutput.h>

#include <osquery/sql/sqlite_util.h>

#include "memlightgrep.h"
#include "quick_hash.h"

using namespace osquery;

REGISTER_EXTERNAL(LightgrepMem, "table", "lightgrep_mem");
REGISTER_EXTERNAL(QuickHash, "table", "quick_hash");

extern "C" {
	void sqlite_regexp(sqlite3_context* context, int argc, sqlite3_value** values) {
		TRACE("sqlite_regexp is called");
	}
}


int main(int argc, char* argv[]) {

	osquery::Initializer runner(argc, argv, ToolType::EXTENSION);

	auto status = startExtension("lightgrep_mem_extension", "1.0");
	if (!status.ok()) {
		LOG(ERROR) << status.getMessage();
		TRACE(status.getMessage());
		return -1;
	}

	sqlite3_create_function(osquery::SQLiteDBManager::instance().get()->db(), "regexp", 2, SQLITE_ANY, 0, &sqlite_regexp, 0, 0);
	apache::thrift::GlobalOutput.setOutputFunction([](const char*) {});

	TRACE("lightgrep_mem_extension started");

	// Finally wait for a signal / interrupt to shutdown.
	runner.waitForShutdown();

	return 0;
}
