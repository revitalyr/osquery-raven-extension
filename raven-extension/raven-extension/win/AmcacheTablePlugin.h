//AmcacheTablePlugin.h

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif // !WIN32_LEAN_AND_MEAN

#include <string>
#include <vector>
#include <atlbase.h>
#include <osquery/tables.h>

#include "base_types.h"
#include "TempFiles.h"

namespace osquery::tables {
    class AmcacheTablePlugin 
        : public osquery::TablePlugin
    {
    private:
        AnsiString              _hive;
        CRegKey                 _reg_key;
        osquery::TableColumns   _columns;
        TempDir::Ptr            _temp_dir;
    protected:
        void                    add_column(WideString const& name, DWORD reg_type);
        osquery::TableColumns   columns() const override;
        osquery::TableRows      generate(osquery::QueryContext& request) override;
    public:
                                AmcacheTablePlugin(AnsiString const& table_name, AnsiString const& hive);
        osquery::Status         setUp() override;

        static constexpr int    kStatusException = 1234;
    };
}

