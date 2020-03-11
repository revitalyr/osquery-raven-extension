#include <boost/process.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <iostream>
#include <ostream>
#include <iomanip>

#include <base_types.h>
#include <res_extract.h>
#include <ram_dump.h>
#include <guards.h>
#include <bin_obj.h>
#include <RavenUtils.h>
#include <LightGrep.h>

using boost::system::error_code;

#if defined(__linux__) || defined(__APPLE__)
char icudt64_dat[] = { 0, 0, 0, 0};

#include "bin_obj.h"

#ifdef __linux__
RAVEN_INC_BIN_RES(avml, "../../raven-extension/bins/avml");
#elif __APPLE__
RAVEN_INC_BIN_RES(MacPmem_kext_zip, "../../raven-extension/bins/MacPmem.kext.zip");
#endif
	bool res_to_file(std::string const& res_name, std::function<bool(void* buf, size_t size)> store_func)
	{
		bool res = false;
#define RAVEN_LOAD_RES(name) if (res_name == STR(name)) res = store_func(name ## _ptr, name ## _size)
#ifdef __linux__
		RAVEN_LOAD_RES(avml);
#elif __APPLE__
		RAVEN_LOAD_RES(MacPmem_kext_zip);
#endif
        return res;
	}
#endif

AnsiString strdump(char const* p, size_t size) {
	using namespace		std;
	std::ostringstream	result;

	result << hex << setfill('0');

	for (size_t address = 0; address < size; ++address) {
		size_t	nread;
		char	dot{ '.' };

		vector<uint8_t> buf(size);

		for (nread = 0; nread < buf.size() && ((nread + address) < size); ++nread)
			buf[nread] = p[nread + address];
		if (nread == 0) break;

		// Show the hex codes
		for (size_t i = 0; i < buf.size(); ++i) {
			if (i % 8 == 0) result << ' ';
			if (i < nread)
				result << ' ' << setw(2) << static_cast<unsigned>(buf[i]);
			else
				result << "   ";
		}

		result << "  ";
		for (size_t i = 0; i < nread; i++) {
			result << static_cast<char>(isgraph(buf[i]) ? buf[i] : dot);
		}

		address += buf.size();
	}

	return result.str();
}

void cleanup()
{
#if defined(_WIN32) || defined(__APPLE__)
	UninstallDriver();
#endif
	clean_extracted_libs();
}

#ifdef _WIN32
namespace {
	BOOL CtrlHandler(DWORD fdwCtrlType) {
		cleanup();
		return TRUE;
	}
}
#endif

int main(int argc, char* argv[])
{
#ifdef _WIN32
	SetConsoleCtrlHandler((PHANDLER_ROUTINE)CtrlHandler, TRUE);
#endif
	atexit(&cleanup);
	google::InitGoogleLogging(argv[0]);

	if (argc < 2) {
        std::cout << "Argument required: file with patterns";
        std::cout << "/context N - dump N bytes context around the hit";
		return 0;
	}

	finder::Automaton		automaton = finder::Automaton::NFA;
	finder::Patterns		patterns;
	AnsiStringArray			encodings{ "UTF-8", "UTF-16LE" };
	finder::LightGrepPtr	lg(finder::create());
	int						context_bytes = 0;

    auto remove_cr{ [] (std::string &s) {
        if(boost::algorithm::ends_with(s, "\r"))
            s.resize(s.length() - 1);
    }};

	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "/context") == 0 && i + 1 < argc) {
			context_bytes = std::atoi(argv[i + 1]);
			i++;
		}
		std::ifstream infile(argv[i], std::ios_base::binary);
		std::string line;
		while (std::getline(infile, line)) {
            remove_cr(line);
			patterns.emplace_back(finder::PatternDef{ line, encodings, finder::PatternKind::GREP, finder::CaseSensitive::Yes });
            //std::cout << strdump(line.c_str(), line.length()) << std::endl;
		}
	}
	if (patterns.size() == 0) {
		LOG(ERROR) << "nothing to search, provide some patterns.";
		return 1;
	}
    std::cout << patterns.size() << " pattern" << (patterns.size() > 1 ? 's' : '\0') << std::endl;
    std::cout << "display context bytes: " << context_bytes << std::endl;
	if (!lg) {
		LOG(ERROR) << "could not create lightgrep instance";
	}
	if (auto err = lg->setup(patterns, automaton)) {
		LOG(ERROR) << *err;
		return 2;
	}

	error_code ec;
	FilePath path;
	FilePath tmp_path = fs::temp_directory_path(ec);

	if (ec) {
		LOG(ERROR) << "temp_directory_path() failed with error: " << ec.message();
		return -1;
	}

	// install (and load) pmem

