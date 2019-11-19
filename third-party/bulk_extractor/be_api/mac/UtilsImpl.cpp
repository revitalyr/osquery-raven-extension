#include <fcntl.h>
#include <sys/disk.h>
#include <boost/thread.hpp>

#include "Utils.h"
#include "BEQueue.h"

#ifdef RAVEN_STANDALONE

library_loader ExtractSharedLib(std::string const& fn)
{
    library_loader res;
	return res;
}

#endif // RAVEN_STANDALONE

UINT64 get_disk_size(int hDrive)
{
    uint64_t size = 0;
    int devBlkSize = 0;
    long long devBlkCnt = 0;

    if (ioctl(hDrive, DKIOCGETBLOCKSIZE, &devBlkSize) < 0) {
        return 0;
    }
    if (ioctl(hDrive, DKIOCGETBLOCKCOUNT, &devBlkCnt) < 0) {
        return 0;
    }

    size = (UINT64) devBlkSize * devBlkCnt;

    return size;
}

