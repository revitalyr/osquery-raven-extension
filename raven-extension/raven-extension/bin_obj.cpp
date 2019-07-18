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

	RAVEN_INC_BIN_RES(filesystem_schema, "../../../../raven-shared/avro/schemas/filesystem_schema.json");
	RAVEN_INC_BIN_RES(sysinfo_schema, "../../../../raven-shared/avro/schemas/sysinfo_schema.json");

	#if defined(_WIN32)
		RAVEN_INC_BIN_RES(event_schema, "../../../../raven-shared/avro/schemas/event_schema.json");
	#endif

	#if defined (RAVEN_STANDALONE)
		#ifdef _WIN64
			RAVEN_INC_BIN_RES(winpmem_sys, "../../../standalone/win/bins/winpmem_x64.sys");
		#else
			RAVEN_INC_BIN_RES(winpmem_sys, "../../../standalone/win/bins/winpmem_x86.sys");
		#endif
		#if defined(_MACOSX)
			RAVEN_INC_BIN_RES(macpmem, "../../../standalone/mac/bins/MacPmem.kext.zip");
		#endif
	#endif

	bool res_to_file(std::string const& res_name, std::function<bool(void* buf, size_t size)> store_func)
	{
		bool res = false;

		RAVEN_LOAD_RES(filesystem_schema);
		RAVEN_LOAD_RES(sysinfo_schema);

	#if defined(_WIN32)
		RAVEN_LOAD_RES(event_schema);
	#endif

	#if defined (RAVEN_STANDALONE)
		#if defined(_WIN32)
			RAVEN_LOAD_RES(winpmem_sys);
		#endif
		#if defined(_MACOSX)
			RAVEN_LOAD_RES(macpmem);
		#endif
	#endif

		return res;
	}

#endif // _MSC_VER