#if defined(_WIN32)
	// make sure to do a clean installation
	UninstallDriver();

	// unpack winpmem.sys
	std::string pmem_name = "winpmem.sys";
	std::string pmem_res_arr[] = { "att_winpmem_x64_sys", "winpmem_x64_sys" };
	bool loaded = false;
	path = tmp_path / pmem_name;
	for (auto& pmem_res : pmem_res_arr) {
		fs::remove(path, ec);
		if (!extract_lib(path, pmem_res)) {
			LOG(ERROR) << "cannot extract winpmem from resource";
			return -2;
		}

		loaded = InstallDriver(path);
		if (loaded) {
			break;
		}
		else {
			LOG(ERROR) << pmem_res << " not loaded, trying next one";
		}
	}
	if (!loaded) {
		LOG(ERROR) << "cannot install driver";
		return -3;
	}
	LOG(INFO) << "winpmem driver successfully installed and started";
#elif defined(__linux__)
    // unpack avml
    std::string avml_name = "avml";
    path = tmp_path / avml_name;
    if (!extract_lib(path, avml_name)) {
        LOG(ERROR) << "cannot extract avml from binary resources";
		return -2;
    }
#elif defined(__APPLE__)
    std::string pmem_name = "MacPmem.kext.zip";
    path = tmp_path / pmem_name;
    if (!fs::exists(path, ec)) {
        if (!extract_lib(path, "MacPmem_kext_zip")) {
            LOG(ERROR) << "cannot extract MacPmem from resource";
            return -2;
        }
    }
    if (!InstallDriver(path)) {
        LOG(ERROR) << "cannot install kernel extension";
        return -3;
    }
#endif

	destroy_guard unloader([&path] {
		LOG(INFO) << "winpmem shutdown";
#if defined(_WIN32) || defined(__APPLE__)
		UninstallDriver();
#endif
		error_code ec;
		fs::permissions(path, fs::perms::add_perms | fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, ec);
		fs::remove(path, ec);
	});

	// search

	struct LGCB : public finder::Callback {
		UINT64			  _start = 0;
		ErrorInfo::Ptr	  _err;
		size_t			  _encodings_cnt;
		finder::Patterns& _patterns;
		int				  _context_bytes;

		LGCB(finder::Patterns& patterns, size_t encodings_cnt, int context_bytes)
			: _patterns{ patterns }
			, _encodings_cnt{ encodings_cnt }
			, _context_bytes(context_bytes)
		{}

		void operator()(finder::MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) override {
			using namespace finder;
			PatternDef const& pat_def{ _patterns.at(keyword_index / _encodings_cnt) };

            std::cout
                << "0x" << std::setw(16) << std::hex << std::setfill('0') << _start + start
                << " " << std::setfill(' ')
                << std::setw(8) << pat_def._encodings[keyword_index % _encodings_cnt]
                << " "
                << std::setw(2) << std::dec << keyword_index / _encodings_cnt + 1
                << " "
                << pat_def._pattern;

#if defined (__linux__) || defined(__APPLE__)
            auto set_color= [](bool reset) -> std::string {
                if (reset) return "\033[0;m";
                return "\033[1;32m";
			};
#elif defined(_WIN32)
			auto set_color = [](bool reset) -> std::string {
				auto k = reset
					? FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE
					: FOREGROUND_GREEN | FOREGROUND_INTENSITY;
				SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), k);
				return "";
			};
