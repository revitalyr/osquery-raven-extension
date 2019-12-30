#include "bin_obj.h"

std::vector<FilePath> g_extracted_libs;

bool extract_lib(FilePath const& fn, std::string const& res_name)
{
	// clean old version
	boost::system::error_code ec;
	fs::permissions(fn, fs::perms::add_perms | fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, ec);
	fs::remove(fn, ec);

	bool fRes = res_to_file(res_name, [&fn](void* buf, size_t size) -> bool {
		int f = posix_creat(fn.string().c_str());
		if (f == -1)
			return false;

		int written = posix_write(f, buf, size);
		posix_close(f);
		if (size != written) {
			posix_unlink(fn.string().c_str());
			return false;
		}
		return true;
	});
	if (!fRes) {
		return false;
	}

#ifdef _WIN32
	// open the file again, now with the DELETE_ON_CLOSE flag and lose HANDLE
	(void*)CreateFileW(fn.wstring().c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
		OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE, NULL);
#else
	fs::permissions(fn, fs::perms::add_perms | fs::perms::owner_exe | fs::perms::group_exe | fs::perms::others_exe, ec);
    g_extracted_libs.push_back(fn);
#endif

	return true;
}

void clean_extracted_libs()
{
	for (auto& l : g_extracted_libs) {
		boost::system::error_code ec;
		fs::permissions(l, fs::perms::add_perms | fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, ec);
		fs::remove(l, ec);
	}
	g_extracted_libs.clear();
}

bool getWindowsBit(bool& isWindows64bit)
{
#ifdef _WIN64
	// If your code is 64 - bit and running, then Windows is 64 - bit
	isWindows64bit = true;
	return true;
#elif _WIN32
	// If your process is 32-bit - call IsWow64Process()
	// 32-bit processes run in WOW64 on 64-bit Windows

	BOOL isWow64 = FALSE;

	// IsWow64Process is not available on all supported versions of Windows.

	typedef BOOL(WINAPI * LPFN_ISWOW64PROCESS)(HANDLE, PBOOL);
	LPFN_ISWOW64PROCESS fnIsWow64Process = (LPFN_ISWOW64PROCESS)GetProcAddress(GetModuleHandle(TEXT("kernel32")), "IsWow64Process");

	if (fnIsWow64Process) {
		if (!fnIsWow64Process(GetCurrentProcess(), &isWow64)) {
			return false;
		}
		isWindows64bit = (!!isWow64);
		return true;
	}
	return false;
#else
	assert(0);
	return false;
#endif
}
