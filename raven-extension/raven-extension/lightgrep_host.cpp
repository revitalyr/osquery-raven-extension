#define _LARGEFILE64_SOURCE
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#if defined(__linux__)
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/vfs.h>
#include <linux/fs.h>
#elif defined(__APPLE__)
#include <sys/disk.h>
#endif

#include "lightgrep_host.h"
#include "ram_dump.h"
#include "beresults.h"
#include "be_api.h"
#include "FindFileFromOffsetTSK.h"
#include "guards.h"
#include "res_extract.h"

#ifdef _WIN32
#include <WinSock2.h>
#endif

#include <boost/algorithm/string/predicate.hpp>
#include <boost/locale.hpp>

#include <osquery/sql/dynamic_table_row.h>
#include <osquery/core/sql/table_row.h>

using namespace osquery;

#define	LOG_ERROR(msg)	(LOG(ERROR) << msg);

TableColumns LightgrepHost::columns() const {
	return {
		std::make_tuple(FLD_FILE,		TEXT_TYPE,	ColumnOptions::DEFAULT | ColumnOptions::REQUIRED),
		std::make_tuple(FLD_KEYWORD,	TEXT_TYPE,	ColumnOptions::DEFAULT | ColumnOptions::REQUIRED),
		std::make_tuple(FLD_OFFSET,		TEXT_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_CONTEXT,	TEXT_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_FILENAME,	TEXT_TYPE,	ColumnOptions::DEFAULT), // or ADDITIONAL?
		std::make_tuple(FLD_HITS,		INTEGER_TYPE,ColumnOptions::ADDITIONAL),
	};
}

INT64 str2ll(std::string const& str)
{
	std::string strNumber = str.substr(0, str.find_first_not_of("0123456789"));
	try {
		return std::stoll(strNumber);
	}
	catch (const std::invalid_argument & ia) {
		LOG(ERROR) << "can't convert " << str << " to number: " << ia.what();
	}
	return 0;
}

int BECallback(SSearchResults* res)
{
	BEResults* beRes = (BEResults*)res->pUser;
	boost::lock_guard<boost::mutex> lock(beRes->mtx);
	switch (res->enCommand)
	{
	case BECMD_PROGRESS:
	{
		if (res->feature_len > beRes->bytesProcessed) {
			beRes->bytesProcessed = res->feature_len;
		}
	}
	break;
	case BECMD_START:
	{
		// res->feature_len have total data length
	}
	break;
	case BECMD_DATA:
	{
		INT64 pos = str2ll(res->pos);
		if (pos > beRes->bytesProcessed) {
			beRes->bytesProcessed = pos;
		}
		assert(pos);

		std::vector<char> feature(res->feature, res->feature + res->feature_len);
		std::vector<char> context(res->context, res->context + res->contextLen);
		beRes->insert(pos, res->pos, res->hit_index, feature, context);
	}
	break;
	case BECMD_STOP:
	{
		beRes->bSearchDone = true;
	}
	break;
	default:
		break;
	}
	return 0;
}

#ifdef _WIN32
bool get_file_size(FilePath const& file, PULARGE_INTEGER fileSize)
{
	try {
		fileSize->QuadPart = boost::filesystem::file_size(file);
		return true;
	}
	catch (std::exception & e) {
		LOG(ERROR) << "file_size(" << file << "): " << e.what();
	}
	return false;
}

bool get_disk_size(FilePath const& disk, PULARGE_INTEGER diskSize)
{
	boost::system::error_code ec;
	FilePath disk_path(disk);
	disk_path += ":\\";

	fs::space_info si = fs::space(disk_path, ec);
	if (ec) {
		return false;
	}

	diskSize->QuadPart = si.capacity;
	return true;
}
#else
bool get_file_size(FilePath const& file, PULARGE_INTEGER fileSize)
{
    int fd = open(file.c_str(), O_RDONLY);
    if (fd == -1) {
		return false;
	}
    destroy_guard fd_close([&fd](){
        close(fd);
    });

    struct stat st = {0};
    if(fstat(fd, &st)) {
        return false;
    }
    if (S_ISREG(st.st_mode)) {
        // regular file
        fileSize->QuadPart = st.st_size;
        return true;
    }

#if defined(__linux__)
	uint64_t size = 0;
	if (ioctl(fd, BLKGETSIZE64, &size) == -1) {
		return false;
	}
	fileSize->QuadPart = size;
#else
	uint64_t size = 0;
	int devBlkSize = 0;
	long long devBlkCnt = 0;

	if (ioctl(fd, DKIOCGETBLOCKSIZE, &devBlkSize) < 0) {
		return false;
	}
	if (ioctl(fd, DKIOCGETBLOCKCOUNT, &devBlkCnt) < 0) {
		return false;
	}

	size = (UINT64)devBlkSize * devBlkCnt;

	fileSize->QuadPart = size;
#endif
    return true;
}

