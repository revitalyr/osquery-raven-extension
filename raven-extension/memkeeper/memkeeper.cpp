#include <windows.h>
#include <tchar.h>
#include <stdio.h>
#include <stdlib.h>

VOID ErrorExit(LPCTSTR lpMsg)
{
	_tprintf(TEXT("Error! %s with error code of %ld.\n"),
		lpMsg, GetLastError());
	exit(0);
}

int _tmain(int argc, PTCHAR* argv)
{
	SYSTEM_INFO sSysInfo;

	if (argc < 2) {
		ErrorExit(TEXT("arg1 required - string to store in memory"));
	}

	GetSystemInfo(&sSysInfo);     // Initialize the structure.

	size_t const dwPageSize = sSysInfo.dwPageSize;

	for (int i = 1; i < argc; i++) {

		PTCHAR str = argv[i];
		size_t dwPages = (_tcslen(str) + dwPageSize) / dwPageSize;

		LPVOID lpvBase = VirtualAlloc(
			NULL,
			dwPages * dwPageSize,
			MEM_RESERVE | MEM_COMMIT,
			PAGE_READWRITE);
		if (lpvBase == NULL)
			ErrorExit(TEXT("VirtualAlloc reserve failed."));

		LPTSTR lpPtr = (LPTSTR)lpvBase;

		CopyMemory(lpPtr, str, _tcslen(str));

		_tprintf(TEXT("0x%p\n"), lpPtr);
		fflush(stdout);
	}

	while (1) {
		_sleep(100);
	}

	return 0;
}