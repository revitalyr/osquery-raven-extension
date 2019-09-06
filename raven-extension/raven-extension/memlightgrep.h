#pragma once

#include <boost/dll.hpp>

#include <osquery/sdk.h>
#include <osquery/system.h>

#include "LightGrep.h"


#ifndef RELEASE
#	include		<fstream>
#	define		TRACE_FILENAME	"LightgrepMem.log"
#	define		TRACE(x)		{ std::ofstream(TRACE_FILENAME, std::ios::out | std::ios::ate | std::ios::app) << x << std::endl; }
#else
#	define		TRACE(x)
#endif // !RELEASE


class LightgrepMem : public osquery::TablePlugin {
	using 					shared_library = boost::dll::shared_library;
	shared_library			_module;
	finder::LightGrepPtr	_lightgrep;
	FilePath				_pmem_path;

	osquery::TableColumns	columns() const override;
	osquery::QueryData		generate(osquery::QueryContext& request) override;
	osquery::Status			setUp() override;
	void					tearDown() override;

public:
	enum Error {
		temp_directory_path = 1,
		extract_from_resource,
		cannot_install_driver,
		cannot_unpack_lightgrep_wrapper,
		cannot_load_lightgrep_wrapper,
		exception
	};
};
