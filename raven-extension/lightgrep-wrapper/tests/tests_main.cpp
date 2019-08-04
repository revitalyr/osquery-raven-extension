// tests_main.cpp
#include "tests_pch.h"

#include <iostream>
#include <sstream>

#include <boost/core/noncopyable.hpp>
#include <osquery/sdk.h>

#include <gtest/gtest.h>

#include "ShadowLoggerPlugin.h"

enum class ExitCode {
	Ok,
	Failure,
	Exception,
	UnknownException,
	Unexpected
};

using namespace osquery;
REGISTER_EXTERNAL(ShadowLoggerPlugin, "logger", "shadow-logger");

int main(int argc, char* argv[]) {
	ExitCode	result{ ExitCode::Unexpected };

	try {
		//osquery::Initializer runner(argc, argv, ToolType::EXTENSION);

		//auto status = startExtension("shadow-logger", "1.0");
		//if (!status.ok()) {
		//	LOG(ERROR) << status.getMessage();
		//	runner.requestShutdown(status.getCode());
		//}

		::testing::GTEST_FLAG(catch_exceptions) = 0;
		::testing::InitGoogleTest(&argc, argv);
		result = static_cast<ExitCode>(RUN_ALL_TESTS());

		//runner.requestShutdown();
	}
	catch (std::exception const& ex) {
		result = ExitCode::Exception;
		std::cerr << typeid(ex).name() << ": " << ex.what() << std::endl;
	}
	catch(...) {
		result = ExitCode::UnknownException;
		std::cerr << "Unknown exception"<< std::endl;
	}

	return static_cast<int>(result);
}

