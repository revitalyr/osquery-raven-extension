#include "stdafx.h"

#include <assert.h>
#include <memory>

#include "FindFileFromOffset.h"
#include "FindFileFromOffsetTSK.h"

#include <tsk/libtsk.h>
#include "helpers.h"

FindFileFromOffset::FindFileFromOffset(std::string const& fs, std::string const& drive)
{
	_impl = AllocFileFromOffsetTSK(drive);
}

FindFileFromOffset::~FindFileFromOffset()
{
}

FindFileFromOffset::operator bool()
{
	return _impl && *_impl;
}

void FindFileFromOffset::Search(UpdateFunc updateFunc, CancelFunc cancelFunc)
{
	_impl->Search(updateFunc, cancelFunc);
}

std::string FindFileFromOffset::GetFSType(std::string const& drive)
{
	IFindFileFromOffsetPtr ptr = AllocFileFromOffsetTSK(drive);
	if (ptr && *ptr) {
		return GetTSKFsType(ptr);
	}
#if 0
	else {
		if (auto err = tsk_error_get())
			log_error("tsk_error: %s", err);
	}
#endif
	return ""; // NOTSUPPORTED
}
