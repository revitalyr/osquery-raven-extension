#include <sys/ioctl.h>
#include <linux/fs.h>

#include "Utils.h"

#ifdef RAVEN_STANDALONE

library_loader ExtractSharedLib(std::string const& fn)
{
    library_loader res;
#pragma message "TODO"
	return res;
}

#endif // RAVEN_STANDALONE

UINT64 get_disk_size(int hDrive)
{
    uint64_t size = 0;
    if (ioctl(hDrive, BLKGETSIZE64, &size) == -1) {
        return 0;
    }
    return size;
}

