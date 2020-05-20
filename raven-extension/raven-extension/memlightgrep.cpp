#include "stdafx.h"

#include <osquery/tables.h>
#include <osquery/utils/base64.h>

#include <osquery/sdk/sdk.h>
#include <osquery/filesystem/filesystem.h>
#include <osquery/sql/dynamic_table_row.h>
#include <osquery/core/sql/table_row.h>
#include <osquery/utils/conversions/tryto.h>
#include <osquery/utils/json/json.h>

#include <rapidjson/rapidjson.h>

#include <boost/function.hpp>
#include <boost/thread.hpp>
#include <boost/process.hpp>
#include <boost/algorithm/string/join.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/classification.hpp>

#include "memlightgrep.h"
#include "res_extract.h"
#include "ram_dump.h"
#include "guards.h"
#include "bin_obj.h"
#include "Notifier.h"
#include "RavenUtils.h"

using namespace osquery;
using boost::system::error_code;

EXTENSION_FLAG(uint32,
			lg_context_bytes,
			5,
			"Number of context bytes to dump around matched keyword");

namespace {
#ifdef DUMP_PROCESS
	raven_ipc_ns::Notifier	gNotifier(raven_ipc_ns::Notifier::Conduct::StopOnFailure);
#endif

	constexpr std::size_t operator""_kB(unsigned long long v) {
		return 1024u * v;
	}

	constexpr std::size_t operator""_mB(unsigned long long v) {
		return 1024u * 1024u * v;
	}

	AnsiString const& to_string(ConstraintOperator op) {
		static std::map<ConstraintOperator, AnsiString>
			g_map{
				#define	OP( x )	{ConstraintOperator:: x, #x}
					OP(EQUALS),
						OP(GREATER_THAN),
						OP(LESS_THAN_OR_EQUALS),
						OP(LESS_THAN),
						OP(GREATER_THAN_OR_EQUALS),
						OP(MATCH),
						OP(LIKE),
						OP(GLOB),
						OP(REGEXP),
						OP(UNIQUE),
				#undef OP
			};
		return g_map[op];
	}

	AnsiString to_string(ConstraintList const& constraints) {
		AnsiString	result;

		result.reserve(10_kB);

		for (const auto& constraint : constraints.getAll()) {
			result += to_string(static_cast<ConstraintOperator>(constraint.op));
			result += " " + constraint.expr + "\n";
		}
		
		//(result += "affinity: ") += columnTypeName(constraints.affinity);

		return result;
	}

	AnsiString to_string(Row const& row) {
		AnsiString	result;

		serializeRowJSON(row, result);

		return result;
	}

	AnsiString to_string(AnsiStringArray const& strs) {
		return boost::algorithm::join(strs, ", ");
	}

}

Status LightgrepMem::setUp() {
	error_code	ec;

	LOG(INFO) << "LightgrepMem start";

	try {
		FilePath	tmp_path = fs::temp_directory_path(ec);

		if (ec) {
			LOG(ERROR) << "temp_directory_path() failed with error: " << ec.message();
			return Status(Error::temp_directory_path, ec.message());
		}

#if defined(_WIN32)
		// make sure to do a clean installation
		UninstallDriver();

		// unpack winpmem.sys
		std::string pmem_name = "winpmem.sys";
		std::string pmem_res_arr[] = { "att_winpmem_x64_sys", "winpmem_x64_sys" };
		bool loaded = false;
		_path = tmp_path / pmem_name;
		for (auto& pmem_res : pmem_res_arr) {
			fs::remove(_path, ec);
			if (!extract_lib(_path, pmem_res)) {
				LOG(ERROR) << "cannot extract winpmem from resource";
				return Status(Error::extract_from_resource, "cannot extract winpmem from resource");
			}

			loaded = InstallDriver(_path);
			if (loaded) {
				break;
			} else {
				LOG(ERROR) << pmem_res << " not loaded, trying next one";
			}
		}
		if (!loaded) {
			LOG(ERROR) << "cannot install driver";
			return Status(Error::cannot_install_driver, "cannot install driver");
		}
		LOG(INFO) << "winpmem driver successfully installed and started";
#elif defined(__linux__)
        // unpack avml
        std::string avml_name = "avml";
        _path = tmp_path / avml_name;
        if (!extract_lib(_path, avml_name)) {
            LOG(ERROR) << "cannot extract avml from binary resources";
			return Status(Error::cannot_install_driver, "cannot extract avml from binary resources");
        }
#elif defined(__APPLE__)
        std::string pmem_name = "MacPmem.kext.zip";
        _path = tmp_path / pmem_name;
        if (!fs::exists(_path, ec)) {
			if (!extract_lib(_path, "MacPmem_kext_zip")) {
				LOG(ERROR) << "cannot extract MacPmem from resource";
				return Status(Error::extract_from_resource, "cannot extract MacPmem from resource");
			}
        }
        if (!InstallDriver(_path)) {
            LOG(ERROR) << "cannot install kernel extension";
            return Status(Error::cannot_install_driver, "cannot install kernel extension");
        }
#endif
#ifdef DUMP_PROCESS
		gNotifier.notify("lightgrep_mem_extension started");
#endif
	}
	catch (std::exception const& ex) {
		std::ostringstream	msg;
		msg << typeid(ex).name() << ": '" << ex.what();
		LOG(ERROR) << msg.str();
		return Status(Error::exception, "LightgrepMem: " + msg.str());
	}

	return Status();
}

