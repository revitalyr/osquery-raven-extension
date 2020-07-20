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
    struct ORegTable 
        : public DefTable
    {
        ORegKey         _orkey;
        ORegKey::Info   _info;

        ORegTable(AnsiString const& tbl_name, AnsiStringArray const& fields, ORegKey obj_store) 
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

                row[nv._name.empty() ? "subkey" : wide_2_ansi(nv._name)] = wide_2_ansi(value);
            }

            return row;
        }

        size_t  row_count() const {
            return _info.n_subkeys;
        }
    };

    struct TestRegTable
        : public DefTable
    {
        AnsiString      _tmp_key_name;
        FilePath        _data_path;
        fs::ifstream    _data_stream;

        TestRegTable(AnsiString const& tmp_key_name, FilePath const& data_path)
            : _tmp_key_name{ tmp_key_name }
            , _data_path{  data_path }
            , _data_stream{ _data_path }
        {}

        void    export_hive(FilePath const& src) {
            static char const * EXPORT_HIVE_FMT[]{
                "Reg.exe load   HKLM\\%s %s\n",
                "Reg.exe query  HKLM\\%s\\DefaultObjectStore\\ObjectTable /s >%s\n",
                "Reg.exe unload HKLM\\%s\n"
            };
            static char const   BATCH_NAME[]{ "export_hive.bat" };

            FilePath            cmd{ _data_path.parent_path() / BATCH_NAME };

            {
                fs::ofstream    cmd_data(cmd);
                char            buf[1024];

                sprintf_s(buf, array_size(buf) - 1, EXPORT_HIVE_FMT[0], _tmp_key_name.c_str(), src.string().c_str());
                cmd_data << buf;
                sprintf_s(buf, array_size(buf) - 1, EXPORT_HIVE_FMT[1], _tmp_key_name.c_str(), _data_path.string().c_str());
                cmd_data << buf;
                sprintf_s(buf, array_size(buf) - 1, EXPORT_HIVE_FMT[2], _tmp_key_name.c_str());
                cmd_data << buf;
            }

            cout << "export " << src.string() << " to " << _data_path.string() << "\n";
            if (int result = bp::system(cmd.c_str())) {
                throw std::runtime_error("'" + cmd.string() + "' failed: exit code " + std::to_string(result));
            }

            _data_stream.open(_data_path);
        }

        Row& get_row(size_t row_no, Row& row) {
            char            buf[1024];
            AnsiString      lines[14];
            auto            get_last{ [](AnsiString const& s, char delim) { 
                                            return s.substr(s.find_last_of(delim) + 1); 
                                    } };
            auto            as_string{ [](AnsiString const& bin) {
                                            WideString  result;
                                            for (auto i{ 0 }; i < bin.length(); i += 4) {
                                                char    c1 = std::stoi(bin.substr(i, 2), 0, 16);
                                                char    c2 = std::stoi(bin.substr(i + 2, 2), 0, 16);
                    
                                                result += wchar_t((c2 << 8) | c1);
                                            }
                                            return wide_2_ansi(result);
                                        } };

            row.clear();
            for (auto& line : lines) {
                _data_stream.getline(buf, array_size(buf) - 1);
                line = buf;
            }

            row["subkey"] = get_last(lines[1], '\\');
            row["_ObjectId_"] = get_last(lines[2], ' ');
            row["_ObjectLru_"] = get_last(lines[3], ' ');
            row["_FileId_"] = get_last(lines[4], ' ');
            row["_Usn_"] = get_last(lines[5], ' ');
            row["_UsnJournalId_"] = get_last(lines[6], ' ');
            row["AeFileID"] = as_string(get_last(lines[7], ' '));
            row["AeProgramID"] = as_string(get_last(lines[8], ' '));

            return row;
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
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <path to Syscache.hve>";
        return -1;
    }

    FilePath            syscache_path{ argv[1] };
    FilePath            export_path{ argc > 2 ? argv[2] : "" };

    //TempDir::Ptr        temp_dir{ TempDir::create("syscache_temp") };
    //TempFile::Ptr       syscache_temp{ temp_dir->get_file("Syscache", "hve") };
    //FilePath            target_dir{syscache_temp->path()};
    FilePath            target_dir{ R"(c:\temp)" };
    FilePath            target{ target_dir / syscache_path.filename() };

    setlocale(LC_CTYPE, "");

    if (export_path.empty() || !fs::exists(export_path)) {
        export_path = target_dir / "syscache.dmp";
    }

    try {
        TestRegTable        test_table{ "TempHive", export_path };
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


        if(!fs::exists(export_path))
            test_table.export_hive(target);

        cout << "open " << target.string() << "\n";

        ORegKey     orkey(target);
        ORegTable   or_table{ TABLES[0]._tbl_name, TABLES[0]._fields, {orkey, orkey.get_sub_name(0)} };
        Row         or_row, test_row;

        //EnumTree(orkey, 0);
        //cout << "g_subkeys_cnt: " << g_subkeys_cnt << ", g_values_cnt: " << g_values_cnt << "\n";

        for (auto row_no{ 0 }; row_no < or_table.row_count(); row_no++) {
            or_table.get_row(row_no, or_row);
            test_table.get_row(row_no, test_row);
            
            for (auto nv : or_row) {
                std::cout << nv.first << "=" << nv.second;
                if (test_row.at(nv.first) != nv.second)
                    std::cerr << " missmatch: expected '" << test_row.at(nv.first) << "'";
                std::cout << "\n";
            }
        }
    }
    catch (std::exception const& ex) {
        cerr << (AnsiString(typeid(ex).name()) + ": " + ex.what());
        return -1;
    }

    return 0;
}

