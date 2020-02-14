#if defined(__linux__)
#define _FILE_OFFSET_BITS 64
#endif

#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#if defined(__linux__)
#include <sys/vfs.h>
#endif

#include "stdafx.h"
#include "DriveQueueImpl.h"
#include "Utils.h"

CBEDriveQueue::CBEDriveQueue(const char* szDrive, SSearchParams* pSP)
    : CBEQueue(pSP)
	, m_hDrive(-1)
    , m_path(szDrive)
{
}

CBEDriveQueue::~CBEDriveQueue()
{
}

bool CBEDriveQueue::OnInitSource()
{
	OnCleanupSource();
    // open volume
    m_hDrive = open(m_path.c_str(), O_RDONLY); 
    if (m_hDrive == -1) {
        return false;
    }
	// get total length
	if ((m_llTotalLength = get_disk_size(m_hDrive)) == 0) {
        close(m_hDrive);
        m_hDrive = -1;
    }

	return (m_llTotalLength > 0);
}

void CBEDriveQueue::OnCleanupSource()
{
	if (m_hDrive != -1) {
		close(m_hDrive);
		m_hDrive = -1;
	}
}

FunctionBlockPtr CBEDriveQueue::ReadNextBlock()
{
	if (m_hDrive == -1)
		return NULL;

    // get current offset
#if defined(__linux__)
    off_t off = lseek64(m_hDrive, 0, SEEK_CUR);
#else
    off_t off = lseek(m_hDrive, 0, SEEK_CUR);
#endif

	DWORD dwBlockSize = GetTotalBlockSize();//for all threads + overlap
	BYTE* pbData = new BYTE[dwBlockSize];
	ssize_t dwRead = 0;
    
    if ((dwRead = read(m_hDrive, pbData, dwBlockSize)) < 0 || dwRead == 0) {
        delete[] pbData;
		return NULL;
	}
	
    if (dwRead > m_dwOverlapSize) {
		//move the position back by overlap size
#if defined(__linux__)
        lseek64(m_hDrive, off + dwRead - m_dwOverlapSize, SEEK_SET);
#else
        lseek(m_hDrive, off + dwRead - m_dwOverlapSize, SEEK_SET);
#endif
	}

	//if the data read is less than the block size, we'll need to use single thread processing
	ULONG ulNumThreads = (dwRead >= dwBlockSize) ? boost::thread::hardware_concurrency() : 1;
	FunctionBlockPtr pBlock((CFunctionBlock*) new CFunctionBE(off, pbData, dwRead, m_dwOverlapSize, ulNumThreads));
	return pBlock;
}

