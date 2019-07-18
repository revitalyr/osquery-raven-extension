#pragma once

#include <osquery/sdk.h>
#include <osquery/system.h>

class RavenMemLightgrep : public osquery::TablePlugin {
private:
	osquery::TableColumns columns() const;
	osquery::QueryData generate(osquery::QueryContext& request);
};
