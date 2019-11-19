#include "stdafx.h"
#include "BEQueue.h"
#include "be_api.h"
#include "Utils.h"

#if defined(_WIN64)
#include <intrin.h>
#pragma intrinsic (_InterlockedExchangeAdd64)
#endif

CBEQueue::CBEQueue(SSearchParams* pSP)
	: m_SP(*pSP)
{
	m_bStop = false;
	m_llTotalLength = 0;
	m_llProcessedData = 0;
	m_dwOverlapSize = pSP->iOverlap;
	m_dwWindowSize = pSP->iWindowSize;

	if (m_dwWindowSize == 0)
	{
		m_dwWindowSize = 16 * 1024 * 1024;
	}

#if defined(_WIN32) && !defined(_WIN64)
	InitializeCriticalSection(&m_cs);
#endif
}

CBEQueue::~CBEQueue()
{
#if defined(_WIN32) && !defined(_WIN64)
	DeleteCriticalSection(&m_cs);
#endif
}

bool CBEQueue::OnBlockProcessed(FunctionBlockPtr pFunctionBlock)
{
	CFunctionBE* pFBE = (CFunctionBE*)pFunctionBlock.get();
	std::list<CFunctionBE::CBEResult> vecResults = pFBE->GetResults();
	for(auto& i : vecResults)
	{
		SSearchResults sRes;
		sRes.pUser = m_SP.pUser;
		sRes.enCommand = BECMD_DATA;
		sRes.name = i.m_name.c_str();
		sRes.pos = i.m_pos.c_str();
		sRes.hit_index = i.m_hit_index;
		sRes.feature = &i.m_feature[0];
		sRes.feature_len = i.m_feature.size();
		sRes.context = &i.m_context[0];
		sRes.contextLen = (unsigned long)i.m_context.size();
		sRes.arg = i.m_arg;
		
		int iCancel = m_SP.fnCallback(&sRes);
		if(iCancel)
		{
			return false;
		}
	}

	//report the progress
	SSearchResults sProgress;
	memset(&sProgress, 0, sizeof(sProgress));

	DWORD dwBytesProcessed = (GetTotalBlockSize() == pFunctionBlock->GetDataSize())
		? GetTotalBlockSizeWithoutOverlap()
		: pFunctionBlock->GetDataSize();

#if defined(_WIN64)
	_InterlockedExchangeAdd64(&m_llProcessedData, dwBytesProcessed);
#elif defined (_WIN32)
	EnterCriticalSection(&m_cs);
	m_llProcessedData = dwBytesProcessed;
	LeaveCriticalSection(&m_cs);
#else
    __sync_fetch_and_add(&m_llProcessedData, dwBytesProcessed);
#endif

	sProgress.pUser = m_SP.pUser;
	sProgress.feature_len = m_llProcessedData;
	sProgress.enCommand = BECMD_PROGRESS;
	int iCancel = m_SP.fnCallback(&sProgress);

	return iCancel ? false : true;
}

bool CBEQueue::Start()
{
	if(!CFunctionBE::LoadBulkExtractor(m_vecSearchPatterns, m_SP))
		return false;

	if(!OnInitSource())
		return false;

	StartDataQueue();
	m_Thread = boost::thread(&CBEQueue::ThreadRoutine, this);
	return true;
}

bool CBEQueue::Stop()
{
	StopDataQueue(false);
	m_bStop = true;
	m_Thread.join();
	OnCleanupSource();
	CFunctionBE::UnloadBulkExtractor();
	return true;
}


bool CBEQueue::AddSearchPattern(const char* szPattern)
{
	m_vecSearchPatterns.push_back(std::string(szPattern));
	return true;
}

DWORD CBEQueue::GetTotalBlockSize() const
{
	return (boost::thread::hardware_concurrency() * m_dwWindowSize + m_dwOverlapSize);
}

DWORD CBEQueue::GetTotalBlockSizeWithoutOverlap() const
{
	return (boost::thread::hardware_concurrency() * m_dwWindowSize);
}

void CBEQueue::ThreadRoutine()
{
	OnStart();
	while(!m_bStop)
	{
		FunctionBlockPtr pBlock = NULL;
		if(!(pBlock = ReadNextBlock()))
		{
			StopDataQueue(true);
			break;
		}

		AddBlockToProcess(pBlock);
	}
	OnFinish();
}

void CBEQueue::OnStart()
{
	SSearchResults sRes;
	memset(&sRes, 0, sizeof(sRes));
	sRes.pUser = m_SP.pUser;
	sRes.enCommand = BECMD_START;
	sRes.feature_len = m_llTotalLength;
	m_llProcessedData = 0;
	m_SP.fnCallback(&sRes);
}

void CBEQueue::OnFinish()
{
	SSearchResults sRes;
	memset(&sRes, 0, sizeof(sRes));
	sRes.pUser = m_SP.pUser;
	sRes.enCommand = BECMD_STOP;
	m_SP.fnCallback(&sRes);
}
