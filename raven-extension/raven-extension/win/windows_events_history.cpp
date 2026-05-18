
#include "stdafx.h"
#include <windows.h>
#include <winevt.h>

#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/xml_parser.hpp>

#include <osquery/filesystem/fileops.h>
#include <osquery/sql/dynamic_table_row.h>
#include <osquery/core/sql/table_row.h>

#include "windows_events_history.h"
#include "guards.h"
#include "helpers.h"
#include "LightGrep.h"
#include "fields_names.h"

using namespace osquery;
namespace pt = boost::property_tree;

TableColumns WindowsEventsHistory::columns() const {
	return {
		std::make_tuple(FLD_DATETIME,		BIGINT_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_SOURCE,			TEXT_TYPE,		ColumnOptions::DEFAULT),
		std::make_tuple(FLD_PROVIDER_NAME,	TEXT_TYPE,		ColumnOptions::DEFAULT),
		std::make_tuple(FLD_PROVIDER_GUID,	TEXT_TYPE,		ColumnOptions::DEFAULT),
		std::make_tuple(FLD_EVENTID,		INTEGER_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_TASK,			INTEGER_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_LEVEL,			INTEGER_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_KEYWORDS,		BIGINT_TYPE,	ColumnOptions::DEFAULT),
		std::make_tuple(FLD_DATA,			TEXT_TYPE,		ColumnOptions::DEFAULT),
		std::make_tuple(FLD_EID,			TEXT_TYPE,		ColumnOptions::DEFAULT),
		std::make_tuple(FLD_KEYWORD,		TEXT_TYPE,		ColumnOptions::DEFAULT),
	};
}

bool parseEvent(EVT_HANDLE evt, pt::ptree& propTree) {
	DWORD buffSize = 0;
	DWORD buffUsed = 0;
	DWORD propCount = 0;
	LPWSTR xml = nullptr;
	bool res = false;

	if (!EvtRender(nullptr,
		evt,
		EvtRenderEventXml,
		buffSize,
		xml,
		&buffUsed,
		&propCount)) {
		if (ERROR_INSUFFICIENT_BUFFER == GetLastError()) {
			buffSize = buffUsed;
			xml = static_cast<LPWSTR>(malloc(buffSize));
			if (xml != nullptr) {
				EvtRender(nullptr,
					evt,
					EvtRenderEventXml,
					buffSize,
					xml,
					&buffUsed,
					&propCount);
			}
			else {
				LOG(ERROR) << "Unable to reserve memory for event log buffer";
			}
		}
	}

	if (ERROR_SUCCESS == GetLastError()) {
		std::stringstream ss;
		ss << string_utils::from_unicode(xml);
		read_xml(ss, propTree);
		res = true;
	} else {
		LOG(ERROR) << "Event rendering failed: " << GetLastError();
	}

	if (xml != nullptr) {
		free(xml);
	}

	return res;
}

// Helper function to recursively parse a boost ptree
void parseTree(const pt::ptree& tree, std::map<std::string, std::string>& res) {
	for (const auto& node : tree) {
		// Skip this since it's not actually part of the EventData. Also prevents
		// us from adding every Name attribute into its own key invalidly. This is
		// part of a quirk of boost::ptree and its parsing of XML.
		if (node.first == "<xmlattr>") {
			continue;
		}

		auto nodeName = node.second.get("<xmlattr>.Name", "");
		if (nodeName.empty()) {
			nodeName = node.first.empty() ? "DataElement" : node.first;
		}

		res[nodeName] = res[nodeName].empty()
			? node.second.data()
			: res[nodeName] + "," + node.second.data();

		parseTree(node.second, res);
	}
}

std::string get_prop_data(pt::ptree const& propTree)
{
	pt::ptree jsonOut;
	std::map<std::string, std::string> results;
	std::string eventDataType;

	for (const auto& node : propTree.get_child("Event", pt::ptree())) {
		// We have already processed the System event data above
		if (node.first == "System" || node.first == "<xmlattr>") {
			continue;
		}
		eventDataType = node.first;
		parseTree(node.second, results);
	}
	for (const auto& val : results) {
		// Reconstruct the event format as much as possible
		jsonOut.put(eventDataType + "." + val.first, val.second);
	}

	std::stringstream ss;
	boost::property_tree::write_json(ss, jsonOut, false);

	auto s = ss.str();
	if (s.at(s.size() - 1) == '\n') {
		s.erase(s.end() - 1);
	}
	return s;
}

DynamicTableRowHolder fill_row(pt::ptree const& propTree)
{
	DynamicTableRowHolder r;
	{
		auto s = propTree.get("Event.System.TimeCreated.<xmlattr>.SystemTime", "");
		if (!s.empty()) {
			// 2020-03-29T13:48:24.311270800Z
			SYSTEMTIME st = { 0 };
			sscanf_s(s.data(), "%hu-%hu-%huT%hu:%hu:%hu.", // %huZ ignore ms
				&st.wYear, &st.wMonth, &st.wDay,
				&st.wHour, &st.wMinute, &st.wSecond);
				FILETIME ft = { 0 };
			if (SystemTimeToFileTime(&st, &ft)) {
				r[FLD_DATETIME] = BIGINT(filetimeToUnixtime(ft));
			}
		}
	}
	//r[FLD_SOURCE] = propTree.get("Event.System.Channel", "");
	r[FLD_PROVIDER_NAME] = propTree.get("Event.System.Provider.<xmlattr>.Name", "");
	r[FLD_PROVIDER_GUID] = propTree.get("Event.System.Provider.<xmlattr>.Guid", "");
	r[FLD_EVENTID] = INTEGER(propTree.get("Event.System.EventID", -1));
	r[FLD_TASK] = INTEGER(propTree.get("Event.System.Task", -1));
	r[FLD_LEVEL] = INTEGER(propTree.get("Event.System.Level", -1));
	r[FLD_KEYWORDS] = BIGINT(propTree.get("Event.System.Keywords", -1));
	return r;
}

