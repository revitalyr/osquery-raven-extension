// Syscache.cpp 
//

#include "stdafx.h"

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

using namespace std;

int main() {
    WideString          filepath{ LR"(\\?\C:\System Volume Information)" };
    WideString          filename{ LR"(Syscache.hve)" };
    WideString          fullpath{ filepath + L"\\" + filename };
    DWORD               path_desired_access{ FILE_LIST_DIRECTORY };
    DWORD               file_desired_access{ FILE_READ_DATA };
    DWORD               share_mode{ FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE };
    SECURITY_ATTRIBUTES*security_attributes{ nullptr };
    DWORD               creation_distribution{ OPEN_EXISTING };
    DWORD               flags_and_attributes{ FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_POSIX_SEMANTICS };
    HANDLE              template_file{ nullptr };

    setlocale(LC_CTYPE, "");
    wcout << L"open " << filename;

    try {
        TokenWithPrivileges token;

        if (!token.EnablePrivileges()) {
            cout << "token.EnablePrivileges() failed\n";
            return 2;
        }

        if (HANDLE h_file{ ::CreateFile(fullpath.c_str(), file_desired_access, share_mode, security_attributes, creation_distribution, flags_and_attributes, template_file) }; h_file != INVALID_HANDLE_VALUE) {
            cout << " ok!\n";

            ::CloseHandle(h_file);
        }
        else { 
            cout << " error " << GetLastError() << "\n";
            return 1;
        }
    }
    catch (std::exception const& ex) {
        cerr << (AnsiString(typeid(ex).name()) + ": " + ex.what());
        return -1;
    }

    return 0;
}

