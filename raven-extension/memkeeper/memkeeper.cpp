// A short program to demonstrate dynamic memory allocation
// using a structured exception handler.

#include <windows.h>
#include <tchar.h>
#include <stdio.h>
#include <stdlib.h>             // For exit

size_t dwPages = 0;              // Count of pages gotten so far
size_t dwPageSize;               // Page size on this computer

VOID ErrorExit(LPCTSTR lpMsg)
{
	_tprintf(TEXT("Error! %s with error code of %ld.\n"),
		lpMsg, GetLastError());
	exit(0);
}

int _tmain(int argc, PTCHAR* argv)
{
	LPVOID lpvBase;               // Base address of the test memory
	LPTSTR lpPtr;                 // Generic character pointer
	BOOL bSuccess;                // Flag
	SYSTEM_INFO sSysInfo;         // Useful information about the system

	if (argc != 2) {
		ErrorExit(TEXT("arg1 required - string to store in memory"));
	}

	GetSystemInfo(&sSysInfo);     // Initialize the structure.

	_tprintf(TEXT("This computer has page size %d.\n"), sSysInfo.dwPageSize);

	dwPageSize = sSysInfo.dwPageSize;

	PTCHAR str = argv[1];
	dwPages = (_tcslen(str) + dwPageSize) / dwPageSize;

	lpvBase = VirtualAlloc(
		NULL,
		dwPages * dwPageSize,
		MEM_RESERVE | MEM_COMMIT,
		PAGE_READWRITE);
	if (lpvBase == NULL)
		ErrorExit(TEXT("VirtualAlloc reserve failed."));

	lpPtr = (LPTSTR)lpvBase;

	CopyMemory(lpPtr, str, _tcslen(str));

	_tprintf(TEXT("string at 0x%p\n"), lpPtr);
	system("pause");

	// Release the block of pages when you are finished using them.

	bSuccess = VirtualFree(
		lpvBase,       // Base address of block
		0,             // Bytes of committed pages
		MEM_RELEASE);  // Decommit the pages

	_tprintf(TEXT("Release %s.\n"), bSuccess ? TEXT("succeeded") : TEXT("failed"));

	return 0;
}