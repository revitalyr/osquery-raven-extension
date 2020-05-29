//AmcacheTablePlugin.h

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif // !WIN32_LEAN_AND_MEAN

#include "WinReg.hpp"

#include <osquery/sdk/sdk.h>

class AmcacheTablePlugin :
    public osquery::TablePlugin
{
private:
    winreg::RegKey          _reg_key;
    osquery::TableColumns   _columns;
protected:
    virtual osquery::Status fill_columns() = 0;
    osquery::TableColumns   columns() const override;
    osquery::TableRows      generate(osquery::QueryContext& request) override;
public:
    osquery::Status         setUp() override;
};

