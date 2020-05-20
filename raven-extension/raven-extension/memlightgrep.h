#pragma once

#include <osquery/sdk/sdk.h>
#include <osquery/filesystem/filesystem.h>

#include "LightGrep.h"
#include "fields_names.h"

class LightgrepMem : public osquery::TablePlugin {
	FilePath				_path;

	osquery::TableColumns	columns() const override;
	osquery::Status			call(const osquery::PluginRequest& request, osquery::PluginResponse& response) override;
	osquery::Status			setUp() override;
	void					tearDown() override;

public:
	enum Error {
		temp_directory_path = 1,
		extract_from_resource,
		cannot_install_driver,
		exception,
		no_action,
		bad_action,
		create_instance,
		no_constraints,
		many_constraints,
		no_patterns,
		setup_failed,
		avml,
		lightgrep_callback,
		dump_memory
	};
};

class LightgrepKeywordsFile : public osquery::TablePlugin {
	osquery::TableColumns	columns() const override;
	osquery::QueryData		insert(osquery::QueryContext& context, const osquery::PluginRequest& request) override;
	osquery::TableRows		generate(osquery::QueryContext& request) override;

	osquery::Status getRowData(osquery::Row& row, const std::string& json_value_array) const;
	bool generateRowId(const osquery::PluginRequest& request, size_t& rowid) const;
	std::string keywords_file;
};
