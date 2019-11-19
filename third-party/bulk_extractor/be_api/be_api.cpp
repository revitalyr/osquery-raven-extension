#include "stdafx.h"
#include "be_api.h"
#include "BEQueue.h"
#include "FileQueueImpl.h"
#include "DriveQueueImpl.h"

LIBRARY_API BE_HANDLE BE_CreateFileExtractor(const char* szFilePath, SSearchParams* pSP)
{
	CBEFileQueue* pBEQueue = new CBEFileQueue(szFilePath, pSP);
	return (BE_HANDLE)pBEQueue;
}

LIBRARY_API BE_HANDLE BE_CreateDriveExtractor(const char* szDrive, SSearchParams* pSP)
{
	CBEDriveQueue* pBEQueue = new CBEDriveQueue(szDrive, pSP);
	return (BE_HANDLE)pBEQueue;
}

LIBRARY_API int BE_AddSearchPattern(BE_HANDLE hExtractor, const char* szPattern)
{
	CBEQueue* pBEQueue = (CBEQueue*)hExtractor;
	return pBEQueue->AddSearchPattern(szPattern);
}

LIBRARY_API int BE_StartSearch(BE_HANDLE hExtractor)
{
	CBEQueue* pBEQueue = (CBEQueue*)hExtractor;
	return pBEQueue->Start();
}

LIBRARY_API int BE_StopSearch(BE_HANDLE hExtractor)
{
	CBEQueue* pBEQueue = (CBEQueue*)hExtractor;
	return pBEQueue->Stop();
}

LIBRARY_API void BE_Close(BE_HANDLE hExtractor)
{
	CBEQueue* pBEQueue = (CBEQueue*)hExtractor;
	delete pBEQueue;
}
