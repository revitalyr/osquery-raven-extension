#pragma once
#include <vector>
#include <string>

#include "DataProcessor.h"
#include "FunctionBE.h"
#include "be_api.h"

#define READ_CHUNK_SIZE 16777216

class CBEQueue :  public CDataQueue
{
public:
	CBEQueue(SSearchParams* pSP);
	virtual ~CBEQueue();

	bool AddSearchPattern(const char* szPattern);
	bool Start();
	bool Stop();

protected:
	//must be set by derived class
	INT64 m_llTotalLength;
	
#if defined (_WIN32) && !defined(_WIN64)
	CRITICAL_SECTION m_cs;
#endif
	INT64 m_llProcessedData;

	virtual bool OnInitSource() = 0;
	virtual void OnCleanupSource() = 0;
	virtual FunctionBlockPtr ReadNextBlock() = 0;

	DWORD GetTotalBlockSize() const;
	DWORD GetTotalBlockSizeWithoutOverlap() const;

	virtual void OnStart();
	virtual void OnFinish();
	virtual bool OnBlockProcessed(FunctionBlockPtr pFunctionBlock);
	DWORD m_dwWindowSize;
	DWORD m_dwOverlapSize;
	std::vector<std::string> m_vecSearchPatterns;

private:

	void ThreadRoutine();
	volatile bool m_bStop;
	SSearchParams m_SP;
	boost::thread m_Thread;
};
