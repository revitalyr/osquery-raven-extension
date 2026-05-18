#pragma once

#include <osquery/sdk/sdk.h>
#include <osquery/filesystem/filesystem.h>

#include "LightGrep.h"
#include "fields_names.h"

class LightgrepVirtualMem : public osquery::TablePlugin {
	FilePath				_path;

	osquery::TableColumns	columns() const override;
	osquery::Status			call(const osquery::PluginRequest& request, osquery::PluginResponse& response) override;
	osquery::Status			setUp() override;
	void					tearDown() override;

public:
	enum Error {
		temp_directory_path = 1,
		exception,
		no_action,
		bad_action,
		create_instance,
		no_constraints,
		many_constraints,
		no_patterns,
		setup_failed,
		lightgrep_callback,
		dump_memory
	};
};
