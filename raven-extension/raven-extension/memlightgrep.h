#pragma once

#include <boost/dll.hpp>

#include <osquery/sdk.h>
#include <osquery/system.h>

#include "LightGrep.h"

constexpr char const	FLD_OFFSET[]	{ "offset" };
constexpr char const	FLD_KEYWORD[]	{ "keyword" };
constexpr char const	FLD_REGEXP[]	{ "regexp" };
constexpr char const	FLD_CONTEXT[]	{ "context" };
constexpr char const	FLD_INPUT_FILE[]{ "input_file" };
constexpr char const	FLD_ENCODINGS[]	{ "encodings" };
constexpr char const	FLD_ERRORS[]	{ "errors" };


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
