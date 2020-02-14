#if defined(__linux__)
#define _FILE_OFFSET_BITS 64
#endif

#include <sys/types.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>

#include <boost/locale.hpp>

#include "FileQueueImpl.h"
#include "Utils.h"

CBEFileQueue::CBEFileQueue(const char* szFilePath, SSearchParams* pSP)
	: CBEQueue(pSP)
	, m_strFilePath(szFilePath)
{
	m_hFile = -1;
}

CBEFileQueue::~CBEFileQueue()
{

}

bool CBEFileQueue::OnInitSource()
{
	OnCleanupSource();

	m_hFile = open(m_strFilePath.c_str(), O_RDONLY);
	if (m_hFile == -1) {
		return false;
	}

    boost::system::error_code ec;
    uintmax_t sz = fs::file_size(fs::path(m_strFilePath), ec);

    if (!ec) {
    	m_llTotalLength = sz;
    }

	return !ec;
}

void CBEFileQueue::OnCleanupSource()
{
	if (m_hFile != -1)
	{
		close(m_hFile);
		m_hFile = -1;
	}
}

FunctionBlockPtr CBEFileQueue::ReadNextBlock()
{
	if (!m_hFile)
		return NULL;

#if defined(__linux__)
    off_t off = lseek64(m_hFile, 0, SEEK_CUR);
#else
    off_t off = lseek(m_hFile, 0, SEEK_CUR);
#endif

	DWORD dwBlockSize = GetTotalBlockSize();//for all threads + overlap
	BYTE* pbData = new BYTE[dwBlockSize];
	ssize_t dwRead = 0;

    if ((dwRead = read(m_hFile, pbData, dwBlockSize)) < 0 || dwRead == 0) {
        delete[] pbData;
		return NULL;
	}

	if (dwRead > m_dwOverlapSize) {
		//move the position back by overlap size
#if defined(__linux__)
        lseek64(m_hFile, off + dwRead - m_dwOverlapSize, SEEK_SET);
#else
        lseek(m_hFile, off + dwRead - m_dwOverlapSize, SEEK_SET);
#endif
	}

	//if the data read is less than the block size, we'll need to use single thread processing
	ULONG ulNumThreads = (dwRead >= dwBlockSize) ? boost::thread::hardware_concurrency() : 1;
	FunctionBlockPtr pBlock((CFunctionBlock*) new CFunctionBE(off, pbData, dwRead, m_dwOverlapSize, ulNumThreads));
	return pBlock;
}

