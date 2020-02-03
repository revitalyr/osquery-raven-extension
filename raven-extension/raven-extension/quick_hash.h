#pragma once

#include <osquery/sdk/sdk.h>

#define QH_DATA_LEN 256

class QuickHash : public osquery::TablePlugin {
private:
	osquery::TableColumns columns() const;
	osquery::TableRows generate(osquery::QueryContext& request);
};
