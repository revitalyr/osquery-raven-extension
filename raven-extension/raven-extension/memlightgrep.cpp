#include "stdafx.h"

#include <osquery/sdk/sdk.h>
#include <osquery/filesystem/filesystem.h>
#include <osquery/sql/dynamic_table_row.h>
#include <osquery/core/sql/table_row.h>

#include <boost/function.hpp>
#include <boost/thread.hpp>
#include <boost/process.hpp>
#include <boost/algorithm/string/join.hpp>

#include "memlightgrep.h"
#include "res_extract.h"
#include "ram_dump.h"
#include "guards.h"
#include "bin_obj.h"
#include "Notifier.h"
#include "RavenUtils.h"

using namespace osquery;
using boost::system::error_code;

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
        // unpack winpmem.sys
		bool isWindows64bit = false;
		getWindowsBit(isWindows64bit);

		std::string pmem_name = "winpmem.sys";
		std::string pmem_res = isWindows64bit ? "winpmem_x64_sys" : "winpmem_x86_sys";

		_path = tmp_path / pmem_name;
		if (!fs::exists(_path, ec)) {
			if (!extract_lib(_path, pmem_res)) {
				LOG(ERROR) << "cannot extract winpmem from resource";
				return Status(Error::extract_from_resource, "cannot extract winpmem from resource");
			}
		}

		if (!InstallDriver(_path)) {
			LOG(ERROR) << "cannot install driver";
			return Status(Error::cannot_install_driver, "cannot install driver");
		}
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
				LOG_ERROR("cannot extract MacPmem from resource");
				return Status(Error::extract_from_resource, "cannot extract MacPmem from resource");
			}
        }
        if (!InstallDriver(_path)) {
            LOG_ERROR("cannot install kernel extension");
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
		std::make_tuple(FLD_OFFSET,		UNSIGNED_BIGINT_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_KEYWORD,	TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_REGEXP,		TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_CONTEXT,	TEXT_TYPE,				ColumnOptions::DEFAULT),
		std::make_tuple(FLD_INPUT_FILE,	TEXT_TYPE,				ColumnOptions::ADDITIONAL),
		std::make_tuple(FLD_ENCODINGS,	TEXT_TYPE,				ColumnOptions::ADDITIONAL),
		std::make_tuple(FLD_HITS,		INTEGER_TYPE,			ColumnOptions::ADDITIONAL),
	};
}

QueryContext getContextFromRequest_(const PluginRequest& request) {
	QueryContext context;
	if (request.count("context") == 0) {
		return context;
	}

	auto doc = JSON::newObject();
	doc.fromString(request.at("context"));
	if (doc.doc().HasMember("colsUsed")) {
		UsedColumns colsUsed;
		for (const auto& columnName : doc.doc()["colsUsed"].GetArray()) {
			colsUsed.insert(columnName.GetString());
		}
		context.colsUsed = colsUsed;
	}
	if (doc.doc().HasMember("colsUsedBitset")) {
		context.colsUsedBitset = doc.doc()["colsUsedBitset"].GetUint64();
	}
	else if (context.colsUsed) {
		//context.colsUsedBitset = usedColumnsToBitset(*context.colsUsed);
	}

	if (!doc.doc().HasMember("constraints") ||
		!doc.doc()["constraints"].IsArray()) {
		return context;
	}

	// Set the context limit and deserialize each column constraint list.
	for (const auto& constraint : doc.doc()["constraints"].GetArray()) {
		auto column_name = constraint["name"].GetString();
		context.constraints[column_name].deserialize(constraint);
	}

	return context;
}


