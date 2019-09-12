#include "stdafx.h"

#include <osquery/sdk.h>
#include <osquery/system.h>

#include <boost/dll/import.hpp>
#include <boost/dll/runtime_symbol_info.hpp>
#include <boost/function.hpp>
#include <boost/thread.hpp>
#include <boost/process.hpp>

#include "memlightgrep.h"
#include "res_extract.h"
#include "ram_dump.h"
#include "guards.h"
#include "bin_obj.h"

#include "LightGrep.h"

#ifdef __linux__
RAVEN_INC_BIN_RES(lightgrep_wrapper, "../lightgrep-wrapper/liblightgrep_wrapper.so");
#endif

using namespace osquery;

TableColumns LightgrepMem::columns() const {
	return {
		std::make_tuple("offset", UNSIGNED_BIGINT_TYPE, ColumnOptions::DEFAULT),
		std::make_tuple("keyword", TEXT_TYPE, ColumnOptions::DEFAULT),
		std::make_tuple("context", TEXT_TYPE, ColumnOptions::DEFAULT),
	};
}

QueryData LightgrepMem::generate(QueryContext& request) {
	QueryData	res;
	auto const&	constraints{ request.constraints["keyword"] };

	if (!constraints.exists()) {
		LOG(ERROR) << "there are no any text to search";
		return res;
	}

	boost::system::error_code ec;
	FilePath tmp_path = fs::temp_directory_path(ec);
	if (ec) {
		LOG(ERROR) << "temp_directory_path() failed with error: " << ec.message();
		return res;
	}
#if defined(_WIN32)
	// unpack winpmem.sys
	bool isWindows64bit = false;
	getWindowsBit(isWindows64bit);

	std::string pmem_name = "winpmem.sys";
	std::string pmem_res = isWindows64bit ? "winpmem_x64_sys": "winpmem_x86_sys";
	FilePath pmem_path = tmp_path / pmem_name;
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
#else
    //
    std::string avml_name = "avml";
    FilePath avml_path = tmp_path / avml_name;
    if (!extract_lib(avml_path, avml_name)) {
        LOG(ERROR) << "cannot extract avml from binary resources";
        return res;
    }
    destroy_guard avml_clean([&avml_path]() {
		boost::system::error_code ec;
		fs::permissions(avml_path, fs::perms::add_perms | fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, ec);
		fs::remove(avml_path, ec);
    });
    int r = boost::process::system(avml_path, "mem.raw");
    if (r) {
        LOG(ERROR) << "avml reported error " << r << " during memory dump";
        return res;
    }
    LOG(ERROR) << "dump created: " << avml_path;
#endif
	finder::Patterns	patterns;

	for (auto const& constraint : constraints.getAll(EQUALS)) {
		patterns.emplace_back(finder::PatternDef { constraint, finder::PatternKind::GREP, finder::CaseSensitive::Yes });
	}

	assert(patterns.size() == 1);

	using				Creator = boost::function<finder::LightGrepPtr()>;
	FilePath			bin_path{ tmp_path / "lightgrep_wrapper" };

	static boost::once_flag once = BOOST_ONCE_INIT;
	boost::call_once(once, [bin_path]() {
		if (!extract_lib(bin_path, "lightgrep_wrapper")) {
			LOG(ERROR) << "cannot unpack lightgrep_wrapper";
		}
	});

	Creator				creator{ boost::dll::import_alias<finder::LightGrepPtr()>(bin_path, "create_instance") };
	auto				lightgrep{ creator() };
	AnsiStringArray		default_encodings{ "UTF-8" };
	LG_ProgramOptions	prog_opts{ static_cast<char>(finder::Automaton::NFA) };

	if (auto err = lightgrep->setup(patterns, default_encodings, prog_opts)) {
		LOG(ERROR) << "lightgrep->setup failed: '" << lightgrep->to_string(err) << "'";
		return res;
	}

	struct LGCB : public finder::Callback {
		UINT64		_start = 0;
		QueryData &	_res;
		finder::Patterns& _patterns;

					LGCB(QueryData &res, finder::Patterns &patterns) : _res {res}, _patterns {patterns} {}
		void		operator()(finder::MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) override 
								{
									Row	r;
									r["offset"] = UNSIGNED_BIGINT(_start + start);
									r["keyword"] = _patterns.at(keyword_index)._pattern;
									r["context"] = AnsiString{ region.begin() + start, region.begin() + end };
									_res.push_back(r);
								}
		}			cb{ res, patterns };
	auto			ram_callback = [&lightgrep, &cb] (unsigned long long start, void* data, DWORD bytes) -> bool 
								{
									cb._start = start;
									if (auto err = lightgrep->search(finder::MemoryRegion((char*)data, (char*)data + bytes), 0, cb)) {
										LOG(ERROR) << lightgrep->to_string(err);
									}

									return true; // continue
								};

#if defined(_WIN32)
#ifdef DUMP_PROCESS
	if (!DumpProcessToCallback("memkeeper.exe", ram_callback)) {
		LOG(ERROR) <<  "can't dump memory on live system!";
		return res;
	}
#else
	if (!DumpMemoryToCallback(ram_callback)) {
		LOG(ERROR) << "can't dump memory on live system!";
		return res;
	}
#endif
#endif
	return res;
}
