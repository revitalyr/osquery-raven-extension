//ShadowLoggerPlugin.cpp
#include "tests_pch.h"

#include <osquery/system.h>

#include "ShadowLoggerPlugin.h"

using osquery_ext::ShadowLoggerPlugin;

REGISTER_EXTERNAL(ShadowLoggerPlugin, "logger", "shadow_logger");

namespace {
	char const*	argv_[]{ "--socket", "//./pipe/shell.em" };
	char	 **	argv{ const_cast<char**>(argv_) };
	int			argc{ 2 };

	static struct init {
		init() {
			osquery::RegistryFactory::get().allowDuplicates();
		}
	} _;
}

namespace osquery_ext {

	ShadowLoggerPlugin::ShadowLoggerPlugin() 
		: _runner(argc, argv, ToolType::EXTENSION)
	{
		auto status = startExtension("lightgrep_mem_extension", "1.0");
		if (!status.ok())
			throw std::runtime_error(status.getMessage());
	}

	ShadowLoggerPlugin::~ShadowLoggerPlugin() {
		_runner.requestShutdown();
	}

	Status ShadowLoggerPlugin::logString(const std::string& message) {
		LOG(INFO) << message; return Status(0, "OK");
	}

	void ShadowLoggerPlugin::init(const std::string& binary_name, const std::vector<StatusLogLine>& log) {
		LOG(INFO) << binary_name;
	}
} //namespace osquery_ext
