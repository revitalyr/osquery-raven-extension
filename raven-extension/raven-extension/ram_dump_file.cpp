#include "stdafx.h"
#include "base_types.h"
#include "guards.h"
#include "ram_dump.h"

auto const READ_BUF_SIZE = 32 * 1024 * 1024;

bool DumpFileToCallback(FilePath const& fn, memcb_t const& cb)
{
	int f = open(fn.string().c_str(), O_RDONLY);
	if (f == -1) {
		LOG(ERROR) << "open(" << fn << ") failed with error: " << errno;
		return false;
	}
	destroy_guard f_close([&f] {
		close(f);
	});

	auto bytes = 0;
	unsigned long long readed = 0;
	std::vector<char> buf(READ_BUF_SIZE);
	while ((bytes = read(f, buf.data(), buf.size())) != -1 && bytes > 0) {
		if (!cb(readed, buf.data(), bytes)) {
			LOG(ERROR) << "callback interrupt cycle while reading";
			return false;
		}
		readed += bytes;
	}
	if (bytes == -1) {
		LOG(ERROR) << "read() failed with error: " << errno;
		return false;
	}
	return true;
}
