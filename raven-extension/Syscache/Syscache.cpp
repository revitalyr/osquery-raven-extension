// Syscache.cpp 
//

#include "stdafx.h"

#include "win_utils.h"
#include "TempFiles.h"
#include "ORegKey.h"

using namespace std;
using namespace raven;

using StreamBuf = std::ostringstream;
using WideStringArray = std::vector<WideString>;
using Row = std::vector<NamedValue>;
using Rows = std::vector<Row>;

namespace {
    constexpr char const * TABLES[]             { "IndexTable", "LruList", "ObjectTable" };
    constexpr char const * INDEXTABLE_FIELDS[]  { "_IndexName_" };
    constexpr char const * LRULIST_FIELDS[]     { "CurrentLru" };
    constexpr char const * OBJECTTABLE_FIELDS[] { "_ObjectId_", "_ObjectLru_", "_FileId_", "_Usn_", "_UsnJournalId_" };
//---------------------------------------------------
    struct TokenWithPrivileges {
        TokenWithPrivileges() {
            token_.GetEffectiveToken(TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY);
            token_.GetUser(&user_);
        }

        ~TokenWithPrivileges() {
            //token_.EnableDisablePrivileges(take_ownership_);
            //token_.EnableDisablePrivileges(restore_);
        }

        bool EnablePrivileges() {
            for (auto name : { SE_BACKUP_NAME, SE_RESTORE_NAME }) {
                if (!privileges_.Add(name, true)) {
                    std::wcerr << L"can't set privilege " << name;
                    return false;
                }
            }

            return token_.EnableDisablePrivileges(privileges_);
        }

        const CSid& GetUser() const {
            return user_;
        }
    private:
        CAccessToken        token_;
        CTokenPrivileges    privileges_;
        CSid                user_;
    };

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


        void        process_values(StreamBuf& buf) {
            Node      & n{ _path.top() };

            if (n._values_cnt > 0) {
                Fringer fringer{buf, "[", "]"};

                for (auto val_no{ 0 }; val_no < n._values_cnt; ++val_no) {
                    buf << (val_no > 0 ? "," :"") << to_json(n._orkey.get_value(val_no));
                }
            }
        }

        bool        process_branch(StreamBuf& buf) {
            Node      & n{ _path.top() };

            process_values(buf);

            if (n._subkeys_cnt > 0) {
                if (buf.tellp() > 1)
                    buf << ",";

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

void EnumTree(ORegKey const & orkey, size_t level) {
    WideString  offset(level * 2, ' ');
    DWORD	    subkeys_cnt;
    DWORD	    values_cnt;
    FILETIME    last_write_time;

    orkey.query_info(&subkeys_cnt, &values_cnt, &last_write_time);

    if (values_cnt) {
        wcout << offset << L"values: " << values_cnt << L"\n";
        values_cnt = min(values_cnt, DWORD(5));
        for (DWORD i{ 0 }; i < values_cnt; ++i) {
            auto const  nv = orkey.get_value(i);
            wcout << offset << nv._name << "=" << nv._value << L"\n";
        }
    }

    if (subkeys_cnt) {
        wcout << offset << L"subkeys: " << subkeys_cnt << L"\n";
        subkeys_cnt = min(subkeys_cnt, DWORD(10));
        for (DWORD i{ 0 }; i < subkeys_cnt; ++i) {
            auto const  sub_name = orkey.get_sub_name(i);

            wcout << offset << sub_name << L"\n";
            EnumTree(ORegKey(orkey, sub_name), level + 1);
        }
    }
}

int main(int argc, char* argv[]) {
    FilePath            fullpath{ argc > 1 ? argv[1]
                                           : R"(C:\System Volume Information\Syscache.hve)" };
    DWORD               desired_access{ FILE_READ_DATA };
    DWORD               share_mode{ FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE };
    SECURITY_ATTRIBUTES*security_attributes{ nullptr };
    DWORD               creation_distribution{ OPEN_EXISTING };
    DWORD               flags_and_attributes{ FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_POSIX_SEMANTICS };
    HANDLE              template_file{ nullptr };

    setlocale(LC_CTYPE, "");
    cout << "open " << fullpath.string();

    try {
        TokenWithPrivileges token;
        TempDir::Ptr        temp_dir{ TempDir::create("syscache_temp") };
        //TempFile::Ptr       syscache_temp{ temp_dir->get_file("Syscache", "hve") };

        if (!token.EnablePrivileges()) {
            cout << "token.EnablePrivileges() failed\n";
            return 2;
        }

        //{
        //    fs::ifstream  src(fullpath, std::ios::binary);
        //    fs::ofstream  dst(syscache_temp->path(), std::ios::binary);

        //    dst << src.rdbuf();
        //}


        ORegKey orkey(fullpath);

        cout << " ok!\n";

        //EnumTree(orkey, 0);
        Row         row;
        WideString  sub_name{ orkey.get_sub_name(0) };

        gather_row({ orkey, sub_name }, row);
    }
    catch (std::exception const& ex) {
        cerr << (AnsiString(typeid(ex).name()) + ": " + ex.what());
        return -1;
    }

    return 0;
}

