#pragma once
#include "BEQueue.h"

class CBEFileQueue : public CBEQueue
{
public:
	CBEFileQueue(const char* szFilePath, SSearchParams* pSP);
	virtual ~CBEFileQueue();

	bool OnInitSource() override;
	void OnCleanupSource() override;
	FunctionBlockPtr ReadNextBlock() override;

private:
	std::string m_strFilePath;
	HANDLE m_hFile;
};
