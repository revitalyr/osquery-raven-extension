//AmcacheTablePlugin.h

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif // !WIN32_LEAN_AND_MEAN

#include "WinReg.hpp"

#include <string>
#include <vector>
#include <osquery/tables.h>

#include "base_types.h"

namespace osquery::tables {
    class AmcacheTablePlugin 
        : public osquery::TablePlugin
    {
    private:
        winreg::RegKey          _reg_key;
        osquery::TableColumns   _columns;
        WideString              _table_name;
    protected:
        virtual AnsiStringArray columns_names() = 0;
        osquery::Status         fill_columns();
        osquery::TableColumns   columns() const override;
        osquery::TableRows      generate(osquery::QueryContext& request) override;
    public:
                                AmcacheTablePlugin(AnsiString const & table_name);
    };
}

