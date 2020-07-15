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

using WideStringArray = std::vector<WideString>;
using Row = std::vector<NamedValue>;
using Rows = std::vector<Row>;

#define LIMIT_VALUES_CNT    DWORD(0)
#define LIMIT_SUBKEYS_CNT   DWORD(1000000)

namespace {
    constexpr char const * TABLES[]             { "IndexTable", "LruList", "ObjectTable" };
    constexpr char const * INDEXTABLE_FIELDS[]  { "_IndexName_" };
    constexpr char const * LRULIST_FIELDS[]     { "CurrentLru" };
    constexpr char const * OBJECTTABLE_FIELDS[] { "_ObjectId_", "_ObjectLru_", "_FileId_", "_Usn_", "_UsnJournalId_" };
//---------------------------------------------------
    struct Verifier
        : public IRegFileObserver<TCHAR>
    {
        ORegKey         _obj_store;
        Row             _row;
        ORegKey::Info   _info;
        DWORD           _subkey_no;

            Verifier(ORegKey obj_store)
                : _obj_store{ obj_store }
                , _info{ _obj_store.query_info() }
                , _subkey_no{ 0 }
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

                if (_subkey_no < _info.n_subkeys) {
                    WideString  table_name{ _obj_store.get_sub_name(_subkey_no++) };
                    std::wcout << L"\n" << table_name << L"\n";
                    gather_row({ _obj_store, table_name }, _row);
                    for (auto nv : _row) {
                        std::wcout << nv._name << L"=" << nv._value << L"\n";
                    }
                }
                else
                    throw std::runtime_error("exceeding " + to_string(_info.n_subkeys) + " subkeys");
            }

        Row& gather_row(ORegKey const& orkey, Row& row) {
            WideString      col_name{ L"subkey" };
            ORegKey::Info   info{ orkey.query_info() };

            row.resize(0);
            row.reserve(info.n_values + info.n_subkeys);

            for (DWORD i{ 0 }; i < info.n_values; ++i) {
                row.emplace_back(orkey.get_value(i));
            }

            for (DWORD i{ 0 }; i < info.n_subkeys; ++i) {
                WideString      name{ orkey.get_sub_name(i) };
                ORegKey         subkey{ orkey, name };
                StreamBuf       buf;
                BranchToJSON    processor(subkey);
                {
                    Fringer     fringer{ buf, "{", "}" };

                    quote(buf, wide_2_ansi(name)) << ": ";
                    processor.get_next(buf);
                }
                row.push_back({ col_name + to_wstring(i), ansi_2_wide(buf.str()) });
            }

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
        for (DWORD i{ 0 }; i < min(info.n_values, LIMIT_VALUES_CNT); ++i) {
            auto const  nv = orkey.get_value(i);
            wcout << offset << nv._name << "=" << nv._value << L"\n";
        }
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
        Verifier                verifier{ {orkey, orkey.get_sub_name(0)} };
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

