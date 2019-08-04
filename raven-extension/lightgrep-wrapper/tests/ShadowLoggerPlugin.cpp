//ShadowLoggerPlugin.cpp
#include "tests_pch.h"

#include "ShadowLoggerPlugin.h"
namespace osquery {

	Status ShadowLoggerPlugin::logString(const std::string& message) {
		LOG(INFO) << message; return Status(0, "OK");
	}

	ShadowLoggerPlugin::~ShadowLoggerPlugin() {
	}

	void ShadowLoggerPlugin::init(const std::string& binary_name, const std::vector<StatusLogLine>& log) {
		LOG(INFO) << binary_name;
	}
}
