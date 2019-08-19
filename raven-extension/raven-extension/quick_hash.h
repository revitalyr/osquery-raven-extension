#pragma once

#include <osquery/sdk.h>
#include <osquery/system.h>

#define QH_DATA_LEN 256

class QuickHash : public osquery::TablePlugin {
private:
	osquery::TableColumns columns() const;
	osquery::QueryData generate(osquery::QueryContext& request);
};
