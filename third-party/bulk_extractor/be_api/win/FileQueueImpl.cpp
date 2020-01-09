#include "stdafx.h"
#include <boost/locale.hpp>
#include "FileQueueImpl.h"
#include "Utils.h"

CBEFileQueue::CBEFileQueue(const char* szFilePath, SSearchParams* pSP)
	: CBEQueue(pSP)
	, m_strFilePath(szFilePath)
{
	m_hFile = NULL;
}

CBEFileQueue::~CBEFileQueue()
{

}

bool CBEFileQueue::OnInitSource()
{
	OnCleanupSource();

	std::wstring wstrFilePath = boost::locale::conv::utf_to_utf<wchar_t>(m_strFilePath);

	m_hFile = CreateFileW(wstrFilePath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL, OPEN_EXISTING, 0, NULL);
	if (m_hFile == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	//get total length
	LARGE_INTEGER liSize = { 0 };
	if (!GetFileSizeEx(m_hFile, &liSize))
	{
		CloseHandle(m_hFile);
		return false;
	}

	m_llTotalLength = liSize.QuadPart;
	return true;
}

void CBEFileQueue::OnCleanupSource()
{
	if (m_hFile)
	{
		CloseHandle(m_hFile);
		m_hFile = NULL;
	}
}

FunctionBlockPtr CBEFileQueue::ReadNextBlock()
{
	if (!m_hFile)
		return NULL;

	LARGE_INTEGER liZero = { 0 };
	LARGE_INTEGER liCurrent = { 0 };
	SetFilePointerEx(m_hFile, liZero, &liCurrent, FILE_CURRENT);
	DWORD dwBlockSize = GetTotalBlockSize();//for all threads + overlap
	BYTE* pbData = new BYTE[dwBlockSize];
	DWORD dwRead = 0;

	if (!ReadFile(m_hFile, pbData, dwBlockSize, &dwRead, NULL)) {
		if (GetLastError() == ERROR_NO_SYSTEM_RESOURCES) {
			if (!ReadInChunks(m_hFile, pbData, dwBlockSize, &dwRead)) {
				delete[] pbData;
				return NULL;
			}
		}
		else {
			delete[] pbData;
			return NULL;
		}
	}
	if (dwRead == 0)
	{
		delete[] pbData;
		return NULL;
	}

	if (dwRead > m_dwOverlapSize)
	{
		//move the position back by overlap size
		LARGE_INTEGER liOverlap, liTemp;
		liOverlap.QuadPart = -((INT64)m_dwOverlapSize);
		SetFilePointerEx(m_hFile, liOverlap, &liTemp, FILE_CURRENT);
	}

	//if the data read is less than the block size, we'll need to use single thread processing
	ULONG ulNumThreads = (dwRead >= dwBlockSize) ? boost::thread::hardware_concurrency() : 1;
	FunctionBlockPtr pBlock((CFunctionBlock*) new CFunctionBE(liCurrent.QuadPart, pbData, dwRead, m_dwOverlapSize, ulNumThreads));
	return pBlock;
}
