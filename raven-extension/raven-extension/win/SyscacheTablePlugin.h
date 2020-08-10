//SyscacheTablePlugin.h

#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif // !WIN32_LEAN_AND_MEAN

#include <string>
#include <vector>
#include <osquery/tables.h>

#include "ORegKey.h"
#include "TempFiles.h"

namespace osquery::tables {
    class SyscacheTablePlugin 
        : public osquery::TablePlugin
    {
    private:
        struct ORegTable {
            using               Ptr = std::shared_ptr<ORegTable>;

            ORegKey::Ptr        _root;
            ORegKey             _orkey;

                                ORegTable(AnsiString const& tbl_name, ORegKey::Ptr root);
            Row               & get_row(size_t row_no, Row& row);
            size_t              row_count() const;
        };

    private:
        TempDir::Ptr            _temp_dir;
        TempFile::Ptr           _syscache_temp;
        ORegTable::Ptr          _or_table;
        AnsiString              _drive;
        AnsiString              _path;
        AnsiString              _row_count;
    protected:
        void                    prepare(QueryContext& context);

        void                    generator(RowYield& yield, QueryContext& context) override;
        bool                    usesGenerator() const override;

    public:
                                SyscacheTablePlugin();

        osquery::TableColumns   columns() const override;
        osquery::TableRows      generate(osquery::QueryContext& context) override;

        static FilePath         make_syscache_temp(FilePath const& syscache_path, FilePath const& target);
        static constexpr int    kStatusException    { 1235 };
        static char const     * NAME;
    };
}