bool get_disk_size(FilePath const& disk, PULARGE_INTEGER diskSize)
{
    return get_file_size(disk, diskSize);
}

#endif

std::string to_string(std::vector<char> const& v)
{
	std::stringstream s;
	for (unsigned char i : v) {
		if (std::isprint(i)) {
			s << i;
		}
		else {
			s << "\\x" << std::hex << i;
		}
	}
	return s.str();
}

#if defined (__linux__) || defined (__APPLE__)
#include <sys/stat.h>
#include <langinfo.h>
#else
#define _CRT_NONSTDC_NO_WARNINGS
#define	CODESET	0
#define nl_langinfo(x)  " ## x ## "
#endif

namespace string_utils {
	WideString to_unicode(const AnsiString& str_) {
		return boost::locale::conv::utf_to_utf<wchar_t>(str_);
	}

	AnsiString from_unicode(const WideString& wstr_) {
		return boost::locale::conv::utf_to_utf<char>(wstr_);
	}

	std::locale get_system_locale() {
		static boost::locale::generator g;
		static std::locale loc;
		static boost::once_flag once = BOOST_ONCE_INIT;
		boost::call_once(once, [&]() {
			g.locale_cache_enabled(true);

			if (!boost::iequals(nl_langinfo(CODESET), "US-ASCII")) //ASCII-7 is subset of UTF-8
				loc = g(boost::locale::util::get_system_locale());
		});
		return loc;
	}

	// return utf8 string
	AnsiString loc_to_utf8(const AnsiString& localeStr) {
		std::locale	loc = get_system_locale();
		return (std::has_facet<boost::locale::info>(loc) ? boost::locale::conv::to_utf<char>(localeStr, loc) : localeStr);
	}

	// return locale string
	AnsiString utf8_to_loc(const AnsiString& utf8Str) {
		std::locale	loc = get_system_locale();
		return (std::has_facet<boost::locale::info>(loc) ? boost::locale::conv::from_utf<char>(utf8Str, loc) : utf8Str);
	}

	AnsiString utf16_to_loc(const WideString& utf16Str) {
		return utf8_to_loc(from_unicode(utf16Str));
	}

}

osquery::Status LightgrepHost::setUp() {
    boost::system::error_code ec;
#ifdef __linux__
    FilePath lg_path = "/tmp/libbulkextractor64.so";
#elif defined(__APPLE__)
    FilePath lg_path = "/tmp/libbulkextractor64.dylib";
#elif defined(_WIN32)
	FilePath lg_path = "libbulkextractor64.dll";
#endif
// 	if (!extract_lib(lg_path, "libbulkextractor64")) {
//         LOG(ERROR) << "cannot extract libbulkextractor64 from binary resources";
//     }
    return Status();
}

