#include "stdafx.h"
#include "Utils.h"
#include "BEQueue.h"

bool ReadInChunks(HANDLE hFile, PVOID lpBuffer, DWORD nNumberOfBytesToRead, PDWORD lpNumberOfBytesRead)
{
	*lpNumberOfBytesRead = 0;
	size_t chunks = nNumberOfBytesToRead / READ_CHUNK_SIZE;
	for (size_t i = 0; i < chunks; ++i) {
		DWORD dwReaded = 0;
		if (!ReadFile(hFile, (BYTE*)lpBuffer + i * READ_CHUNK_SIZE, READ_CHUNK_SIZE, &dwReaded, NULL)) {
			return false;
		}
		if (dwReaded == 0) {
			return true;
		}
		*lpNumberOfBytesRead += dwReaded;
	}
	DWORD nRemain = (nNumberOfBytesToRead % READ_CHUNK_SIZE);
	if (nRemain) {
		DWORD dwReaded = 0;
		if (!ReadFile(hFile, (BYTE*)lpBuffer + chunks * READ_CHUNK_SIZE, nRemain, &dwReaded, NULL)) {
			return false;
		}
		if (dwReaded == 0) {
			return true;
		}
		*lpNumberOfBytesRead += dwReaded;
	}
	return true;
}

library_loader ExtractSharedLib(std::string const& fn)
{
	library_loader res;
	char      TmpPath[MAX_PATH];
	char      BaseName[MAX_PATH];
	char      TmpName[MAX_PATH];
	char      *Ext;

#if defined(_WIN32) && !defined(__MINGW32__)
	strcpy_s(BaseName, fn.c_str());
#else
	strcpy(BaseName, fn.c_str());
#endif
	// erase extension
	if ((Ext = strchr(BaseName, '.')) != NULL)
		*Ext = '\0';

	GetTempPathA(sizeof TmpPath, TmpPath);
	GetTempFileNameA(TmpPath, BaseName, 0, TmpName);

	HMODULE hinstApp = GetModuleHandle(NULL);
	HRSRC hRsrc = FindResourceA(hinstApp, BaseName, "BINDATA");
	if (hRsrc == NULL)
		return res;
	HGLOBAL hResource = LoadResource(hinstApp, hRsrc);
	if (hResource == NULL)
		return res;

	DWORD dwResourceSize = SizeofResource(hinstApp, hRsrc);
	LPVOID lpfResource = LockResource(hResource);

	HANDLE hFile = CreateFileA(TmpName, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
		return res;

	DWORD dwWritten;
	WriteFile(hFile, lpfResource, dwResourceSize, &dwWritten, NULL);
	CloseHandle(hFile);
	if (dwResourceSize != dwWritten) {
		DeleteFileA(fn.c_str());
		return res;
	}

	// open the file again, now with the DELETE_ON_CLOSE flag
	hFile = CreateFileA(TmpName, GENERIC_READ, FILE_SHARE_READ, NULL,
		OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE, NULL);
	if (hFile == INVALID_HANDLE_VALUE)
		return res;

	res.load_library(TmpName);
	return res;
}
