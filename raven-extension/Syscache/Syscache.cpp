// Syscache.cpp 
//

#include "stdafx.h"

#include <boost/process.hpp>

#include <atlbase.h>

#include "BranchToJSON.h"
#include "win_utils.h"
#include "TempFiles.h"
#include "ORegKey.h"

using namespace std;
using namespace raven;
namespace bp = boost::process; 

using Name = AnsiString;
using Value = AnsiString;
using Row = std::map<Name, Value>;
using Rows = std::vector<Row>;

#define LIMIT_VALUES_CNT    DWORD(0)
#define LIMIT_SUBKEYS_CNT   DWORD(1000000)

namespace {
    struct DefTable {
        AnsiString      _tbl_name;
        AnsiStringArray _fields; 
    };
    DefTable const TABLES[]{ /**/
        { "ObjectTable",  
          { "_ObjectId_", "_ObjectLru_", "_FileId_", "_Usn_", "_UsnJournalId_", "AeFileID", "AeProgramID" }
        },
        /*
        {
          "IndexTable", 
          { "_IndexName_" }
        },
        {
          "LruList", 
          { "CurrentLru" }
        }
        */
    };
//---------------------------------------------------
    struct Table 
        : public DefTable
    {
        ORegKey         _orkey;
        ORegKey::Info   _info;

        Table(AnsiString const& tbl_name, AnsiStringArray const& fields, ORegKey obj_store) 
            : _orkey { obj_store, ansi_2_wide(tbl_name) }
            , _info{ _orkey.query_info() }
        {
            _tbl_name = tbl_name;
            _fields = fields;
        }

        Row& get_row(size_t row_no, Row& row) {
            ORegKey sub_key{ _orkey, _orkey.get_sub_name(static_cast<DWORD>(row_no)) };
            row.clear();

            for (DWORD i{ 0 }, N{ sub_key.query_info().n_values }; i < N; ++i) {
                NamedValue  nv{ sub_key.get_value(i) };
                WideString  value{ nv._type == REG_BINARY ? nv.decode_16LE() : nv.str_value() };
                row[wide_2_ansi(nv._name)] = wide_2_ansi(value);
            }

            return row;
        }

        size_t  row_count() const {
            return _info.n_subkeys;
        }
    };
}

DWORD       g_subkeys_cnt{ 0 };
DWORD	    g_values_cnt{ 0 };

void EnumTree(ORegKey const & orkey, size_t level) {
    WideString      offset(level * 2, ' ');
    ORegKey::Info   info = orkey.query_info();
    
    g_subkeys_cnt += info.n_subkeys;
    g_values_cnt += info.n_values;

    if (info.n_values) {
        //wcout << offset << L"values: " << values_cnt << L"\n";
        //for (DWORD i{ 0 }; i < min(info.n_values, LIMIT_VALUES_CNT); ++i) {
        //    auto const  nv = orkey.get_value(i);
        //    wcout << offset << nv._name << "=" << nv._value << L"\n";
        //}
    }

    if (info.n_subkeys) {
        //wcout << offset << L"subkeys: " << subkeys_cnt << L"\n";
        for (DWORD i{ 0 }; i < min(info.n_subkeys, LIMIT_SUBKEYS_CNT); ++i) {
            auto const  sub_name = orkey.get_sub_name(i);

            //wcout << offset << sub_name << L"\n";
            EnumTree(ORegKey(orkey, sub_name), level + 1);
        }
    }
}


int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <path to Syscache.hve>";
        return -1;
    }

    FilePath    syscache_path{ argv[1] };

    setlocale(LC_CTYPE, "");

    try {
        //TempDir::Ptr        temp_dir{ TempDir::create("syscache_temp") };
        //TempFile::Ptr       syscache_temp{ temp_dir->get_file("Syscache", "hve") };
        //FilePath            target_dir{syscache_temp->path()};
        FilePath            target_dir{ R"(c:\temp)" };
        FilePath            target{ target_dir / syscache_path.filename() };
        auto                copy_if{[ &syscache_path, &target](AnsiString const &ext) { 
                                        FilePath    new_target{ target.string() + ext };

                                        if (!fs::exists(new_target)) {
                                            FilePath    source{syscache_path.string() + ext};
                                            FilePath    new_source = R"(\\?\)" / source;
                                            copy_protected_file(new_source, new_target);
                                        }}};
        copy_if("");
        copy_if(".LOG1");
        copy_if(".LOG2");

        cout << "open " << target.string() << "\n";

        ORegKey     orkey(target);
        Table       table{ TABLES[0]._tbl_name, TABLES[0]._fields, {orkey, orkey.get_sub_name(0)} };
        Row         row;
        #define     TO_STRING(X)  #X
        HKEY        root_key{ HKEY_LOCAL_MACHINE };
        AnsiString  root_key_name{ TO_STRING(HKEY_LOCAL_MACHINE) };
        AnsiString  tmp_key_name{ "\\TempHive" };
        auto        reg_cmd{ [&root_key_name, &tmp_key_name](AnsiString const& cmd, AnsiString const& arg = "") 
                             { return "Reg.exe " + cmd + " " + root_key_name + tmp_key_name + arg; }
                            };
        AnsiString  cmd_load_hive{ reg_cmd("load", " " + target.string()) };
        
        if (int result = bp::system(cmd_load_hive)) {
            throw std::runtime_error("'" + cmd_load_hive + "' failed: exit code " + std::to_string(result));
        }

        CRegKey key;
        LONG    status = key.Open(root_key, ansi_2_wide(tmp_key_name).c_str(), KEY_READ);
        if (status != ERROR_SUCCESS) {
            throw std::runtime_error(status_2_string("Open key " + root_key_name + tmp_key_name, status));
        }

        //EnumTree(orkey, 0);
        //cout << "g_subkeys_cnt: " << g_subkeys_cnt << ", g_values_cnt: " << g_values_cnt << "\n";

        for (auto row_no{ 0 }; row_no < table.row_count(); row_no++) {
            table.get_row(row_no, row);
            for (auto nv : row) {
                std::cout << nv.first << "=" << nv.second << "\n";
            }
        }

        if (int result = bp::system(reg_cmd("unload"))) {
            std::cerr << "'" << reg_cmd("unload") << "' failed: exit code " << std::to_string(result);
        }
    }
    catch (std::exception const& ex) {
        cerr << (AnsiString(typeid(ex).name()) + ": " + ex.what());
        return -1;
    }

    return 0;
}