TableRows LightgrepHost::generate(QueryContext& request) {
	TableRows res;
	try {
		auto const& patterns{ request.constraints[FLD_KEYWORD] };
		FilePath	fld_file;

		finder::LightGrepPtr lg(finder::create());

		if (!lg) {
			LOG_ERROR("can't load lightgrep instance");
			return res;
		}

		if (!patterns.exists()) {
			LOG_ERROR("there are no any text to search");
			return res;
		}

		for (auto const& constraint : request.constraints[FLD_FILE].getAll(EQUALS)) {
			fld_file = constraint;
		}

		BEResults beResults;
		boost::system::error_code ec;
		fs::remove("beres.db", ec);

		if (!beResults.open("beres.db")) {
			LOG(ERROR) << "couldn't create database";
			return res;
		}

		BE_API			be;
		ULARGE_INTEGER	totalSize = { 0 };
		std::string		fs_type;

		SSearchParams sp = {0};
		sp.iSearchModulesBitmask = SM_ZIP | SM_GZIP | SM_RAR | SM_PDF | SM_NTFSRESID;
		sp.fnCallback = BECallback;
		sp.pUser = &beResults;
#ifdef _WIN32
		bool device = boost::starts_with(fld_file.string(), "\\\\.\\");
		std::string drive_letter = device ? fld_file.string().substr(4, 1) : fld_file.string().substr(0, 1);
#else
		bool device = boost::starts_with(fld_file.string(), "/dev/");
		std::string drive_letter = fld_file.string();
#endif

		if (!device) {

			// check if file exist
			if (!fs::exists(fld_file)) {
				LOG(ERROR) << "requested file " << fld_file.string() << " doesn't exist";
				return res;
			}

			get_file_size(fld_file, &totalSize);

            //LOG(ERROR) << "file size " << totalSize.QuadPart;

			BE_API be_file(BE_API::BE_PATH::FILEPATH, fld_file.string().c_str(), &sp);
			if (!be_file) {
				LOG(ERROR) << "BE_API::BE_CreateFileExtractor() failed";
				return res;
			}
			be = std::move(be_file);
		}
		else {

			fs_type = FindFileFromOffset::GetFSType(fld_file.string());

			if (!get_disk_size(drive_letter, &totalSize)) {
				LOG(ERROR) << "can't get disk space of " << drive_letter;
				return res;
			}

            //LOG(ERROR) << "disk size " << totalSize.QuadPart;

			// keep SM_NTFSRESID only for NTFS file system
			if (fs_type.compare("ntfs") && sp.iSearchModulesBitmask & SM_NTFSRESID)
				sp.iSearchModulesBitmask ^= SM_NTFSRESID;

			BE_API be_drive(BE_API::BE_PATH::DRIVEPATH, drive_letter.c_str(), &sp);
			if (!be_drive) {
				LOG(ERROR) << "BE_API::BE_CreateDriveExtractor() failed";
				return res;
			}
			be = std::move(be_drive);
		}

        if (totalSize.QuadPart == 0) {
            LOG(ERROR) << "trying to scan empty " << (device ? "device " : "file ") << (device ? drive_letter : fld_file);
            return res;
        }

		int err = 0;
		AnsiString keywords_file;
		std::vector<std::string> keywords;
		auto const& keywords_request = patterns.getAll(EQUALS);
		for (auto const& keyword : keywords_request) {
			auto add_pattern = [this, &keywords, &err, &be](std::string p) -> bool {
				if (!(err = be.AddSearchPattern(p.c_str()))) {
					LOG(ERROR) << "BE_API::AddSearchPattern(" << p << ") failed with err " << err;
					return false;
				}
				keywords.push_back(p);
				return true;
			};
			if (fs::exists(keyword, ec)) {
				if (keywords_request.size() > 1) {
					LOG(ERROR) << "Only single 'keyword' as file argument is possible.";
					return res;
				}
				std::ifstream f(keyword);
				for (std::string line; getline(f, line); ) {
					add_pattern(line);
				}
				keywords_file = keyword;
				break;
			}
			if (!add_pattern(keyword)) {
				return res;
			}
		}

		LOG(INFO) << "Will scan " << fld_file << " for " << keywords[0] << "(" << keywords.size() << ")";

		INT64 bytesProcessedOld = 0;

		beResults.begin_transaction();

		if (!be.StartSearch()) {
			LOG(ERROR) << "BE_API::StartSearch() failed. last error: " << errno << ", current_path :" << fs::current_path().string();
			return res;
		}

		Milliseconds waited(0);
		Milliseconds ms(100);

		while (!beResults.bSearchDone) {
			boost::this_thread::sleep_for(ms);
			waited = waited + ms;
			if (waited >= Seconds(5)) {
				INT64 records = 0;
				INT64 bytesProcessed = 0;
				{
					boost::lock_guard<boost::mutex> lock(beResults.mtx);
					bytesProcessed = beResults.bytesProcessed;
					records = beResults.numberOfRecords;
				}

				size_t percent = 0;
				if (totalSize.QuadPart) {
					percent = (UCHAR)std::nearbyint(double(bytesProcessed) / totalSize.QuadPart * 100.0);
				}

				LOG(INFO) << percent << "% scanned, found " << records << " records";
				waited = Milliseconds::zero();
			}
		}

		be.StopSearch();

		beResults.wait_all_processed();
		beResults.end_transaction();

        if (beResults.bytesProcessed != totalSize.QuadPart) {
            // scan was interrupted
            LOG(ERROR) << "Scan was interrupted, abort.";
            return {};
        }

		LOG(INFO) << "search is finished, found " << beResults.numberOfRecords << " offsets";

		if (beResults.numberOfRecords == 0) {
			// nothing to resolve, end here
			return res;
		}

		// fill results
		waited = Milliseconds::zero();
		auto updateStatus = [&](ULONG i, ULONG N) {
			waited = waited + ms;
			if (waited >= Seconds(1)) {
				size_t percent = (int)std::nearbyint(double(i) / N * 100.0);
				LOG(INFO) << "resolving: " << percent << "%";
				waited = Milliseconds::zero();
			}
		};

		if (!device) {
			beResults.for_each_row([&](std::string const& posFull, size_t matchedIndex, std::vector<char> const& data, std::vector<char> const& context) {
				//LOG(INFO) << (const char*)posFull.data() << ", " << matchedIndex << ", \"" << to_string(data) << "\", \"" << to_string(context) << "\"\n";
				auto r = make_table_row();
				r[FLD_FILE] = fld_file.string();
				r[FLD_OFFSET] = posFull;
				if (keywords_file.empty())
					r[FLD_KEYWORD] = keywords.at(matchedIndex);
				else
					r[FLD_KEYWORD] = keywords_file;
				r[FLD_CONTEXT] = to_string(context);
				r[FLD_HITS] = INTEGER(res.size() + 1);
				res.push_back(r);
			});
		} else {
			if (!fs_type.empty()) {

				//LOG(INFO) << "offset, filename, matched index, matched text, context\n";

				FindFileFromOffset fileFromOffset(fs_type, fld_file.string());
				if (fileFromOffset) {

					fileFromOffset.SetCallbacks(
						[&beResults](LONGLONG const& off, LONGLONG const& size)->std::list<INT64> { // matchFunc
						return beResults.match(off, size);
					},
						[&beResults](std::function <bool(INT64, ULONG)> f) { // enumFunc
						beResults.enum_offsets(f);
					},
						[&beResults](INT64 const& nOffset, const void* blob, size_t blob_size) { // setDataFunc
						beResults.set_data(nOffset, blob, blob_size);
					},
						[&beResults](INT64 const& nOffset)-> std::vector<char> { // getDataFunc
						return beResults.get_data(nOffset);
					},
						[&beResults](INT64 const& nOffset, std::u16string const& path) { // setPathFunc
						beResults.set_path(nOffset, path);
					},
						[&beResults](INT64 const& nOffset)->std::u16string { // getPathFunc
						return beResults.get_path(nOffset);
					});

					beResults.begin_transaction();

					fileFromOffset.Search(updateStatus, []()->bool { return false; });

					beResults.wait_all_processed();
					beResults.end_transaction();
				}

				beResults.for_each_row([&](std::string const& posFull, size_t matchedIndex, std::vector<char> const& data, std::vector<char> const& context) {

					std::u16string f;
					INT64 i = str2ll(posFull.data());
					if (i > 0) {
						f = beResults.get_path(i);
					}
					auto r = make_table_row();
					r[FLD_FILE] = fld_file.string();
					r[FLD_OFFSET] = posFull;
					if (keywords_file.empty())
						r[FLD_KEYWORD] = keywords.at(matchedIndex);
					else
						r[FLD_KEYWORD] = keywords_file;
					r[FLD_CONTEXT] = to_string(context);
					if (f.length()) {
						r[FLD_FILENAME] = boost::locale::conv::utf_to_utf<char>(f);
					}
					r[FLD_HITS] = INTEGER(res.size() + 1);
					res.push_back(r);
				});
			} else {
				//LOG(INFO) << "offset, matched index, matched text, context\n";
				beResults.for_each_row([&](std::string const& posFull, size_t matchedIndex, std::vector<char> const& data, std::vector<char> const& context) {
					auto r = make_table_row();
					r[FLD_FILE] = fld_file.string();
					r[FLD_OFFSET] = posFull;
					if (keywords_file.empty())
						r[FLD_KEYWORD] = keywords.at(matchedIndex);
					else
						r[FLD_KEYWORD] = keywords_file;
					r[FLD_CONTEXT] = to_string(context);
					r[FLD_HITS] = INTEGER(res.size() + 1);
					});
			}
		}
	}
	catch (std::exception const& ex) {
		LOG(ERROR) << typeid(ex).name() << ": '" << ex.what();
	}
	return res;
}
