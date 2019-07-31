//ShadowLoggerPlugin.h
#pragma once
#include "osquery/logger.h"

namespace osquery {
	class ShadowLoggerPlugin
		: public LoggerPlugin
	{
	public:
				~ShadowLoggerPlugin() override;
		Status	logString(const std::string& message) override;
	protected:
		void	init(const std::string& binary_name, const std::vector<StatusLogLine>& log) override;
	};
} //namespace osquery 
