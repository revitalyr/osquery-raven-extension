#include "stdafx.h"

bool InstallDriver(FilePath const& path);
void UninstallDriver();

bool DumpMemoryToCallback(std::function<bool(char* mem_data, DWORD mem_bytes)> const& f);
