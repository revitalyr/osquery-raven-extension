// tests_main.cpp
#include "tests_pch.h"

#include <iostream>
#include <sstream>
#include <string>

#include <boost/core/noncopyable.hpp>

#include <osquery/sdk/sdk.h>
#include <osquery/filesystem/filesystem.h>

#include "TestEnv.h"

namespace osquery {
	void registerForeignTables() {
		// this is a hacky way to avoid including all tables to plugin_sdk library
	}
} // namespace osquery

enum class ExitCode {
	Ok,
	Failure,
	Exception,
	UnknownException,
	Unexpected
};

int main(int argc, char* argv[]) {
	ExitCode	result{ ExitCode::Unexpected };

	try {
#ifdef _WIN32
		_CrtSetDbgFlag(_CRTDBG_CHECK_ALWAYS_DF);
#endif

		::testing::GTEST_FLAG(catch_exceptions) = 0;
		::testing::InitGoogleTest(&argc, argv);

		bool	remove_flags = true;
		GFLAGS_NAMESPACE::ParseCommandLineFlags(&argc, &argv, remove_flags);

		if (FLAGS_logtostderr) {
			FLAGS_logtostderr = false;
			LOG(WARNING) << "'--logtostderr=true' prevents logging to file";
		}
		google::InitGoogleLogging(argv[0]);
		TestEnv::instance = new TestEnv();
		::testing::AddGlobalTestEnvironment(TestEnv::instance);
		result = static_cast<ExitCode>(RUN_ALL_TESTS());
	}
	catch (std::exception const& ex) {
		result = ExitCode::Exception;
		std::cerr << argv[0] << " main() caught: " << typeid(ex).name() << ": " << ex.what() << std::endl;
	}
	catch(...) {
		result = ExitCode::UnknownException;
		std::cerr << argv[0] << " main() caught: Unknown exception"<< std::endl;
	}

	return static_cast<int>(result);
}

