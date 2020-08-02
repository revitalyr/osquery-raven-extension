//SyscacheTablePlugin.cpp
#include "stdafx.h"
#include "SyscacheTablePlugin.h"

#include <boost/locale.hpp>
#include <boost/dll/import.hpp>

#include <osquery/sql/dynamic_table_row.h>
#include <osquery/registry_factory.h>
#include <glog/logging.h>

#include "ORegKey.h"
#include "TempFiles.h"
#include "win_utils.h"

namespace {
    using namespace raven;
    using Name = AnsiString;
    using Value = AnsiString;
    using Row = std::map<Name, Value>;

    Name const  FLD_DRIVE{ "drive" };
    Name const  FLD_PATH{ "path" };
    Name const  FLD_SUBKEY{ "subkey" };
    Name const  FIELDS[]{ FLD_DRIVE, FLD_PATH, FLD_SUBKEY, 
                          "_ObjectId_", "_ObjectLru_", "_FileId_", "_Usn_", "_UsnJournalId_", "AeFileID", "AeProgramID" 
                        };

    struct ORegTable 
    {
        ORegKey         _orkey;
        ORegKey::Info   _info;

        ORegTable(AnsiString const& tbl_name, ORegKey obj_store) 
            : _orkey { obj_store, ansi_2_wide(tbl_name) }
            , _info{ _orkey.query_info() }
        { }

        Row& get_row(size_t row_no, Row& row) {
            ORegKey sub_key{ _orkey, _orkey.get_sub_name(static_cast<DWORD>(row_no)) };
            row.clear();

            for (DWORD i{ 0 }, N{ sub_key.query_info().n_values }; i < N; ++i) {
                NamedValue  nv{ sub_key.get_value(i) };
                WideString  value{ nv._type == REG_BINARY ? nv.decode_16LE() : nv.str_value() };

                row[nv._name.empty() ? FLD_SUBKEY : wide_2_ansi(nv._name)] = wide_2_ansi(value);
            }

            return row;
        }

        size_t  row_count() const {
            return _info.n_subkeys;
        }
    };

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

        SyscacheTablePlugin::SyscacheTablePlugin() {
            DLOG(INFO) << "SyscacheTablePlugin()";
        }

        SyscacheTablePlugin::SyscacheTablePlugin(AnsiString const& table_name, AnsiString const& hive)
            : _hive{ hive }
        {
            DLOG(INFO) << "SyscacheTablePlugin(" << table_name << ", " << hive << ")";
            setName(table_name);
        }

        TableColumns SyscacheTablePlugin::columns() const {
            osquery::TableColumns   columns;

            for (auto col_name : FIELDS) {
                columns.push_back(std::make_tuple(col_name, TEXT_TYPE, ColumnOptions::DEFAULT));
            }

            return columns;
        }

        TableRows SyscacheTablePlugin::generate(QueryContext& request) {
            TableRows       results;

            DLOG(INFO) << "SyscacheTablePlugin::generate: " << to_string(request);

            try {
                FilePath        syscache_path{ extract_syscache_path(request) };
                TempDir::Ptr    temp_dir{ TempDir::create("syscache_temp") };
                TempFile::Ptr   syscache_temp{ temp_dir->get_file("Syscache", "hve") };
                FilePath        target_dir{syscache_temp->path()};
                FilePath        target{ syscache_temp->path() };
                auto            copy{[ &syscache_path, &target](AnsiString const &ext) { 
                                            FilePath    source{syscache_path.string() + ext};
                                            copy_protected_file(R"(\\?\)" / source, target.string() + ext);
                                        }};
                copy("");
                copy(".LOG1");
                copy(".LOG2");

                ORegKey         orkey(target);
                ORegTable       or_table{ "ObjectTable", {orkey, orkey.get_sub_name(0)} };
                Row             or_row;

                for (auto row_no{ 0 }; row_no < or_table.row_count(); row_no++) {
                    auto        r = make_table_row();

                    or_table.get_row(row_no, or_row);
                    
                    for (auto nv : or_row) {
                        r[nv.first] = nv.second;
                    }

                    results.push_back(std::move(r));
                }
            }
            catch (std::exception const& ex) {
                AnsiString  msg{ typeid(ex).name() };

                LOG(ERROR) << "SyscacheTablePlugin::generate: " << ((msg += ": ") += ex.what());
            }

            return results;
        }
    }
}
