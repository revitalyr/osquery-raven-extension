#include "stdafx.h"

#include <boost/thread.hpp>
#include <unicode/udata.h>
#include <assert.h>

#include "memlightgrep.h"
#include "bin_obj.h"

using namespace osquery;

REGISTER_EXTERNAL(RavenMemLightgrep, "table", "raven_memlightgrep");

int main(int argc, char* argv[]) {

	// init icu data
	static boost::once_flag once = BOOST_ONCE_INIT;
	boost::call_once(once, [&]() {
		return res_to_file("icudata", [](void* buf, size_t size) -> bool {
			UErrorCode  status = U_ZERO_ERROR;
			udata_setCommonData(buf, &status);
			assert(status == U_ZERO_ERROR);
			return true;
		});
	});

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
