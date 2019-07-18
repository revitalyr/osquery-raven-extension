#include "stdafx.h"

#include <osquery/sdk.h>
#include <osquery/system.h>

#include "memlightgrep.h"
#include "res_extract.h"
#include "ram_dump.h"
#include "guards.h"

using namespace osquery;

TableColumns RavenMemLightgrep::columns() const {
	return {
		std::make_tuple("offset", UNSIGNED_BIGINT_TYPE, ColumnOptions::DEFAULT),
		std::make_tuple("matched", TEXT_TYPE, ColumnOptions::DEFAULT),
		std::make_tuple("index", INTEGER_TYPE, ColumnOptions::DEFAULT),
		std::make_tuple("matched_text", TEXT_TYPE, ColumnOptions::DEFAULT),
		std::make_tuple("context", TEXT_TYPE, ColumnOptions::DEFAULT),
	};
}

QueryData RavenMemLightgrep::generate(QueryContext& request) {
	QueryData res;
	Row r;
	static_cast<void>(request);

	// unpack winpmem.sys
	boost::system::error_code ec;
	FilePath pmem_path = fs::temp_directory_path(ec);
	if (ec) {
		LOG(ERROR) << "temp_directory_path() failed with error: " << ec.message();
		return res;
	}
#if defined(_WIN32)
	bool isWindows64bit = false;
	getWindowsBit(isWindows64bit);

	std::string pmem_name = "winpmem.sys";
	std::string pmem_res = isWindows64bit ? "winpmem_x64_sys": "winpmem_x86_sys";
#endif
	pmem_path /= pmem_name;
	if (!fs::exists(pmem_path, ec)) {
		if (!extract_lib(pmem_path, pmem_res)) {
			LOG(ERROR) << "cannot extract winpmem from resource";
			return res;
		}
	}
	destroy_guard pmem_clean([&pmem_path]() {
		boost::system::error_code ec;
		fs::permissions(pmem_path, fs::perms::add_perms | fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, ec);
		fs::remove(pmem_path, ec);
	});
	if (!InstallDriver(pmem_path)) {
		LOG(ERROR) << "cannot install driver";
		return res;
	}
	destroy_guard winpmem_uninstall([]() {
		UninstallDriver();
	});
	FilePath ram_path(fs::temp_directory_path() / "ram.raw");

	UINT64 total_bytes = 0;
	auto ram_callback = [&total_bytes] (char* mem_data, DWORD mem_bytes) -> bool {
		//LOG(ERROR) << std::hex << (void*)mem_data << ", " << mem_bytes;
		total_bytes += mem_bytes;
		return true; // continue
	};

	if (!DumpMemoryToCallback(ram_callback)) {
		LOG(ERROR) <<  "can't dump memory on live system!";
		return res;
	}

	r["offset"] = UNSIGNED_BIGINT(total_bytes);
	r["matched"] = "test";

	return { r };
}
