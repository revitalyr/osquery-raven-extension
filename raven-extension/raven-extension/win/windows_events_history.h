#pragma once

#include <osquery/sdk/sdk.h>

class WindowsEventsHistory : public osquery::TablePlugin {
public:
	osquery::TableColumns	columns() const override;
	osquery::Status			call(const osquery::PluginRequest& request, osquery::PluginResponse& response) override;

	enum Error {
		exception = 1,
		no_action,
		bad_action,
		create_instance,
		no_constraints,
		many_patterns,
		no_patterns,
		setup_failed
	};
};