void LightgrepMem::tearDown() {
	LOG(INFO) << "LightgrepMem shutdown";
	try {
#ifdef DUMP_PROCESS
		gNotifier.notify("lightgrep_mem_extension shutdown");
#endif
#if defined(_WIN32) || defined(__APPLE__)
		UninstallDriver();
#endif
		error_code ec;
		fs::permissions(_path, fs::perms::add_perms | fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, ec);
		fs::remove(_path, ec);
	}
	catch (std::exception const& ex) {
		std::ostringstream	msg;
		msg << typeid(ex).name() << ": '" << ex.what();
		LOG(ERROR) << msg.str();
	}
}

TableColumns LightgrepMem::columns() const {
#ifdef DUMP_PROCESS
	gNotifier.notify("LightgrepMem::columns");
#endif
	return {
		std::make_tuple(FLD_OFFSET,			UNSIGNED_BIGINT_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_OFFSET_END,		UNSIGNED_BIGINT_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_KEYWORD,		TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_INDEX,			INTEGER_TYPE,			ColumnOptions::DEFAULT),
		std::make_tuple(FLD_CONTEXT,		TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_INPUT_FILE,		TEXT_TYPE,				ColumnOptions::ADDITIONAL),
		std::make_tuple(FLD_ENCODINGS,		TEXT_TYPE,				ColumnOptions::ADDITIONAL),
		std::make_tuple(FLD_KEYWORDS_FILE,	TEXT_TYPE,				ColumnOptions::DEFAULT | ColumnOptions::ADDITIONAL),
	};
}

std::string g_keywords_file;

