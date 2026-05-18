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

#include "vmemlightgrep.h"
#include "res_extract.h"
#include "ram_dump.h"
#include "guards.h"
#include "bin_obj.h"
#include "Notifier.h"
#include "RavenUtils.h"

using namespace osquery;
using boost::system::error_code;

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

Status LightgrepVirtualMem::setUp() {
	error_code	ec;

	LOG(INFO) << "LightgrepVirtualMem start";

	try {
		FilePath	tmp_path = fs::temp_directory_path(ec);

		if (ec) {
			LOG(ERROR) << "temp_directory_path() failed with error: " << ec.message();
			return Status(Error::temp_directory_path, ec.message());
		}
	}
	catch (std::exception const& ex) {
		std::ostringstream	msg;
		msg << typeid(ex).name() << ": '" << ex.what();
		LOG(ERROR) << msg.str();
		return Status(Error::exception, "LightgrepMem: " + msg.str());
	}

	return Status();
}

void LightgrepVirtualMem::tearDown() {
	LOG(INFO) << "LightgrepMem shutdown";
}

TableColumns LightgrepVirtualMem::columns() const {
	return {
		std::make_tuple(FLD_PID,			BIGINT_TYPE,			ColumnOptions::DEFAULT),
		std::make_tuple(FLD_PROCESS,		TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_PROCESS_PATH,	TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_CMD_LINE,		TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_PNAME,			TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_IMAGE,			TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_OFFSET,			UNSIGNED_BIGINT_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_OFFSET_END,		UNSIGNED_BIGINT_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_KEYWORD,		TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_INDEX,			INTEGER_TYPE,			ColumnOptions::DEFAULT),
		std::make_tuple(FLD_CONTEXT,		TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_PLATFORM,		INTEGER_TYPE,			ColumnOptions::DEFAULT),
		std::make_tuple(FLD_USER,			TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_ENCODINGS,		TEXT_TYPE,				ColumnOptions::ADDITIONAL),
		std::make_tuple(FLD_IS_ELEVATED,	INTEGER_TYPE,			ColumnOptions::ADDITIONAL),
		std::make_tuple(FLD_KEYWORDS_FILE,	TEXT_TYPE,				ColumnOptions::ADDITIONAL),
	};
}

Status LightgrepVirtualMem::call(const PluginRequest& request, PluginResponse& response) {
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
		std::string             process;
		finder::LightGrepPtr	lg(finder::create());

		if (!lg)
			return Status(Error::create_instance, "LightgrepVirtualMem: could not create lightgrep instance");

		if (!keywords.exists() && !keywords_file.exists())
			return Status(Error::no_constraints, "LightgrepVirtualMem: there are no any text to search (keywords or keywords_file required fields)");

		if (keywords.exists() && keywords_file.exists())
			return Status(Error::no_constraints, "LightgrepVirtualMem: only one of keywords OR keywords_file fields");

		if (keywords.exists())
			LOG(INFO) << "keywords: '" << to_string(keywords) << "'";
		else
			LOG(INFO) << "keywords_file: '" << to_string(keywords_file) << "'";

		for (auto const& constraint : context.constraints[FLD_PROCESS].getAll(EQUALS)) {
			process = constraint;
			LOG(INFO) << "process: " << process;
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
				return Status(Error::no_patterns, "LightgrepVirtualMem: patterns are empty");
			}
			if (auto err = lg->setup(patterns, finder::Automaton::DFA)) {
				return Status(Error::setup_failed, "LightgrepVirtualMem: " + *err);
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
				return Status(Error::no_patterns, "LightgrepVirtualMem: keywords_file are empty");
			}
			if (auto err = lg->setup(keywords_file_str, finder::Automaton::DFA)) {
				return Status(Error::setup_failed, "LightgrepVirtualMem: " + *err);
			}
		}

		int context_bytes = osquery::Flag::getInt32Value("lg_context_bytes");

#if defined(__linux__)
		// TODO
#endif
		struct LGCB : public finder::Callback {
			UINT64			  _start = 0;
			ErrorInfo::Ptr	  _err;
			TableRows		& _res;
			std::string      _keywords_file;
			std::string      _process;
			virtual_info     _virt_info;

			LGCB(TableRows& res, std::string const& process, std::string const& keywords_file)
				: _res{ res }
				, _process(process)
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
				row[FLD_PID] = UNSIGNED_BIGINT(_virt_info.pid);
				row[FLD_PROCESS] = _process.length() ? _process : _virt_info.process_name;
				row[FLD_PROCESS_PATH] = _virt_info.process_path;
				row[FLD_CMD_LINE] = _virt_info.cmd_line;
				row[FLD_PNAME] = _virt_info.parent_process_name;
				row[FLD_IMAGE] = _virt_info.module_path;
				row[FLD_OFFSET] = UNSIGNED_BIGINT(_start + hit->Start);
				row[FLD_OFFSET_END] = UNSIGNED_BIGINT(_start + hit->End);
				row[FLD_KEYWORD] = info->Pattern;
				row[FLD_INDEX] = INTEGER(info->UserIndex);
				row[FLD_CONTEXT] = context;
				row[FLD_PLATFORM] = INTEGER(_virt_info.x86_64);
				row[FLD_USER] = _virt_info.user;
				row[FLD_ENCODINGS] = info->EncodingChain;
				row[FLD_IS_ELEVATED] = INTEGER(_virt_info.is_elevated);
				row[FLD_KEYWORDS_FILE] = _keywords_file;

				_res.push_back(row);

				//LOG(INFO) << "Row: '" << to_string(*row) << "'";
			}
		};

		std::mutex res_guard;
		auto process_callback = [&](unsigned long long start, void* data, DWORD bytes, virtual_info const& info) -> bool {
			TableRows cbres;
			LGCB lgcb(cbres, process, keywords_file_enc);
			// fill callback-related info
			lgcb._start = start;
			lgcb._virt_info = info;

			if ((lgcb._err = lg->search(
					finder::MemoryRegion(static_cast<char*>(data), static_cast<char*>(data) + bytes),
					0,
					lgcb,
					context_bytes)))
			{
				LOG(ERROR) << (*lgcb._err);
				return false;
			}

			if (lgcb._err) {
				AnsiString msg{ *lgcb._err };
				LOG(ERROR) << msg;
				return false;
			}

			// merge results
			std::lock_guard<std::mutex> lock(res_guard);
			for (auto i = cbres.begin(); i != cbres.end(); ++i) {
				res.push_back(std::move(*i));
			}

			return true; // continue
		};

		if (!DumpProcessToCallback2(process, process_callback)) {
			return Status(Error::dump_memory, "LightgrepVirtualMem: can't dump virtual memory");
		}
		response = tableRowsToPluginResponse(res);
	}
	catch (std::exception const& ex) {
		std::ostringstream	msg;
		msg << typeid(ex).name() << ": '" << ex.what();
		LOG(ERROR) << msg.str();
		return Status(Error::exception, "LightgrepVirtualMem: " + msg.str());
	}


	return Status::success();
}
