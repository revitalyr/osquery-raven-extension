#pragma once

#include "FindFileFromOffset.h"

IFindFileFromOffsetPtr AllocFileFromOffsetTSK(std::string const& drive);

std::string GetTSKFsType(IFindFileFromOffsetPtr tsk);
