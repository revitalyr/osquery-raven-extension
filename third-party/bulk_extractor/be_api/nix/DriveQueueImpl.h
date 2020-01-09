#pragma once
#include "BEQueue.h"

class CBEDriveQueue : public CBEQueue
{
public:
	CBEDriveQueue(const char* szDrive, SSearchParams* pSP);
	virtual ~CBEDriveQueue();

	bool OnInitSource() override;
	void OnCleanupSource() override;
	FunctionBlockPtr ReadNextBlock() override;

private:
	int m_hDrive;
    std::string m_path;
};

