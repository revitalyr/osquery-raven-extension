//win_utils.cpp
#include "stdafx.h"

#include <iomanip>

#define WIN32_NO_STATUS
#include <ntstatus.h>
#include <Windows.h>
#include <winternl.h>
#include <ShlObj_core.h>

#include <boost/locale.hpp>
#include <boost/dll/import.hpp>
#include <boost/iostreams/device/file_descriptor.hpp>
#include <boost/iostreams/stream.hpp>

#ifdef  UNICODE
#define __TEXT(quote) L##quote      // r_winnt
#else   /* UNICODE */               // r_winnt
#define __TEXT(quote) quote         // r_winnt
#endif /* UNICODE */                // r_winnt
#define TEXT(quote) __TEXT(quote)   // r_winnt

#include <atlsecurity.h>
#include <tsk/libtsk.h>

#include "win_utils.h"
#include "guards.h"
#include "helpers.h"

namespace raven_ns {
    CRegKey     load_hive(FilePath const& path, AnsiString const& key) {
        static HKEY     g_h_key{ nullptr };
        static FilePath g_path;

        if (g_path != path) {
            g_path = path;
            g_h_key = nullptr;

            adjust_permissions();

            if (auto error = RegLoadAppKeyW(path.wstring().c_str(), &g_h_key, KEY_READ, 0, 0)) {
                throw std::runtime_error(error_2_string(StreamFormat() << "RegLoadAppKey path='" << path << "'", error));
            }
        }

        return CRegKey(g_h_key);
    }

    AnsiString  error_2_string(AnsiString const& title, DWORD last_error) {
        using namespace     std;
        CHAR                message[1024 * 10];
        DWORD               dwLangId{ MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL) };
        std::ostringstream  result;

        result << title << " error 0x" << hex << setfill('0') << setw(8) << last_error << " (" << dec << last_error << "): ";

