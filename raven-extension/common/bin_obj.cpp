#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#include <string>
#include <functional>

#ifdef _MSC_VER
#include <windows.h>

	HMODULE g_hModuleHandle = NULL;

	bool res_to_file(std::string const& res_name, std::function<bool(void* buf, size_t size)> store_func) {
		HMODULE hinstApp = g_hModuleHandle ? g_hModuleHandle : GetModuleHandle(NULL);
		HRSRC hRsrc = FindResourceA(hinstApp, res_name.c_str(), "BINDATA");
		if (hRsrc == NULL)
			return false;
		HGLOBAL hResource = LoadResource(hinstApp, hRsrc);
		if (hResource == NULL)
			return false;

		DWORD dwResourceSize = SizeofResource(hinstApp, hRsrc);
		LPVOID lpfResource = LockResource(hResource);

		return store_func(lpfResource, dwResourceSize);
	}

#else //!_MSC_VER

#include "bin_obj.h"

RAVEN_INC_BIN_RES(icudata, "../../../osquery/osquery_trunc/build/libs/src/icu/icu_host-build/data/out/tmp/icudt64l.dat")

#ifdef __linux__
RAVEN_INC_BIN_RES(avml, "../../raven-extension/bins/avml");
RAVEN_INC_BIN_RES(libbulkextractor64, "../../../third-party/bulk_extractor/lin/x64/libbulkextractor64.so");
#elif __APPLE__
RAVEN_INC_BIN_RES(MacPmem_kext_zip, "../../raven-extension/bins/MacPmem.kext.zip");
RAVEN_INC_BIN_RES(libbulkextractor64, "../../../third-party/bulk_extractor/mac/x64/libbulkextractor64.dylib");
#endif

	bool res_to_file(std::string const& res_name, std::function<bool(void* buf, size_t size)> store_func)
	{
		bool res = false;
#define RAVEN_LOAD_RES(name) if (res_name == STR(name)) res = store_func(name ## _ptr, name ## _size)
		RAVEN_LOAD_RES(icudata);
#ifdef __linux__
		RAVEN_LOAD_RES(avml);
		RAVEN_LOAD_RES(libbulkextractor64);
#elif __APPLE__
		RAVEN_LOAD_RES(MacPmem_kext_zip);
		RAVEN_LOAD_RES(libbulkextractor64);
#endif
        return res;
	}

#endif // _MSC_VER
