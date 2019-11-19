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
	char m_chDriveLetter;
	HANDLE m_hDrive;
};