        if (FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM, NULL, last_error, dwLangId, LPSTR(message), sizeof(message), nullptr) > 0) {
            result << message;
        }

        return result.str();
    }

    AnsiString  status_2_string(AnsiString const& title, long status) {
        using namespace     std;
        using               Deleter = std::function<void (HMODULE)>;
        using               HModulePtr = std::unique_ptr<std::remove_pointer<HMODULE>::type, Deleter>;
        HModulePtr          ntdll(LoadLibrary(TEXT("NTDLL.DLL")), [](HMODULE h) {::FreeLibrary(h);});
        CHAR                message[1024 * 10];
        DWORD               dwLangId{ MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL) };
        std::ostringstream  result;

        result << title << ": status 0x" << hex << setfill('0') << setw(8) << status << " (" << dec << status << "): ";

        if (FormatMessageA(FORMAT_MESSAGE_FROM_HMODULE, ntdll.get(), status, dwLangId, LPSTR(message), sizeof(message), nullptr) > 0) {
            result << message;
        }

        return result.str();
    }

    WideString  ansi_2_wide(AnsiString const& s) {
        return boost::locale::conv::utf_to_utf<wchar_t>(s);
    }

    AnsiString  wide_2_ansi(WideString const& s) {
        return boost::locale::conv::utf_to_utf<char>(s);
    }

    void throw_last_error(AnsiString const& title) {
        throw std::runtime_error(error_2_string(title, GetLastError()));
    }

    void adjust_permissions() {
        using namespace     ATL;
        using               string_utils::from_unicode;
        CAccessToken        token;
        CTokenPrivileges    privileges;

        if (!IsUserAnAdmin())
            throw std::runtime_error("Not admin account");

        SetLastError(0);

        if (!token.GetEffectiveToken(TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY)) {
            throw_last_error("token.GetProcessToken()");
        }

        for (auto name : { SE_BACKUP_NAME, SE_RESTORE_NAME }) {
            if (!privileges.Add(name, true)) {
                throw_last_error("can't set privilege " + from_unicode(name));
            }
        }

        if (!token.EnableDisablePrivileges(privileges)) {
            throw_last_error("token.EnableDisablePrivileges()");
        }
    }

    bool copy_protected_file(FilePath const& src, FilePath const& dst) {
        namespace   io = boost::iostreams;
        using       fpstream_t = io::stream_buffer<io::file_descriptor_source>;

        adjust_permissions();

        DWORD       share_mode{ FILE_SHARE_READ };
        DWORD       flags_and_attributes{ FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_POSIX_SEMANTICS };
        HANDLE      template_file{ nullptr };

        if (HANDLE h_file{ ::CreateFileA(src.string().c_str(), FILE_READ_DATA, share_mode, nullptr, OPEN_EXISTING, flags_and_attributes, nullptr) };
                    h_file != INVALID_HANDLE_VALUE) {

            if (fs::exists(dst))
                fs::remove(dst);

            fpstream_t      fpstream(h_file, io::close_handle);
            std::istream    src_stream(&fpstream);

            if (!src_stream) {
                return false;
            }

            fs::ofstream dst_stream(dst, std::ios::binary);
            if (!dst_stream) {
                return false;
            }

            dst_stream << src_stream.rdbuf();
        } else {
            return false;
        }

        return true;
    }

    bool tsk_copy_file(FilePath const& src, FilePath const& dst) {
        // \\.\C:
		std::string drive = "\\\\.\\" + src.root_name().string().substr(0, 1) + ":";

        TSK_IMG_INFO* img_info = tsk_img_open_utf8_sing(drive.c_str(),
            TSK_IMG_TYPE_DETECT, 0);
        if (!img_info) {
            return false;
        }
        destroy_guard img_info_guard([&img_info]() {
			if (img_info) {
				tsk_img_close(img_info);
				img_info = NULL;
			}
        });

		TSK_FS_INFO* fs_info = tsk_fs_open_img(img_info, 0, TSK_FS_TYPE_DETECT);
        if (!fs_info) {
            return false;
        }
        destroy_guard fs_info_guard([&fs_info]() {
            if (fs_info) {
                tsk_fs_close(fs_info);
                fs_info = NULL;
            }
        });

        auto to_tsk_path = [](FilePath const& path) -> std::string
        {
            std::string p = boost::locale::conv::utf_to_utf<char>(path.wstring());
            std::replace(p.begin(), p.end(), '\\', '/');
            return p;
        };

        // Skip "C:\"
		std::string p = to_tsk_path(src);
        TSK_FS_FILE* f = tsk_fs_file_open(fs_info, NULL, src.is_absolute() ? p.substr(3).c_str() : p.c_str());
        if (!f) {
            return false;
        }
        destroy_guard f_guard([&f]() {
			if (f) {
				tsk_fs_file_close(f);
				f = NULL;
			}
        });

		fs::ofstream dstf(dst, std::ios::binary);
		if (!dstf) {
			return false;
		}

        std::vector<char> buf(2 * 1024 * 1024); // 2 Mb
        auto read_size = f->meta->size;
        while (read_size) {
			auto readed = tsk_fs_file_read(f, f->meta->size - read_size,
                buf.data(), std::min<size_t>((size_t) read_size, buf.size()),
                TSK_FS_FILE_READ_FLAG_NONE);
			if (readed == -1) {
                std::cerr << "readed == -1" << std::endl;
				return false;
			}

            if (!dstf.write(buf.data(), readed)) {
                std::cerr << "write" << std::endl;
                return false;
            }

            read_size -= readed;
        }

        return true;
    }

    FilePath make_hive_temp_copy(FilePath const& hive_path, FilePath const& target) {
        auto copy([&hive_path, &target] (AnsiString const& ext) {
            FilePath src{hive_path.string() + ext};
            AnsiString dst{ target.string() + ext };
            boost::system::error_code ec;

            if (fs::exists(src, ec)) {
                if (!copy_protected_file(src, dst)) {
                    if (!tsk_copy_file(src, dst)) {
                      throw std::runtime_error("Can't copy " + src.string() + " to " + dst);
                    }
                }
            }
        });

        adjust_permissions();

        copy("");
        // could not exist
        copy(".LOG1");
        copy(".LOG2");

        return target;
    }
    
}
