#pragma once

#include <osquery/sdk.h>
#include <osquery/system.h>

#ifndef RELEASE
#	include		<fstream>
#	define		TRACE_FILENAME	"LightgrepMem.log"
#	define		TRACE(x)		{ std::ofstream(TRACE_FILENAME, std::ios::out | std::ios::ate | std::ios::app) << x << std::endl; }
#else
#	define		TRACE(x)
#endif // !RELEASE


class LightgrepMem : public osquery::TablePlugin {
private:
	osquery::TableColumns columns() const;
	osquery::QueryData generate(osquery::QueryContext& request);
};
