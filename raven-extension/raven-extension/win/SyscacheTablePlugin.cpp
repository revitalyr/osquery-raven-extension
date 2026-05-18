//SyscacheTablePlugin.cpp
#include "stdafx.h"
#include "SyscacheTablePlugin.h"

#include <boost/locale.hpp>

#include <osquery/sql/dynamic_table_row.h>
#include <osquery/registry_factory.h>
#include <glog/logging.h>

#define GetMessage(x,y,z,w) 1   //due ATL's RunMessageLoop()
#include "win_utils.h"
#include "res_extract.h"

namespace {
    using namespace osquery;
    using Name = AnsiString;
    using Value = AnsiString;
    using Row = std::map<Name, Value>;

    Name const  FLD_DRIVE{ "drive" };
    Name const  FLD_PATH{ "path" };
    Name const  FLD_ROW_COUNT{ "row_count" };
    Name const  FIELDS_EXT[]{ FLD_DRIVE, FLD_PATH, FLD_ROW_COUNT };
    Name const  FIELDS_VAL[]{ "_ObjectId_", "_ObjectLru_", "_FileId_", "_Usn_", "_UsnJournalId_", "AeFileID", "AeProgramID" };

    AnsiString get_field(QueryContext const& request, AnsiString const& field) {
        if (request.hasConstraint(field)) {
            return *(request.constraints.at(field).getAll(ConstraintOperator::EQUALS).begin());
        }
        return AnsiString();
    }

    AnsiString extract_syscache_path(QueryContext const & request) {
        AnsiString  path = get_field(request, FLD_PATH);

        if (path.empty()) {
            path = get_field(request, FLD_DRIVE);

            if (path.empty())
                path = "C";
            else if (path.length() > 1)
                path = path.substr(0, 1);

            path = path + ":\\System Volume Information\\Syscache.hve";
        }

        return path;
    }

    void load_offreg_dll() {
        AnsiString const mod_name = "offreg.dll";
		AnsiString const res_name = "offreg_dll";

		if (!GetModuleHandleA(mod_name.c_str())) {
            TempDir::Ptr    temp_dir = TempDir::create("", TempDir::Clean::No);
			FilePath        oreg_bin_path = temp_dir->path() / mod_name;

            if (!extract_lib(oreg_bin_path.string(), res_name))
				throw std::runtime_error("cannot extract " + res_name + " from resource (not loaded)");

			if (!LoadLibraryA(oreg_bin_path.string().c_str())) {
				throw std::runtime_error("cannot load " + oreg_bin_path.string());
			}
            // lost handle, later delayimp will use this dll
		}
    }
}

namespace osquery {
    using namespace raven_ns;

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
                columns.push_back(std::make_tuple(col_name, TEXT_TYPE, ColumnOptions::ADDITIONAL | ColumnOptions::HIDDEN));

            return columns;
        }

        TableRows SyscacheTablePlugin::generate(QueryContext& context) {
            TableRows       results;

            DLOG(INFO) << "SyscacheTablePlugin::generate: " << to_string(context);

            try {
				AnsiString              path = extract_syscache_path(context);
                AnsiString              drive(1, path[0]);
				AnsiString              row_count = get_field(context, FLD_ROW_COUNT);

                TempDir::Ptr            temp_dir = TempDir::create("syscache_temp");
				TempFile::Ptr           syscache_temp = temp_dir->get_file("Syscache", "hve");
				ORegTable::Ptr          or_table;

                load_offreg_dll();

				FilePath target = make_syscache_temp(path, syscache_temp->path());
				or_table = std::make_shared<ORegTable>("ObjectTable", std::make_shared<ORegKey>(target));

				size_t      N{ row_count.empty() ? or_table->row_count() : std::atol(row_count.c_str()) };

				for (size_t row_no{ 0 }; row_no < N; ++row_no) {
					Row         or_row;
					auto        r = make_table_row();

					or_table->get_row(row_no, or_row);

					for (auto nv : or_row) {
						r[nv.first] = nv.second;
					}

					r[FLD_DRIVE] = drive;
					r[FLD_PATH] = path;
					r[FLD_ROW_COUNT] = row_count;

					results.push_back(std::move(r));
				}

            }
            catch (std::exception const& ex) {
                AnsiString  msg{ typeid(ex).name() };

                LOG(ERROR) << "SyscacheTablePlugin::generate: " << ((msg += ": ") += ex.what());
            }

            return results;
        }

        FilePath SyscacheTablePlugin::make_syscache_temp(FilePath const& syscache_path, FilePath const& target) {
            return make_hive_temp_copy(syscache_path, target);
        }
    }
}
