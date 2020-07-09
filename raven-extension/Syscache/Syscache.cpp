// Syscache.cpp 
//

#include "stdafx.h"

#include <ShlObj_core.h>

#include "win_utils.h"
#include "TempFiles.h"
#include "ORegKey.h"

using namespace std;
using namespace raven;

using StreamBuf = std::ostringstream;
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

    struct Fringer {
        StreamBuf & _buf;
        AnsiString  _close;

        Fringer(StreamBuf& buf, AnsiString const& open, AnsiString const& close) 
            : _buf{buf}
            , _close{close}
        {
            _buf << open;
        }
        ~Fringer() {
            _buf << _close;
        }
    };

    StreamBuf   & quote(StreamBuf& buf, AnsiString const & text) {
        Fringer fringer{buf, "\"", "\""};
        buf << text;
        return buf;
    }

    AnsiString  to_json(NamedValue const& nv) {
        StreamBuf   buf;
        {
            Fringer fringer{buf, "{", "}"};

            quote(buf, wide_2_ansi(nv._name)) << ":";
            quote(buf, wide_2_ansi(nv._value));
        }
        return buf.str();
    }

    struct JsonWriter {
        struct Array {

        };
    };

    struct BranchToJSON {
        struct Node {
            ORegKey     _orkey;
            DWORD       _subkeys_cnt{ 0 };
            DWORD       _subkey_no{ 0 };
            DWORD       _values_cnt{ 0 };
            FILETIME    _last_write_time{ 0 };
        };

        using           Stack = std::stack<Node>;
        Stack           _path;

                    BranchToJSON(ORegKey const& orkey) {
                                _path.push({ orkey });
                                update_node();
                            }

        void        update_node() {
                                Node    & n{ _path.top() };
                                n._orkey.query_info(&n._subkeys_cnt, &n._values_cnt, &n._last_write_time);
                            }


        bool        process_values(StreamBuf& buf) {
            Node      & n{ _path.top() };
            bool        has_values{ n._values_cnt > 0 };

            if (has_values) {
                Fringer fringer{buf, "[", "]"};

                for (auto val_no{ 0 }; val_no < n._values_cnt; ++val_no) {
                    buf << (val_no > 0 ? "," : "") << to_json(n._orkey.get_value(val_no));
                }
            }

            return has_values;
        }

        bool        process_branch(StreamBuf& buf) {
            Node      & n{ _path.top() };

            if (process_values(buf))
                buf << ",";

            if (n._subkeys_cnt > 0) {
                Fringer fringer{buf, "{", "}"};

                for (auto sub_no{0}; sub_no < n._subkeys_cnt; ++sub_no) {
                    WideString  sub_name{ n._orkey.get_sub_name(sub_no) };

                    quote(buf, wide_2_ansi(sub_name)) << ":";
                    _path.push({ ORegKey(n._orkey, sub_name) });
                    update_node();

                    if (!process_branch(buf))
                        return false;
                }
            }
            else
                return false;

            return true;
        }

        AnsiString  get_next() {
            StreamBuf   buf;
            Fringer     fringer{buf, "{", "}"};

            process_branch(buf);

            return buf.str();
        }
    };
}

Row & gather_row(ORegKey const& orkey, Row & row) {
    //for (auto const it : orkey) {
    //    std::wcout << it._name << L"=" << it._value << L"\n";
    //}

    BranchToJSON    processor(orkey);
    
    std::cout << processor.get_next() << "\n";

    return row;
}

DWORD       g_subkeys_cnt{ 0 };
DWORD	    g_values_cnt{ 0 };

void EnumTree(ORegKey const & orkey, size_t level) {
    WideString  offset(level * 2, ' ');
    DWORD	    subkeys_cnt;
    DWORD	    values_cnt;
    FILETIME    last_write_time;

    orkey.query_info(&subkeys_cnt, &values_cnt, &last_write_time);
    
    g_subkeys_cnt += subkeys_cnt;
    g_values_cnt += values_cnt;

    if (values_cnt) {
        //wcout << offset << L"values: " << values_cnt << L"\n";
        values_cnt = min(values_cnt, LIMIT_VALUES_CNT);
        for (DWORD i{ 0 }; i < values_cnt; ++i) {
            auto const  nv = orkey.get_value(i);
            wcout << offset << nv._name << "=" << nv._value << L"\n";
        }
    }

    if (subkeys_cnt) {
        //wcout << offset << L"subkeys: " << subkeys_cnt << L"\n";
        subkeys_cnt = min(subkeys_cnt, LIMIT_SUBKEYS_CNT);
        for (DWORD i{ 0 }; i < subkeys_cnt; ++i) {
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
    FilePath    fullpath{ argc > 1 ? argv[1] : R"(C:\System Volume Information\Syscache.hve)" };

    setlocale(LC_CTYPE, "");

    if (!IsUserAnAdmin()) {
        std::cerr << "Not admin account";
        return -1;
    }

    try {
        //TempDir::Ptr        temp_dir{ TempDir::create("syscache_temp") };
        //TempFile::Ptr       syscache_temp{ temp_dir->get_file("Syscache", "hve") };
        //FilePath            target_dir{syscache_temp->path()};
        FilePath            target{R"(c:\temp)" / fullpath.filename() };
        auto                copy_if{[&fullpath, &target](AnsiString const &ext) { 
                                                                                    FilePath    new_target{ target.string() + ext };

                                                                                    if (!fs::exists(new_target)) {
                                                                                        FilePath    source{fullpath.string() + ext};
                                                                                        FilePath    new_source = R"(\\?\)" / source;
                                                                                        copy_protected_file(new_source, new_target);

                                                                                    }
                                                                                }};
        copy_if("");
        copy_if(".LOG1");
        copy_if(".LOG2");

        cout << "open " << target.string() << "\n";
        ORegKey orkey(target);

        EnumTree(orkey, 0);
        cout << "g_subkeys_cnt: " << g_subkeys_cnt << ", g_values_cnt: " << g_values_cnt << "\n";

        //Row         row;
        //WideString  sub_name{ orkey.get_sub_name(0) };

        //gather_row({ orkey, sub_name }, row);
    }
    catch (std::exception const& ex) {
        cerr << (AnsiString(typeid(ex).name()) + ": " + ex.what());
        return -1;
    }

    return 0;
}

