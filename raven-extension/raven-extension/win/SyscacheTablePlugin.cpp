//SyscacheTablePlugin.cpp
#include "stdafx.h"
#include "SyscacheTablePlugin.h"

#include <boost/locale.hpp>
#include <boost/dll/import.hpp>

#include <osquery/sql/dynamic_table_row.h>
#include <osquery/registry_factory.h>
#include <glog/logging.h>

#include "win_utils.h"

namespace {
    using namespace raven;
    using Name = AnsiString;
    using Value = AnsiString;
    using Row = std::map<Name, Value>;

    Name const  FLD_DRIVE{ "drive" };
    Name const  FLD_PATH{ "path" };
    Name const  FIELDS_EXT[]{ FLD_DRIVE, FLD_PATH };
    Name const  FIELDS_VAL[]{ "_ObjectId_", "_ObjectLru_", "_FileId_", "_Usn_", "_UsnJournalId_", "AeFileID", "AeProgramID" };

    FilePath extract_syscache_path(osquery::QueryContext & request) {
        auto        get_field{ [&request](AnsiString const& field) -> AnsiString {
                                if (request.hasConstraint(field)) {
                                    return *(request.constraints[field].getAll(osquery::ConstraintOperator::EQUALS).begin());
                                }
                                return AnsiString();
                            }};
        AnsiString  path = get_field(FLD_PATH);

        if (path.empty()) {
            path = get_field(FLD_DRIVE);

            if (path.length() > 1)
                path = path.substr(0, 1);
            else
                path = "C";

            path = path + ":\\System Volume Information\\Syscache.hve";
        }

        return path;
    }
}

namespace osquery {
    using namespace raven;

    inline AnsiString to_string(QueryContext const& request) {
        AnsiString      result;

        for (auto const& constraint : request.constraints) {
            result += constraint.first + ": ";
            for (auto const& item : constraint.second.getAll()) {
                result += item.op + " " + item.expr;
            }
            result += "\n";
        }

        return result;
    }

    namespace tables {

        char const  * SyscacheTablePlugin::NAME{ "syscache" };

        //-----------------------------
        SyscacheTablePlugin::ORegTable::ORegTable(AnsiString const& tbl_name, ORegKey::Ptr root)
            : _root{ root }
            , _orkey { {*_root, _root->get_sub_name(0)}, ansi_2_wide(tbl_name) }
        { }

        Row& SyscacheTablePlugin::ORegTable::get_row(size_t row_no, Row& row) {
            ORegKey sub_key{ _orkey, _orkey.get_sub_name(static_cast<DWORD>(row_no)) };
            row.clear();

            for (auto field : FIELDS_VAL) {
                TypedValue  tv{ sub_key.get_value(ansi_2_wide(field)) };
                WideString  value{ tv._type == REG_BINARY ? tv.decode_16LE() : tv.str_value() };

                row[field] = wide_2_ansi(value);
            }

            return row;
        }

        size_t  SyscacheTablePlugin::ORegTable::row_count() const {
            return _orkey._info.n_subkeys;
        }

        //----------------------------------------------
        SyscacheTablePlugin::SyscacheTablePlugin() {
            DLOG(INFO) << "SyscacheTablePlugin()";
        }

        TableColumns SyscacheTablePlugin::columns() const {
            osquery::TableColumns   columns;

            for (auto col_name : FIELDS_VAL) 
                columns.push_back(std::make_tuple(col_name, TEXT_TYPE, ColumnOptions::DEFAULT));
            for (auto col_name : FIELDS_EXT)
                columns.push_back(std::make_tuple(col_name, TEXT_TYPE, ColumnOptions::DEFAULT));

            return columns;
        }

        TableRows SyscacheTablePlugin::generate(QueryContext& context) {
            TableRows       results;

            DLOG(INFO) << "SyscacheTablePlugin::generate: " << to_string(context);

            try {
                prepare(context);

                RowGenerator::pull_type     generator(std::bind(&SyscacheTablePlugin::generator,
                                                      this,
                                                      std::placeholders::_1,
                                                      std::move(context)));
                if (!generator) {
                    return results;
                }

                while (generator) {
                    results.push_back(generator.get());
                    generator();
                }
            }
            catch (std::exception const& ex) {
                AnsiString  msg{ typeid(ex).name() };

                LOG(ERROR) << "SyscacheTablePlugin::generate: " << ((msg += ": ") += ex.what());
            }

            return results;
        }

        void SyscacheTablePlugin::generator(RowYield& yield, QueryContext& context) {
            if (!_or_table)
                prepare(context);

            if (_row_no < _or_table->row_count()) {
                Row         or_row;
                auto        r = make_table_row();

                _or_table->get_row(_row_no++, or_row);

                for (auto nv : or_row) {
                    r[nv.first] = nv.second;
                }

                yield(std::move(r));
            }
        }

        bool SyscacheTablePlugin::usesGenerator() const {
            return true;
        }

        void SyscacheTablePlugin::prepare(QueryContext& context) {
            _temp_dir = TempDir::create("syscache_temp");
            _syscache_temp = _temp_dir->get_file("Syscache", "hve");
#ifdef DEVELOPMENT
            _temp_dir.release();
#endif // !DEVELOPMENT
            FilePath        syscache_path{ extract_syscache_path(context) };
            FilePath        target{ make_syscache_temp(syscache_path, _syscache_temp->path()) };
            auto            copy{ [&syscache_path, &target](AnsiString const& ext) {
                                        FilePath    source{syscache_path.string() + ext};
                                        copy_protected_file(R"(\\?\)" / source, target.string() + ext);
                                    } };
            copy("");
            copy(".LOG1");
            copy(".LOG2");

            _or_table = std::make_shared<ORegTable>("ObjectTable", std::make_shared<ORegKey>(target));
            _row_no = 0;
        }

        FilePath SyscacheTablePlugin::make_syscache_temp(FilePath const& syscache_path, FilePath const& target) {
            auto            copy{ [&syscache_path, &target](AnsiString const& ext) {
                                        FilePath    source{syscache_path.string() + ext};
                                        copy_protected_file(R"(\\?\)" / source, target.string() + ext);
                                    } };
            copy("");
            copy(".LOG1");
            copy(".LOG2");

            return target;
        }
    }
}
