#include "stdafx.h"

#include <osquery/tables.h>
#include <osquery/utils/base64.h>

#include <osquery/sdk/sdk.h>
#include <osquery/filesystem/filesystem.h>
#include <osquery/sql/dynamic_table_row.h>
#include <osquery/core/sql/table_row.h>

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
#include "RavenUtils.h"

using namespace osquery;
using boost::system::error_code;

EXTENSION_FLAG(uint32,
			lg_context_bytes,
			5,
			"Number of context bytes to dump around matched keyword");

namespace {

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
		finder::LightGrepPtr	lg(finder::create());

		if (!lg)
			return Status(Error::create_instance, "LightgrepMem: could not create lightgrep instance");

		if (!keywords.exists() && !keywords_file.exists())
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

		std::string keywords_file_enc, keywords_file_str;
		if (keywords.exists()) {
			if (encodings.empty())
				encodings.push_back("UTF-8");
			LOG(INFO) << "encodings: '" << to_string(encodings) << "'";

			finder::Patterns patterns;
			for (auto const& keyword : keywords.getAll(EQUALS)) {
				patterns.emplace_back(finder::PatternDef{ keyword, encodings, finder::PatternKind::GREP, finder::CaseSensitive::Yes });
			}
			if (patterns.size() == 0) {
				return Status(Error::no_patterns, "LightgrepMem: patterns are empty");
			}
			if (auto err = lg->setup(patterns, finder::Automaton::DFA)) {
				return Status(Error::setup_failed, "LightgrepMem: " + *err);
			}
		} else {
			for (auto const& f : keywords_file.getAll(EQUALS)) {
				keywords_file_enc = f;
				auto k = base64::decode(f);
				if (k.length()) {
					keywords_file_str = k;
				}
			}
			if (keywords_file_str.empty()) {
				return Status(Error::no_patterns, "LightgrepMem: keywords_file are empty");
			}
			if (auto err = lg->setup(keywords_file_str, finder::Automaton::DFA)) {
				return Status(Error::setup_failed, "LightgrepMem: " + *err);
			}
		}

		int context_bytes = osquery::Flag::getInt32Value("lg_context_bytes");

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
			TableRows		& _res;
			FilePath		& _input_file;
			std::string      _keywords_file;

			LGCB(TableRows& res, FilePath& input_file, std::string const& keywords_file)
				: _res{ res }
				, _input_file{ input_file }
				, _keywords_file(keywords_file)
			{}

			void operator()(
				finder::MemoryRegion const& region,
				const LG_SearchHit* const hit,
				const LG_PatternInfo* info,
				std::string const& context) override
			{
				using namespace	finder;

				auto row = make_table_row();
				row[FLD_OFFSET] = UNSIGNED_BIGINT(_start + hit->Start);
				row[FLD_OFFSET_END] = UNSIGNED_BIGINT(_start + hit->End);
				row[FLD_ENCODINGS] = info->EncodingChain;
				row[FLD_INPUT_FILE] = _input_file.string();
				row[FLD_KEYWORD] = info->Pattern;
				row[FLD_KEYWORDS_FILE] = _keywords_file;
				row[FLD_INDEX] = INTEGER(info->UserIndex);
				row[FLD_CONTEXT] = context;

				_res.push_back(row);

				//LOG(INFO) << "Row: '" << to_string(*row) << "'";
			}
		} lightgrep_callback{ res, input_file, keywords_file_enc };

		auto ram_callback = [&](unsigned long long start, void* data, DWORD bytes) -> bool {
			lightgrep_callback._start = start;

			if ((lightgrep_callback._err = lg->search(
					finder::MemoryRegion(static_cast<char*>(data), static_cast<char*>(data) + bytes),
					0,
					lightgrep_callback,
					context_bytes)))
			{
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
