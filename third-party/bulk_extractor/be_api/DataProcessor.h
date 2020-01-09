#pragma once

#include <boost/thread.hpp>
#include <deque>

#include "base_types.h"

#define MAX_SUBBLOCK_COUNT		128
#define MAX_THREAD_COMPRESSOR	32L
#define MAX_SIZE_QUEUE 8L

class CBlockProcessor;
class CFunctionBlock;

using FunctionBlockPtr = std::shared_ptr<CFunctionBlock>;

class CSubblockProcessor
{

private:

	boost::thread m_Thread;	
	boost::mutex m_mtx;
	boost::condition_variable m_cond;
	bool m_fStop;

	ULONG m_ulThreadIndex;
	FunctionBlockPtr m_pFunctionBlock;

	void ProcessSubblock();

public:
	CSubblockProcessor();
	~CSubblockProcessor();

	void StartThread();
	void StopThread();

	void Start(FunctionBlockPtr pFunctionBlock, ULONG ulThreadIndex);
	void Wait();
};

//////////////////////////////////////////////////////////////////////////

class CBlockProcessor
{
	friend class CSubblockProcessor;

private:
	CSubblockProcessor m_SubblockThreads[MAX_THREAD_COMPRESSOR];

	ULONG m_ulThreadCount;

	volatile LONG m_lCurrentTask;
	volatile LONG m_lTaskCompleted;

	boost::mutex m_CritSec;

	static CBlockProcessor*	g_pInstance;

	void WaitAll();
	void StartThreads(FunctionBlockPtr pFunctionBlock);

	CBlockProcessor();
	~CBlockProcessor();

public:
	static CBlockProcessor* GetInstance();
	static void FreeInstance();

	bool DoWork(FunctionBlockPtr pFunctionBlock);
};

//////////////////////////////////////////////////////////////////////////

class CFunctionBlock
{
protected:
	const BYTE* m_pbInputData;
	DWORD m_dwTotalDataSize;
	DWORD m_dwOverlapSize;
	boost::mutex m_CritSec;
	ULONG m_ulThreadCount;

public:
	CFunctionBlock(const BYTE* pbInputData, DWORD dwTotalSize, DWORD dwOverlapSize, DWORD dwThreadCount);
	virtual ~CFunctionBlock();

	void Lock();	
	void Unlock();
	void SetThreadCount(ULONG ulCount) { m_ulThreadCount = ulCount; }
	ULONG GetThreadCount() const { return m_ulThreadCount; }
	virtual void Process(ULONG ulThreadIndex);
	DWORD GetDataSize() const { return m_dwTotalDataSize; }
};

//////////////////////////////////////////////////////////////////////////

class CDataQueue
{
private:
	boost::mutex m_CritSec;

	std::deque<FunctionBlockPtr> m_DataBlockList;
	boost::condition_variable m_hInsertedEvent;
	boost::thread m_hIOThread;
	volatile bool	   m_bStopThread;
	volatile bool m_bFinishPendingAndExit;

	void IOThreadRoutine();

public:
	CDataQueue();
	~CDataQueue();

	void StartDataQueue();
	void StopDataQueue(bool bFinishPendingBlocks);

	void AddBlockToProcess(FunctionBlockPtr pFunctionBlock);
	virtual bool OnBlockProcessed(FunctionBlockPtr pFunctionBlock);
};

void LogMsg(const char* szFormat, ...);
