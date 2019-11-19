#include "stdafx.h"
#include <winioctl.h>
#include "DriveQueueImpl.h"
#include "Utils.h"

CBEDriveQueue::CBEDriveQueue(const char* szDrive, SSearchParams* pSP) :
	CBEQueue(pSP)
{
	m_chDriveLetter = szDrive[0];
	m_hDrive = NULL;
}

CBEDriveQueue::~CBEDriveQueue()
{

}

bool CBEDriveQueue::OnInitSource()
{
	OnCleanupSource();
	char szVolume[] = "\\\\.\\X:";
	szVolume[4] = m_chDriveLetter;
	m_hDrive = CreateFileA(szVolume, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL, OPEN_EXISTING, 0, NULL);
	if (m_hDrive == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	//get total length
	GET_LENGTH_INFORMATION	lengthInfo = { 0 };
	DWORD dwWritten = 0;
	if (!DeviceIoControl(m_hDrive, IOCTL_DISK_GET_LENGTH_INFO, NULL, 0,
		&lengthInfo, sizeof(lengthInfo), &dwWritten, NULL))
	{
		CloseHandle(m_hDrive);
		return false;
	}

	m_llTotalLength = lengthInfo.Length.QuadPart;

	return true;
}

void CBEDriveQueue::OnCleanupSource()
{
	if (m_hDrive)
	{
		CloseHandle(m_hDrive);
		m_hDrive = NULL;
	}
}

FunctionBlockPtr CBEDriveQueue::ReadNextBlock()
{
	if (!m_hDrive)
		return NULL;

	LARGE_INTEGER liZero = { 0 };
	LARGE_INTEGER liCurrent = { 0 };
	SetFilePointerEx(m_hDrive, liZero, &liCurrent, FILE_CURRENT);
	DWORD dwBlockSize = GetTotalBlockSize();//for all threads + overlap
	BYTE* pbData = new BYTE[dwBlockSize];
	DWORD dwRead = 0;
	if (!ReadFile(m_hDrive, pbData, dwBlockSize, &dwRead, NULL)) {
		if (GetLastError() == ERROR_NO_SYSTEM_RESOURCES) {
			if (!ReadInChunks(m_hDrive, pbData, dwBlockSize, &dwRead)) {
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
		SetFilePointerEx(m_hDrive, liOverlap, &liTemp, FILE_CURRENT);
	}

	//if the data read is less than the block size, we'll need to use single thread processing
	ULONG ulNumThreads = (dwRead >= dwBlockSize) ? boost::thread::hardware_concurrency() : 1;
	FunctionBlockPtr pBlock((CFunctionBlock*) new CFunctionBE(liCurrent.QuadPart, pbData, dwRead, m_dwOverlapSize, ulNumThreads));
	return pBlock;
}