TableRows get_logs_from(std::string const& source_name,
	std::string const& keyword = "",
	std::function<bool(std::string const& s)> const& f = std::function<bool(std::string const&)>())
{
	TableRows res;
	bool offline = source_name.find('\\') != std::string::npos;
	EVT_HANDLE hLog = EvtQuery(NULL, string_utils::to_unicode(source_name).c_str(), NULL, offline ? EvtQueryFilePath : EvtQueryChannelPath);
	if (!hLog) {
		DWORD err = GetLastError();
		LOG(ERROR) << "Could not open '" << source_name + "': " << err;
		return res;
	}
	destroy_guard hLog_close([hLog]() {
		EvtClose(hLog);
	});

	EvtSeek(hLog, 0, NULL, 0, EvtSeekRelativeToFirst);

	const auto EVENTS_SIZE = 256;
	EVT_HANDLE hEvents[EVENTS_SIZE];
	DWORD dwReturned = 0;
	while (true) {

		if (!EvtNext(hLog, EVENTS_SIZE, hEvents, 0, 0, &dwReturned)) {
			break;
		}
		destroy_guard events_guard([&hEvents, dwReturned]() {
			for (DWORD i = 0; i < dwReturned; ++i) {
				EvtClose(hEvents[i]);
				hEvents[i] = NULL;
			}
		});
		for (DWORD i = 0; i < dwReturned; ++i) {
			pt::ptree propTree;
			if (parseEvent(hEvents[i], propTree)) {
				bool add = true;
				auto s = get_prop_data(propTree);
				if (f) {
					add = f(s);
				}
				if (add) {
					auto r = fill_row(propTree);
					r[FLD_SOURCE] = source_name;
					r[FLD_DATA] = s;
					r[FLD_KEYWORD] = keyword;
					res.push_back(std::move(r));
				}
			}
		}
	}

	return res;
}

osquery::Status WindowsEventsHistory::call(const osquery::PluginRequest & request, osquery::PluginResponse & response)
{
	response.clear();

	if (request.count("action") == 0) {
		return Status(Error::no_action, "Table plugins must include a request action");
	}

	auto action = request.at("action");
	if (action == "columns") {
		response = routeInfo();
		return Status::success();
	}
	else if (action != "generate") {
		return Status(Error::bad_action, "Unknown table plugin action : " + action);
	}

	auto context = getContextFromRequest(request);
	TableRows res;

	try {
		auto const& source_constraints{ context.constraints[FLD_SOURCE] };
		if (!source_constraints.exists()) {
			return Status(Error::no_constraints, "require at least source field");
		}

		std::string source;
		for (auto const& constraint : source_constraints.getAll(EQUALS)) {
			source = constraint;
			LOG(INFO) << "source: '" << source << "'";
			break;
		}

		auto const& keywords		{ context.constraints[FLD_KEYWORD] };

		if (keywords.exists()) {
			AnsiStringArray			encodings{ "UTF-8" };
			finder::Patterns		patterns;
			finder::LightGrepPtr	lg(finder::create());

			if (!lg) {
				return Status(Error::create_instance, "Could not create lightgrep instance");
			}

			if (keywords.getAll(EQUALS).size() > 1) {
				return Status(Error::many_patterns, "Only single keyword supported");
			}

			std::string keyword = *keywords.getAll(EQUALS).begin();
			patterns.emplace_back(finder::PatternDef{ keyword, encodings, finder::PatternKind::GREP, finder::CaseSensitive::Yes });
			LOG(INFO) << "keyword: '" << keyword << "'";
			
			if (patterns.size() == 0) {
				return Status(Error::no_patterns, "Patterns are empty (bad keyword?)");
			}

			if (auto err = lg->setup(patterns, finder::Automaton::DFA)) {
				return Status(Error::setup_failed, *err);
			}

			auto cb = [&lg](std::string const& s) -> bool {

				bool matched = false;

				struct LGCB : public finder::Callback {
					bool& _matched;
					LGCB(bool& matched)
						: _matched(matched)
					{}
					void operator()(finder::MemoryRegion const& region,
						const LG_SearchHit* const hit,
						const LG_PatternInfo* info,
						std::string const& context) override
					{
						//LOG(INFO) << keyword_index << " matched at " << start;
						_matched = true;
					}
				} lg_cb(matched);

				auto ret = lg->search(finder::MemoryRegion(s.data(), s.data() + s.length()), 0, lg_cb);
				if (ret) {
					LOG(ERROR) << *ret;
					return false;
				}

				return matched;
			};

			res = std::move(get_logs_from(source, keyword, cb));
		} else {
			res = std::move(get_logs_from(source));
		}
	}
	catch (std::exception const& ex) {
		std::ostringstream	msg;
		msg << typeid(ex).name() << ": '" << ex.what();
		LOG(ERROR) << msg.str();
		return Status(Error::exception, "LightgrepMem: " + msg.str());
	}
	
	response = tableRowsToPluginResponse(res);
	return Status::success();
}
