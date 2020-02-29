#include "stdafx.h"
#include <functional>

bool InstallDriver(FilePath const& path);
bool AlreadyLoaded();
void UninstallDriver();

typedef std::function<bool(unsigned long long start, void* data, DWORD bytes)> memcb_t;
bool DumpMemoryToCallback(memcb_t const& cb);

#ifdef DUMP_PROCESS
bool DumpProcessToCallback(std::string const& process_name, memcb_t const& cb);
#endif