Status LightgrepMem::call(const PluginRequest& request, PluginResponse& response) {
	response.clear();

	if (request.count("action") == 0) {
		return Status(Error::no_action, "Table plugins must include a request action");
	}

	auto action = request.at("action");
	if (action == "columns") {
		response = routeInfo();
		return Status::success();
	} else if (action != "generate") {
		return Status(Error::bad_action, "Unknown table plugin action : " + action);
	}

	auto context = getContextFromRequest(request);
	TableRows res;

	try {
		auto const			  &	keywords{ context.constraints[FLD_KEYWORD] };
		auto const			  &	keywords_file{ context.constraints[FLD_KEYWORDS_FILE] };
		FilePath				input_file;
		finder::Patterns		patterns;
		finder::LightGrepPtr	lg(finder::create());

		if (!lg)
			return Status(Error::create_instance, "LightgrepMem: could not create lightgrep instance");

		if (!keywords.exists() && !keywords_file.exists() && g_keywords_file.empty())
			return Status(Error::no_constraints, "LightgrepMem: there are no any text to search (keywords or keywords_file required fields)");

		if (keywords.exists() && keywords_file.exists())
			return Status(Error::no_constraints, "LightgrepMem: only one of keywords OR keywords_file fields");

		if (keywords.exists())
			LOG(INFO) << "keywords: '" << to_string(keywords) << "'";
		else
			LOG(INFO) << "keywords_file: '" << to_string(keywords_file) << "'";

		for (auto const& constraint : context.constraints[FLD_INPUT_FILE].getAll(EQUALS)) {
			input_file = constraint;
			LOG(INFO) << "input_file: '" << input_file << "'";
		}

		AnsiStringArray encodings;
		for (auto const& encoding : context.constraints[FLD_ENCODINGS].getAll(EQUALS)) {
			encodings.push_back(encoding);
		}
		if (encodings.empty())
			encodings.push_back("UTF-8");
		LOG(INFO) << "encodings: '" << to_string(encodings) << "'";

		std::string keywords_file_str;
		if (keywords.exists()) {
			for (auto const& keyword : keywords.getAll(EQUALS)) {
				patterns.emplace_back(finder::PatternDef{ keyword, encodings, finder::PatternKind::GREP, finder::CaseSensitive::Yes });
			}
		} else {
			if (!keywords_file.getAll(EQUALS).empty()) {
				keywords_file_str = *keywords_file.getAll(EQUALS).begin();
			}
			if (keywords_file_str.length() || g_keywords_file.length()) {
				auto k = base64::decode(keywords_file_str.length() ? keywords_file_str : g_keywords_file);
				if (k.length()) {
					std::vector<std::string> strs;
					boost::split(strs, k, boost::is_any_of("\r\n"));
					for (auto w : strs) {
						if (!w.empty()) {
							patterns.emplace_back(finder::PatternDef{ w, encodings, finder::PatternKind::GREP, finder::CaseSensitive::Yes });
							LOG(INFO) << "keyword from blob: " << w << std::endl;
						}
					}
				}
			}
		}

		if (patterns.size() == 0)
			return Status(Error::no_patterns, "LightgrepMem: patterns are empty");

		int context_bytes = osquery::Flag::getInt32Value("lg_context_bytes");

		if (auto err = lg->setup(patterns, finder::Automaton::DFA)) {
			return Status(Error::setup_failed, "LightgrepMem: " + *err);
		}

#if defined(__linux__) && !defined(DUMP_PROCESS)
		if (input_file.empty()) {
			input_file = "/tmp/mem.raw";
			int r = boost::process::system(_path, input_file);
			if (r) {
				LOG(ERROR) << "avml reported error " << r << " during memory dump";
				return Status(Error::avml, "LightgrepMem: avml reported error " + std::to_string(r) + " during memory dump");
			}
			LOG(INFO) << "dump created: " << input_file;
		}
#endif
		struct LGCB : public finder::Callback {
			UINT64			  _start = 0;
			ErrorInfo::Ptr	  _err;
			size_t			  _encodings_cnt;
			TableRows		& _res;
			finder::Patterns& _patterns;
			FilePath		& _input_file;
			int				&_context_bytes;
			std::string      _keywords_file;

			LGCB(TableRows& res, finder::Patterns& patterns, FilePath& input_file, size_t encodings_cnt, int& context_bytes, std::string const& keywords_file)
				: _res{ res }
				, _patterns{ patterns }
				, _input_file{ input_file } 
				, _encodings_cnt{ encodings_cnt }
				, _context_bytes(context_bytes)
				, _keywords_file(keywords_file)
			{}

			void operator()(finder::MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) override {
				using namespace		finder;
				PatternDef const  &	pat_def{ _patterns.at(keyword_index / _encodings_cnt) };

				auto row = make_table_row();
				row[FLD_OFFSET] = UNSIGNED_BIGINT(_start + start);
				row[FLD_OFFSET_END] = UNSIGNED_BIGINT(_start + end);
				row[FLD_ENCODINGS] = pat_def._encodings[keyword_index % _encodings_cnt];
				row[FLD_INPUT_FILE] = _input_file.string();
				row[FLD_KEYWORD] = pat_def._pattern;
				row[FLD_KEYWORDS_FILE] = _keywords_file;
				row[FLD_INDEX] = INTEGER(keyword_index + 1);

				{
					// generate context
					auto total_len = region.end() - region.begin();
					std::ostringstream context;
					if (_context_bytes) {
						auto ctxb = (start > _context_bytes) ? start - _context_bytes : 0;
						auto ctxl = (end - ctxb) + _context_bytes;
						if (ctxb + ctxl > total_len)
							ctxl = total_len - ctxb;
						context << std::hex << std::setfill('0');
						auto pb = reinterpret_cast<unsigned char const*>(region.begin());
						for (auto i = ctxb; i < ctxb + ctxl; i++) {
							if (!context.str().empty()) {
								if ((i - ctxb) % 8 == 0)
									context << ' ';
								context << " ";
							}
							bool color = (i >= start && i < end);
							context << std::hex << std::uppercase << std::setw(2) << static_cast<unsigned>(pb[i]);
						}
						context << "  " << std::dec;
						for (auto i = ctxb; i < ctxb + ctxl; i++) {
							bool color = (i >= start && i < end);
							context << static_cast<char>(isgraph(pb[i]) ? pb[i] : '.');
						}
					}

					row[FLD_CONTEXT] = context.str();
				}

				_res.push_back(row);

				//LOG(INFO) << "Row: '" << to_string(*row) << "'";
			}
		} lightgrep_callback{ res, patterns, input_file, encodings.size(), context_bytes, keywords_file_str };

		auto ram_callback = [&lg, &lightgrep_callback](unsigned long long start, void* data, DWORD bytes) -> bool {
			lightgrep_callback._start = start;

			if ((lightgrep_callback._err = lg->search(finder::MemoryRegion(static_cast<char*>(data), static_cast<char*>(data) + bytes), 0, lightgrep_callback))) {
				LOG(ERROR) << (*lightgrep_callback._err);
				return false;
			}

			return true; // continue
		};

		if (!input_file.empty()) {
			if (!DumpFileToCallback(input_file, ram_callback)) {
				LOG(ERROR) << "DumpFileToCallback() failed";
				return Status(Error::dump_memory, "LightgrepMem: can't dump file: " + input_file.string());
			}

			if (lightgrep_callback._err) {
				AnsiString msg{ *lightgrep_callback._err };
				LOG(ERROR) << msg;
				return Status(Error::lightgrep_callback, "lightgrep error: " + msg);
			}
		}
		else {
#if defined(_WIN32)
#ifndef DUMP_PROCESS
			LOG(ERROR) << "Live memory dump!";
			if (!DumpMemoryToCallback(ram_callback)) {
				return Status(Error::dump_memory, "LightgrepMem: can't dump memory on live system!");
			}
#else
			if (!DumpProcessToCallback(DUMP_PROCESS, ram_callback)) {
				return Status(Error::dump_memory, "LightgrepMem: can't dump memory process " DUMP_PROCESS);
			}
#endif
#elif defined(__APPLE__)
#ifndef DUMP_PROCESS
			if (!DumpMemoryToCallback(ram_callback)) {
				return Status(Error::dump_memory, "LightgrepMem: can't dump memory on live system!");
			}
#else
			if (!DumpProcessToCallback(DUMP_PROCESS, ram_callback)) {
				return Status(Error::dump_memory, "LightgrepMem: can't dump memory process " DUMP_PROCESS);
			}
#endif
#elif defined (__linux__) && defined (DUMP_PROCESS)
			if (!DumpProcessToCallback(DUMP_PROCESS, ram_callback)) {
				return Status(Error::dump_memory, "LightgrepMem: can't dump memory process " DUMP_PROCESS);
			}
#endif
		}
		response = tableRowsToPluginResponse(res);
	}
	catch (std::exception const& ex) {
		std::ostringstream	msg;
		msg << typeid(ex).name() << ": '" << ex.what();
		LOG(ERROR) << msg.str();
		return Status(Error::exception, "LightgrepMem: " + msg.str());
	}

	return Status::success();
}

