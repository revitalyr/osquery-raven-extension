//SyscacheTablePlugin.h

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif // !WIN32_LEAN_AND_MEAN

#include "ORegKey.h"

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
        ORegKey                 _orkey;
        ORegKey::Info           _info;
        osquery::TableColumns   _columns;
    protected:
        void                    add_column(WideString const& name, DWORD reg_type);
        osquery::TableColumns   columns() const override;
        osquery::TableRows      generate(osquery::QueryContext& request) override;
    public:
                                SyscacheTablePlugin(AnsiString const& table_name, AnsiString const& hive);
        osquery::Status         setUp() override;

        static constexpr int    kStatusException = 1234;
    };
}

