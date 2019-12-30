#pragma once

#include <osquery/sdk.h>
#include "LightGrep.h"

class LightgrepHost : public osquery::TablePlugin {
public:
	osquery::TableColumns	columns() const override;
	osquery::QueryData		generate(osquery::QueryContext& request) override;

	osquery::Status			setUp() override;
};
