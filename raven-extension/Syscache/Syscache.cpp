// Syscache.cpp 
//

#include "stdafx.h"

#include "win_utils.h"
#include "TempFiles.h"

using namespace std;
using namespace raven;

namespace {
    //CRegKey     load_hive(FilePath const& path) {
    //    HKEY        hkey;
    //    REGSAM      regsam =    KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE | KEY_READ
    //                          | KEY_WOW64_32KEY | KEY_WOW64_64KEY;

    //    if (auto status = RegLoadAppKey(path.c_str(), &hkey, regsam, 0, 0))
    //        throw std::runtime_error(status_2_string("RegLoadAppKey", status));

    //    return CRegKey(hkey);
    //}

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

        //CRegKey     hive{ load_hive(syscache_temp->path(), "DefaultObjectStore") };
        CRegKey     hive{ load_hive(fullpath, "DefaultObjectStore") };

        //hive.EnumKey

        cout << " ok!\n";
    }
    catch (std::exception const& ex) {
        cerr << (AnsiString(typeid(ex).name()) + ": " + ex.what());
        return -1;
    }

    return 0;
}

