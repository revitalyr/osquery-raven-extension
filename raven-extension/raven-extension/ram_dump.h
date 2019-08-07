#include "stdafx.h"
#include <functional>

bool InstallDriver(FilePath const& path);
void UninstallDriver();

typedef std::function<bool(unsigned long long start, void* data, DWORD bytes)> memcb_t;
bool DumpMemoryToCallback(memcb_t const& f);

#ifdef DUMP_PROCESS
bool DumpProcessToCallback(std::string const& process_name, memcb_t const& f);
#endif
