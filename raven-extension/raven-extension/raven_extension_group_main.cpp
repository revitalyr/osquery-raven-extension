#include "stdafx.h"
#include "memlightgrep.h"

using namespace osquery;

REGISTER_EXTERNAL(RavenMemLightgrep, "table", "raven_memlightgrep");

int main(int argc, char* argv[]) {

	osquery::Initializer runner(argc, argv, ToolType::EXTENSION);

	auto status = startExtension("raven-extensions", "1.0");
	if (!status.ok()) {
		LOG(ERROR) << status.getMessage();
		runner.requestShutdown(status.getCode());
	}

	// Finally wait for a signal / interrupt to shutdown.
	runner.waitForShutdown();

	return 0;
}