TableColumns LightgrepKeywordsFile::columns() const {
	return {
		std::make_tuple(FLD_KEYWORDS_FILE, TEXT_TYPE, ColumnOptions::DEFAULT)
	};
}

Status LightgrepKeywordsFile::getRowData(Row& row, const std::string& json_value_array) const {
	row.clear();

	rapidjson::Document document;
	document.Parse(json_value_array.c_str());
	if (document.HasParseError() || !document.IsArray()) {
		return Status(1, "Invalid format");
	}

	if (document.Size() != 1U) {
		return Status(1, "Wrong column count");
	}

	row[FLD_KEYWORDS_FILE] = document[0].IsNull() ? "" : document[0].GetString();

	return Status::success();
}

// Generates a new rowid value; used when sqlite3 does not provide one
bool LightgrepKeywordsFile::generateRowId(const PluginRequest& request, size_t& rowid) const {
	static size_t rowid_generator = 0U;

	// Obtain the new rowid, and add it to our Row
	if (request.at("auto_rowid") == "false") {
		rowid = rowid_generator++;
	} else {
		auto const existing_rowid_exp =
			tryTo<unsigned long long>(request.at("id"), 10);
		if (existing_rowid_exp.isError()) {
			return false;
		}
		rowid = existing_rowid_exp.get();
	}

	return true;
}

QueryData LightgrepKeywordsFile::insert(QueryContext& context, const PluginRequest& request)
{
	const auto& json_value_array = request.at("json_value_array");

	Row row;
	auto status = getRowData(row, json_value_array);
	if (!status.ok()) {
		return { {std::make_pair("status", "failure"), std::make_pair("message", status.getMessage())} };
	}

	if (row[FLD_KEYWORDS_FILE].empty()) {
		return { {std::make_pair("status", "constraint")} };
	}

	g_keywords_file = keywords_file = row[FLD_KEYWORDS_FILE];

	Row result;
	size_t rowid = 0;
	if (!generateRowId(request, rowid)) {
		return { { std::make_pair("status", "failure"),
				std::make_pair("message", "Invalid rowid defined by osquery")} };
	}
	result["id"] = std::to_string(rowid);
	result["status"] = "success";
	return { result };
}

TableRows LightgrepKeywordsFile::generate(QueryContext& request) {
	TableRows res;
	try {
		auto r = make_table_row();
		r[FLD_KEYWORDS_FILE] = g_keywords_file;
		res.push_back(r);
	}
	catch (std::exception const& ex) {
		LOG(ERROR) << typeid(ex).name() << ": '" << ex.what();
	}
	return res;
}
