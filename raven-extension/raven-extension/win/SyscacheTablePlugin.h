//SyscacheTablePlugin.h

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif // !WIN32_LEAN_AND_MEAN

#include <string>
#include <vector>
#include <osquery/tables.h>

#include "base_types.h"

namespace osquery::tables {
    class SyscacheTablePlugin 
        : public osquery::TablePlugin
    {
    private:
        AnsiString              _hive;
    protected:
        osquery::TableColumns   columns() const override;
    public:
                                SyscacheTablePlugin();
                                SyscacheTablePlugin(AnsiString const& table_name, AnsiString const& hive);
        osquery::TableRows      generate(osquery::QueryContext& request) override;

        static constexpr int    kStatusException    { 1234 };
        static char const     * NAME;
    };
}

