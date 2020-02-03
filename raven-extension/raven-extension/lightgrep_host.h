#pragma once

#include <boost/noncopyable.hpp>

#include <osquery/sdk/sdk.h>
#include "LightGrep.h"
#include "fields_names.h"

class LightgrepHost : public osquery::TablePlugin {
public:
	osquery::TableColumns	columns() const override;
	osquery::TableRows		generate(osquery::QueryContext& request) override;

	osquery::Status			setUp() override;
};
