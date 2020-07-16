// Syscache.cpp 
//

#include "stdafx.h"

#include <boost/interprocess/file_mapping.hpp>
#include <boost/interprocess/mapped_region.hpp>

#include <ShlObj_core.h>

#include "BranchToJSON.h"
#include "win_utils.h"
#include "TempFiles.h"
#include "ORegKey.h"
#include "RegFileParser.hpp"

using namespace std;
using namespace raven;
using namespace reg_parser;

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

        Row& get_row(DWORD row_no, Row& row) {
            ORegKey sub_key{ _orkey, _orkey.get_sub_name(row_no) };
            row.clear();

            for (DWORD i{ 0 }, N{ sub_key.query_info().n_values }; i < N; ++i) {
                NamedValue  nv{ sub_key.get_value(i) };
                WideString  value{ nv._type == REG_BINARY ? nv.decode_16LE() : nv.str_value() };
                row[wide_2_ansi(nv._name)] = wide_2_ansi(value);
            }

            return row;
        }
    };

    struct Verifier
        : public IRegFileObserver<TCHAR>
    {
        Table           _table;
        Row             _row;
        DWORD           _row_no;

            Verifier(AnsiString const& tbl_name, AnsiStringArray const& fields, ORegKey obj_store)
                : _table{ tbl_name, fields, obj_store }
                , _row_no{ 0 }
            {
            }
            ~Verifier() override 
            {}

        void OnKeyFound(const TCHAR* begin, const TCHAR* end) override {
                std::wcout << __func__ << L": " << WideString(begin, end) << std::endl;
            }
        void OnValueFound(const TCHAR* nameBegin, const TCHAR* nameEnd, const TCHAR* dataBegin, const TCHAR* dataEnd) override {
                std::wcout << __func__  << L": " << WideString(nameBegin, nameEnd) 
                                        << L"=" << WideString(dataBegin, dataEnd) << std::endl;
                _table.get_row(_row_no++, _row);
                for (auto nv : _row) {
                    std::cout << nv.first << "=" << nv.second << "\n";
                }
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

void throw_last_error(AnsiString const& title) {
    throw std::runtime_error(status_2_string(title, GetLastError()));
}

void copy_protected_file(FilePath const& src, FilePath const& dst) {
    using               FileHandle = std::unique_ptr<void, BOOL(*)(void*)>;
    DWORD               share_mode{ FILE_SHARE_READ };
    SECURITY_ATTRIBUTES*security_attributes{ nullptr };
    DWORD               creation_distribution{ OPEN_EXISTING };
    DWORD               flags_and_attributes{ FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_POSIX_SEMANTICS };
    HANDLE              template_file{ nullptr };
    BYTE                buf[1024 * 100];
    DWORD               red, written;
    CAccessToken        token;
    CTokenPrivileges    privileges;

    if (!IsUserAnAdmin()) 
        throw std::runtime_error("Not admin account");

    SetLastError(0);

    if (!token.GetProcessToken(TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY)) {
        throw_last_error("token.GetProcessToken()");
    }

    for (auto name : { SE_BACKUP_NAME, SE_RESTORE_NAME }) {
        if (!privileges.Add(name, true)) {
            throw_last_error(wide_2_ansi(WideString(L"can't set privilege ") + name));
        }
    }

    if (!token.EnableDisablePrivileges(privileges)){
        throw_last_error("token.EnableDisablePrivileges()");
    }

    FileHandle  h_src( CreateFile(src.c_str(), FILE_READ_DATA, share_mode, security_attributes, OPEN_EXISTING, flags_and_attributes, template_file), ::CloseHandle);
    if(h_src.get() == INVALID_HANDLE_VALUE)
        throw_last_error("open " + src.string());

    FileHandle          h_dst( CreateFile(dst.c_str(), FILE_WRITE_DATA, share_mode, security_attributes, CREATE_ALWAYS, flags_and_attributes, template_file),
                              ::CloseHandle);
    if(h_dst.get() == INVALID_HANDLE_VALUE)
        throw_last_error("open " + dst.string());

    std::cout << "copy " << src.string() << " into " << dst << "\n";

    while (ReadFile(h_src.get(), buf, array_size(buf) - 1, &red, nullptr) && (red > 0)) {
        if(!WriteFile(h_dst.get(), buf, red, &written, nullptr) || (red != written))
            throw_last_error("write " + dst.string());
    }

    if((red != 0) || (GetLastError() != 0))
        throw_last_error("read " + src.string());
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <path to Syscache.hve> <path to corresponding .reg>";
        return -1;
    }

    FilePath    syscache_path{ argv[1] };
    FilePath    reg_text_path{ argv[2] };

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
        ORegKey orkey(target);

        //EnumTree(orkey, 0);
        //cout << "g_subkeys_cnt: " << g_subkeys_cnt << ", g_values_cnt: " << g_values_cnt << "\n";
        cout << "load " << reg_text_path.string() << "\n";
        using namespace  boost::interprocess;
        file_mapping            reg_text{ reg_text_path.string().c_str(), read_only };
        mapped_region	        reg_text_map{ reg_text, read_only, 0, fs::file_size(reg_text_path) };
        Verifier                verifier{ TABLES[0]._tbl_name, TABLES[0]._fields, {orkey, orkey.get_sub_name(0)} };
        CRegFileParser<TCHAR>   reg_parser(&verifier);

        if (!reg_parser.Parse((TCHAR*)reg_text_map.get_address()))
            throw std::exception("Parsing fail.");
    }
    catch (std::exception const& ex) {
        cerr << (AnsiString(typeid(ex).name()) + ": " + ex.what());
        return -1;
    }

    return 0;
}