Status LightgrepMem::call(const PluginRequest& request, PluginResponse& response) {
	response.clear();

	if (request.count("action") == 0) {
		return Status(Error::no_action, "Table plugins must include a request action");
	}

	if (request.at("action") != "generate")
		return Status(Error::bad_action, "LightgrepMem: unsupported action");

	auto context = getContextFromRequest_(request);
	TableRows res;

	try {
		auto const			  &	keywords{ context.constraints[FLD_KEYWORD] };
		auto const			  &	regexps{ context.constraints[FLD_REGEXP] };
		FilePath				input_file;
		finder::Automaton		automaton;
		finder::Patterns		patterns;
		finder::LightGrepPtr	lg(finder::create());

		if (!lg)
			return Status(Error::create_instance, "LightgrepMem: could not create lightgrep instance");

		LOG(INFO) << "keywords: '" << to_string(keywords) << "'";
		LOG(INFO) << "regexps: '" << to_string(regexps) << "'";
		if (!(keywords.exists() || regexps.exists()))
			return Status(Error::no_constraints, "LightgrepMem: there are no any text to search");
		if (keywords.exists() && regexps.exists())
			return Status(Error::many_constraints, "LightgrepMem: keyword and regexp cannot be used at the same time");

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

		for (auto const& keyword : keywords.getAll(EQUALS)) {
			patterns.emplace_back(finder::PatternDef{ keyword, encodings, finder::PatternKind::FixedString, finder::CaseSensitive::Yes });
			automaton = finder::Automaton::DFA;
		}

		for (auto const& regexp : regexps.getAll(EQUALS)) {
			patterns.emplace_back(finder::PatternDef{ regexp, encodings, finder::PatternKind::GREP, finder::CaseSensitive::Yes });
			automaton = finder::Automaton::NFA;
		}

		if (patterns.size() == 0)
			return Status(Error::no_patterns, "LightgrepMem: patterns are empty");

		if (auto err = lg->setup(patterns, automaton)) {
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

			LGCB(TableRows& res, finder::Patterns& patterns, FilePath& input_file, size_t encodings_cnt)
				: _res{ res }
				, _patterns{ patterns }
				, _input_file{ input_file } 
				, _encodings_cnt{ encodings_cnt }
			{}

			void operator()(finder::MemoryRegion const& region, uint64_t start, uint64_t end, uint32_t keyword_index) override {
				using namespace		finder;
				PatternDef const  &	pat_def{ _patterns.at(keyword_index / _encodings_cnt) };

				auto row = make_table_row();
				row[FLD_OFFSET] = UNSIGNED_BIGINT(_start + start);
				row[FLD_CONTEXT] = raven_utils_ns::hexdump(reinterpret_cast<char const *>(region.begin()) + start, end - start, _start + start);
				row[FLD_ENCODINGS] = pat_def._encodings[keyword_index % _encodings_cnt];
				row[FLD_INPUT_FILE] = _input_file.string();
				row[FLD_HITS] = INTEGER(_res.size() + 1);
				if (pat_def._kind == PatternKind::GREP)		row[FLD_REGEXP] = pat_def._pattern;
				else										row[FLD_KEYWORD] = pat_def._pattern;

				_res.push_back(row);

				//LOG(INFO) << "Row: '" << to_string(*row) << "'";
			}
		} lightgrep_callback{ res, patterns, input_file, encodings.size() };

		auto ram_callback = [&lg, &lightgrep_callback](unsigned long long start, void* data, DWORD bytes) -> bool {
			lightgrep_callback._start = start;

			if ((lightgrep_callback._err = lg->search(finder::MemoryRegion(static_cast<char*>(data), static_cast<char*>(data) + bytes), 0, lightgrep_callback))) {
				LOG(ERROR) << (*lightgrep_callback._err);
				return false;
			}

			return true; // continue
		};

		if (!input_file.empty()) {
			finder::FileMemoryRegion	region(input_file);
			auto						err = lg->search(region, 0, lightgrep_callback);

			if (err || lightgrep_callback._err) {
				AnsiString				msg{ *err + " " + *lightgrep_callback._err };
				LOG(ERROR) << msg;
				return Status(Error::lightgrep_callback, "LightgrepMem: " + msg);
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


	return Status();
}
