//ShadowLoggerPlugin.h
#pragma once

#include <osquery/sdk/sdk.h>
#include <osquery/core/plugins/logger.h>

namespace osquery_ext {
	using namespace osquery;

	class ShadowLoggerPlugin
		: public LoggerPlugin
	{
	public:
					ShadowLoggerPlugin();
					~ShadowLoggerPlugin() override;

		Status		logString(const std::string& message) override;
	protected:
		void		init(const std::string& binary_name, const std::vector<StatusLogLine>& log) override;

		Initializer	_runner;
	};
} //namespace osquery_ext 
