#include "stdafx.h"
#include <functional>

#ifndef GLOG_NO_ABBREVIATED_SEVERITIES
#define GLOG_NO_ABBREVIATED_SEVERITIES
#endif
#define GOOGLE_GLOG_DLL_DECL
#include <glog/logging.h>

bool InstallDriver(FilePath const& path);
void UninstallDriver();

typedef std::function<bool(unsigned long long start, void* data, DWORD bytes)> memcb_t;
bool DumpMemoryToCallback(memcb_t const& cb);
bool DumpFileToCallback(FilePath const& fn, memcb_t const& cb);

#ifdef DUMP_PROCESS
bool DumpProcessToCallback(std::string const& process_name, memcb_t const& cb);
#endif

struct virtual_info {
	std::string process_name;
	std::string module_path;
};

typedef std::function<bool(unsigned long long start, void* data, DWORD bytes, virtual_info const& info)> memcb2_t;
bool DumpProcessToCallback2(std::string const& process_name, memcb2_t const& f);
