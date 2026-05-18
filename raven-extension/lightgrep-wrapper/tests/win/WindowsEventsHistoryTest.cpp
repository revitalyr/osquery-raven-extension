//RavenMemLightgrepTest.cpp
#include "tests_pch.h"

#include "WindowsEventsHistoryTest.h"

#include <stdio.h>

#include <iostream>
#include <chrono>
#include <set>

#include <boost/algorithm/string/join.hpp>
#include <boost/process/search_path.hpp>
#include <boost/dll.hpp>
#include <boost/format.hpp>
#include <boost/algorithm/hex.hpp>

#include <openssl/md5.h>

#include <osquery/core/sql/row.h>

#include "memlightgrep.h"
#include "lg_tests_utils.h"
#include "TempFiles.h"
#include "RavenUtils.h"
#include "TestEnv.h"
#include "bin_obj.h"

using namespace	std::literals;
using namespace	raven_utils_ns;

using Rows = osquery::QueryData;
using osquery::Row;

WindowsEventsHistoryTest::WindowsEventsHistoryTest()
	: _temp_dir(TempDir::create("winevents_test"))
{
}

void WindowsEventsHistoryTest::SetUp() {
	OsQueryClient::SetUp();
}

void WindowsEventsHistoryTest::TearDown() {
	OsQueryClient::TearDown();
}

Row row1 =
{
	{"data", "{\"EventData\":{\"BootMenuPolicy\":\"984544\"}}"},
	{"datetime", "1587192104"},
	{"eid", "" },
	{"eventid", "25"},
	{"keyword", ""},
	{"keywords", "-1"},
	{"level", "4"},
	{"provider_guid", "{15CA44FF-4D7A-4BAA-BBA5-0998955E531E}"},
	{"provider_name", "Microsoft-Windows-Kernel-Boot"},
	{"source", ""},
	{"task", "32"}
};

Row row2 =
{
	{"data", "{\"EventData\":{\"BootType\":\"2\",\"LoadOptions\":\"\"}}"},
	{"datetime", "1587192104"},
	{"eid", ""},
	{"eventid", "27"},
	{"keyword", ""},
	{"keywords", "-1"},
	{"level", "4"},
	{"provider_guid", "{15CA44FF-4D7A-4BAA-BBA5-0998955E531E}"},
	{"provider_name", "Microsoft-Windows-Kernel-Boot"},
	{"source", ""},
	{"task", "33"}
};

Row row3 =
{
	{"data", "{\"EventData\":{\"EntryCount\":\"2\"}}"},
	{"datetime", "1587192104"},
	{"eid", ""},
	{"eventid", "18"},
	{"keyword", ""},
	{"keywords", "-1"},
	{"level", "4"},
	{"provider_guid", "{15CA44FF-4D7A-4BAA-BBA5-0998955E531E}"},
	{"provider_name", "Microsoft-Windows-Kernel-Boot"},
	{"source", ""},
	{"task", "57"}
};

TempFile::Ptr WindowsEventsHistoryTest::generate_evtx(std::string const& resname)
{
	auto tfn = _temp_dir->get_file(resname, "evtx");
	bool r = res_to_file(resname, [&tfn](void* buf, size_t size) -> bool {
		int f = posix_creat(tfn->path().string().c_str());
		if (f != -1) {
			int written = posix_write(f, buf, size);
			posix_close(f);
			return (size == written);
		}
		return false;
	});
	assert(r);
	return tfn;
}

TEST_F(WindowsEventsHistoryTest, SourceAsFileTest) {
	Rows result;
	auto tfn = generate_evtx("system_evtx");
	AnsiString		sql{ "select * from windows_events_history where source='" + tfn->path().string() + "';" };
	osquery::Status	st{ osq_client().query(sql, result) };
	ASSERT_TRUE(st.ok()) << st.getMessage();
	//LOG(ERROR) << to_string(result);

	Rows expected = { row1, row2, row3 };
	for (auto& i : expected) {
		i["source"] = tfn->path().string();
	}
	ASSERT_TRUE(result == expected) << "Result: " << to_string(result) << std::endl << "Expected: " << to_string(expected);
}

TEST_F(WindowsEventsHistoryTest, KeywordTest) {
	Rows						result;
	auto tfn = generate_evtx("system_evtx");

	AnsiString		sql{ "select * from windows_events_history where keyword='EntryCount' and source='" + tfn->path().string() + "';" };
	osquery::Status	st{ osq_client().query(sql, result) };
	ASSERT_TRUE(st.ok()) << st.getMessage();
	//LOG(ERROR) << to_string(result);

	Rows expected = { row3 };
	for (auto& i : expected) {
		i["source"] = tfn->path().string();
		i["keyword"] = "EntryCount";
	}
	ASSERT_TRUE(result == expected) << "Result: " << to_string(result) << std::endl << "Expected: " << to_string(expected);
}
