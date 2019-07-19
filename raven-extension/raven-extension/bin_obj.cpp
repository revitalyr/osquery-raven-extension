#include "stdafx.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#ifdef _LINUX
#include <linux/fs.h>
#endif

#include "bin_obj.h"

#ifdef _MSC_VER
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

//RAVEN_INC_BIN_RES(winpmem_x64_sys, "bins/winpmem_x64.sys");

	bool res_to_file(std::string const& res_name, std::function<bool(void* buf, size_t size)> store_func)
	{
		bool res = false;

		RAVEN_LOAD_RES(winpmem_x64_sys);
		return res;
	}

#endif // _MSC_VER