#else
			auto set_color = [](bool reset) -> std::string {
				return "";
			};
#endif

            if (_context_bytes) {
                auto region_size = region.end() - region.begin();
                auto ctxb = (start > _context_bytes) ? start - _context_bytes : 0;
                auto ctxl = (end-ctxb) + _context_bytes;
                if (ctxb + ctxl > region_size)
                    ctxl = region_size - ctxb;
                std::cout << std::hex << std::setfill('0');
                auto pb = reinterpret_cast<unsigned char const*>(region.begin());
                for (auto i = ctxb; i < ctxb + ctxl; i++) {
                    if ((i-ctxb) % 8 == 0)
                        std::cout << ' ';
					std::cout << " ";
					bool color = (i >= start && i < end);
					if (color) set_color(false);
					std::cout << std::hex << std::uppercase << std::setw(2) << static_cast<unsigned>(pb[i]);
					if (color) set_color(true);
                }
                std::cout << "   " << std::dec;
                for (auto i = ctxb; i < ctxb + ctxl; i++) {
					bool color = (i >= start && i < end);
					if (color) set_color(false);
			        std::cout << static_cast<char>(isgraph(pb[i]) ? pb[i] : '.');
					if (color) set_color(true);
                }
            }
            std::endl(std::cout);
		}
	} lightgrep_callback{ patterns, encodings.size(), context_bytes };

	auto ram_callback = [&lg, &lightgrep_callback](unsigned long long start, void* data, DWORD bytes) -> bool {
		lightgrep_callback._start = start;

		if ((lightgrep_callback._err = lg->search(finder::MemoryRegion(static_cast<char*>(data), static_cast<char*>(data) + bytes), 0, lightgrep_callback))) {
			LOG(ERROR) << (*lightgrep_callback._err);
			return false;
		}

		return true; // continue
	};
#if defined(_WIN32)
#ifndef DUMP_PROCESS
	LOG(ERROR) << "Live memory dump!";
	if (!DumpMemoryToCallback(ram_callback)) {
		LOG(ERROR) << "Can't dump memory on live system!";
		return -4;
	}
#else
	if (!DumpProcessToCallback(DUMP_PROCESS, ram_callback)) {
		LOG(ERROR) << "Can't dump memory process " DUMP_PROCESS;
		return -4;
	}
#endif
#elif defined(__APPLE__)
#ifndef DUMP_PROCESS
	if (!DumpMemoryToCallback(ram_callback)) {
		LOG(ERROR) << "can't dump memory on live system!";
		return -4;
	}
#else
	if (!DumpProcessToCallback(DUMP_PROCESS, ram_callback)) {
		LOG(ERROR) << "can't dump memory process " DUMP_PROCESS;
		return -4;
	}
#endif
#elif defined (__linux__)
#ifndef DUMP_PROCESS
    FilePath input_file = "/tmp/mem.raw";
	int r = boost::process::system(path, input_file);
	if (r) {
		LOG(ERROR) << "avml reported error " << r << " during memory dump";
		return -4;
	}
	LOG(INFO) << "dump created: " << input_file;

    if (!DumpFileToCallback(input_file, ram_callback)) {
		LOG(ERROR) << "DumpFileToCallback() failed";
        return -4;
    }

    if (lightgrep_callback._err) {
		LOG(ERROR) << *lightgrep_callback._err;
		return -4;
	}
    // TODO: remove dump?
#else
    if (!DumpProcessToCallback(DUMP_PROCESS, ram_callback)) {
        LOG(ERROR) << "can't dump memory process " DUMP_PROCESS;
        return -4;
    }
#endif
#endif

	return 0;
}
