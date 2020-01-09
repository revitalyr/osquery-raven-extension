
#include "stdafx.h"
#include <stdarg.h>
#include "DataProcessor.h"

//////////////////////////////////////////////////////////////////////////

CSubblockProcessor::CSubblockProcessor()
{
	m_ulThreadIndex = -1;
	m_pFunctionBlock = NULL;
	m_fStop = false;
}

CSubblockProcessor::~CSubblockProcessor()
{
	StopThread();
}

void CSubblockProcessor::ProcessSubblock()
{
	boost::unique_lock<boost::mutex> l(m_mtx);
	while (!m_fStop) {
		if (m_pFunctionBlock) {
			l.unlock();
			m_pFunctionBlock->Process(m_ulThreadIndex);
			l.lock();
			m_pFunctionBlock.reset();
		} else {
			m_cond.wait(l);
		}
	}
}

void CSubblockProcessor::StopThread()
{
	boost::unique_lock<boost::mutex> l(m_mtx);
	if(m_Thread.get_id() != boost::thread::id()) {
		m_fStop = true;
		m_cond.notify_one();
		l.unlock();
		m_Thread.join();
	}
}

void CSubblockProcessor::StartThread()
{
	if(m_Thread.get_id() == boost::thread::id())
	{
		m_Thread = boost::thread(&CSubblockProcessor::ProcessSubblock, this);
	}
}

void CSubblockProcessor::Start(FunctionBlockPtr pFunctionBlock, ULONG ulThreadIndex)
{	
	boost::unique_lock<boost::mutex> l(m_mtx); 
	m_pFunctionBlock = pFunctionBlock;
	m_ulThreadIndex = ulThreadIndex;

	if(m_Thread.get_id() == boost::thread::id())
	{
		StartThread();
	}

	m_cond.notify_one();
}

void CSubblockProcessor::Wait()
{
	boost::unique_lock<boost::mutex> l(m_mtx);
	while (m_pFunctionBlock) {
		l.unlock();
		boost::this_thread::sleep_for(boost::chrono::milliseconds(100));
		l.lock();
	}
}

//////////////////////////////////////////////////////////////////////////

CBlockProcessor* CBlockProcessor::g_pInstance = NULL;

CBlockProcessor* CBlockProcessor::GetInstance()
{
	if(g_pInstance == NULL)
	{
		g_pInstance = new CBlockProcessor();
	}

	return g_pInstance;
}

void CBlockProcessor::FreeInstance()
{
	if(g_pInstance)
	{
		delete g_pInstance;

		g_pInstance = NULL;
	}
}

CBlockProcessor::CBlockProcessor()
{
	m_ulThreadCount = 0;
}

CBlockProcessor::~CBlockProcessor()
{	
}

void CBlockProcessor::WaitAll()
{
	for (ULONG i = 0; i < m_ulThreadCount; ++i)
	{
		m_SubblockThreads[i].Wait();
	}
}

void CBlockProcessor::StartThreads(FunctionBlockPtr pFunctionBlock)
{
	m_lTaskCompleted = 0;
	m_lCurrentTask = 0;
	m_ulThreadCount = pFunctionBlock->GetThreadCount();
	for(ULONG i = 0; i < m_ulThreadCount; i++)
	{
		m_SubblockThreads[i].Start(pFunctionBlock, i);
	}
}

bool CBlockProcessor::DoWork(FunctionBlockPtr pFunctionBlock)
{
	boost::lock_guard<boost::mutex> guard(m_CritSec);

	StartThreads(pFunctionBlock);
	WaitAll();

	return true;	
}

//////////////////////////////////////////////////////////////////////////

CDataQueue::CDataQueue()
{
	m_bStopThread = false;
	m_bFinishPendingAndExit = false;
}

CDataQueue::~CDataQueue()
{
}

void CDataQueue::StartDataQueue()
{
	StopDataQueue(false);

	m_bStopThread = false;
	m_bFinishPendingAndExit = false;
	m_hIOThread = boost::thread(&CDataQueue::IOThreadRoutine, this);
}

void CDataQueue::StopDataQueue(bool bFinishPendingBlocks = false)
{
	if (!bFinishPendingBlocks)
		m_bStopThread = true;//immediately stop
	else
		m_bFinishPendingAndExit = true;//finish pending then stop

	if(m_hIOThread.get_id() != boost::thread::id())
	{
		m_hInsertedEvent.notify_one();
		m_hIOThread.join();
	}
}

void CDataQueue::IOThreadRoutine()
{
	while(1)
	{
		FunctionBlockPtr pBlock;
		boost::unique_lock<boost::mutex> guard(m_CritSec);
		bool bAvailable = m_DataBlockList.size() > 0;
		if (bAvailable)
		{
			pBlock = m_DataBlockList.front();
			m_DataBlockList.pop_front();
		}
		else
		{
			LogMsg("Provider busy, wait...\n");
		}
		if (!pBlock)
		{
			if (m_bStopThread || m_bFinishPendingAndExit)
			{
				break;
			}
			m_hInsertedEvent.wait(guard);
			continue;
		}
		guard.unlock();
	
		if(pBlock)
		{
			if (!m_bStopThread)
			{
				pBlock->Lock();
				CBlockProcessor::GetInstance()->DoWork(pBlock);
				pBlock->Unlock();
			}
			bool bContinue = OnBlockProcessed(pBlock);
			if(!bContinue)
			{
				break;
			}
		}
	}
    CBlockProcessor::FreeInstance();
}


void CDataQueue::AddBlockToProcess(FunctionBlockPtr pFunctionBlock)
{
	boost::unique_lock<boost::mutex> guard(m_CritSec);
	while (m_DataBlockList.size() >= MAX_SIZE_QUEUE)
	{
		LogMsg("Processor busy, wait...\n");
		guard.unlock();
		boost::this_thread::sleep_for(boost::chrono::milliseconds(100));
		guard.lock();
	}

	m_DataBlockList.push_back(pFunctionBlock);
	m_hInsertedEvent.notify_one();
}

bool CDataQueue::OnBlockProcessed(FunctionBlockPtr pFunctionBlock)
{
	LogMsg("OnBlockProcessed\n");
	return true;
}

//////////////////////////////////////////////////////////////////////////

void CFunctionBlock::Process(ULONG ulThreadIndex)
{
	//do main processing here. Pay attention to ulThreadIndex
	//ulThreadIndex can be 0 to m_ulThreadCount - 1
	LogMsg("CFunctionBlock::Process, thread %d\n", ulThreadIndex);
	//Sleep(100);
}

CFunctionBlock::CFunctionBlock(const BYTE* pbInputData, DWORD dwDataSize,
							   DWORD dwOverlapSize, DWORD dwThreadCount)
{
	m_pbInputData = pbInputData;
	m_dwTotalDataSize = dwDataSize;
	m_dwOverlapSize = dwOverlapSize;
	m_ulThreadCount = dwThreadCount;
}

CFunctionBlock::~CFunctionBlock()
{
	if(m_pbInputData)
	{
		delete[] m_pbInputData;
		m_pbInputData = NULL;
	}
}

void CFunctionBlock::Lock()
{
	m_CritSec.lock();
}

void CFunctionBlock::Unlock()
{
	m_CritSec.unlock();
}

void LogMsg(const char* szFormat, ...)
{
#ifdef _DEBUG
	va_list arglist;
	va_start(arglist, szFormat);

	char szBuffer[1024];
	vsnprintf(szBuffer, SizeOfArray(szBuffer), szFormat, arglist);
#ifdef _WIN32
	OutputDebugStringA(szBuffer);
#endif
	va_end(arglist);
#endif // _DEBUG
}

