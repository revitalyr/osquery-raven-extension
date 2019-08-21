//RavenMemLightgrepTest.cpp
#include "tests_pch.h"

#include "RavenMemLightgrepTest.h"

#include <stdio.h>

#include <iostream>
#include <chrono>
#include <thread>

#include <boost/process/search_path.hpp>
#include <boost/dll.hpp>
#include <boost/format.hpp>

#include "memlightgrep.h"

using namespace	std::literals;
//using namespace	boost;

using			Clock		= std::chrono::steady_clock;
using			Duration	= Clock::duration;
using			PointInTime	= Clock::time_point;
using			LogLine		= std::future<AnsiString>;

namespace {
	char const	OSQUERY_SHELL[]			{ "osqueryi" };
	AnsiString	PIPE_PATH				{ R"(\\.\pipe\shell.em)" };
	FilePath	BIN_PATH				{ boost::dll::program_location().parent_path().string() };
	char const	MEMKEEPER_BINARY[]		{ "memkeeper" };
	char const	LGM_EXTENSION_BINARY[]	{ "lightgrep-mem-extension" };
	char const	LGM_EXTENSION_NAME[]	{ "lightgrep_mem_extension" };

	Duration	START_EXTENSION_TIMEOUT	{ 10h };
	Duration	STOP_EXTENSION_TIMEOUT	{ 10s };
	Duration	LOG_EXTENSION_TIMEOUT	{ 10s };
	
	PointInTime	now() {
		return PointInTime::clock::now();
	}

	bool get_ext_log_line(AnsiString& line, Duration const &timeout) {
		using			FileGuard = std::shared_ptr<FILE>;
		static long		g_last_pos{ 0 };
		
		for (auto limit = now() + timeout; now() < limit; std::this_thread::yield()) {
			FileGuard	ext_log{ fopen(TRACE_FILENAME, "rt"), &fclose };

			if (FILE * file = ext_log.get()) {
				if (fseek(file, g_last_pos, SEEK_SET) == 0) {

					line.resize(0);

					while (!feof(file)) {
						auto	ch = fgetc(file);

						if (ch == '\n') {
							std::cout << line << std::endl;
							g_last_pos = ftell(file);
							return true;
						}

						line += ch;
					}
				}
			}
			else
				throw std::runtime_error("Could not open '" TRACE_FILENAME "'");
		}

		return false;
	}

	AnsiString	make_sql(AnsiStringArray const& patterns) {
		AnsiString	result{ "select * from lightgrep_mem where keyword in (" };
		bool		first{ true };

		for (auto const& p : patterns) {
			if (first)	first = false;
			else		result += ",";

			result += "'" + p + "'";
		}
		result += ");";

		return result;
	}

	AnsiString	to_string(Duration const& v) {
		std::stringstream	buf;
		buf << std::chrono::duration_cast<std::chrono::seconds>(v).count() << "sec";
		return buf.str();
	}

	AnsiString	to_string(AnsiStringArray const& v) {
		return boost::join(v, ",");
	}

	AnsiString	to_string(osquery::Row const& v) {
		AnsiString	result;

		for (auto const& kv : v) {
			result += (boost::format("'%s' = '%s'") % kv.first % kv.second).str();
		}

		return result;
	}

	AnsiString	to_string(Rows const& v) {
		AnsiString	result;

		for (auto const& row : v) {
			result += to_string(row) + "\n";
		}

		return result;
	}

	std::ostream& operator<<(std::ostream& str, std::future_status v) {
		switch (v) {
			case std::future_status::ready:		str << "ready";		break;
			case std::future_status::timeout:	str << "timeout";	break;
			case std::future_status::deferred:	str << "deferred";	break;
			default:							str << static_cast<int>(v) << "???";
		}
		return str;
	}

	bool is_elevated() {
		using				HandleRef	= std::remove_pointer<HANDLE>::type;
		using				SafeHandle	= std::unique_ptr<HandleRef, void(*)(HandleRef*)>;
		bool				yes{ false };
		HANDLE				h;

		if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &h)) {
			SafeHandle		h_guard{ h, [](HANDLE h) {if (h) CloseHandle(h); } };
			TOKEN_ELEVATION elevation{ sizeof(TOKEN_ELEVATION) };
			DWORD			ret_size;

			if (GetTokenInformation(h, TokenElevation, &elevation, sizeof(elevation), &ret_size)) {
				yes = (elevation.TokenIsElevated != 0);
			}
		}

		return yes;
	}

	struct TargetHolder	{
		LPTSTR	_target;
		size_t	_length;

		TargetHolder(AnsiString const& target) {
			_length = target.size();
			_target = static_cast<LPTSTR>(VirtualAlloc(NULL, _length, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
			if (_target == NULL)
				throw std::runtime_error("VirtualAlloc failed");
			CopyMemory(_target, target.c_str(), _length);
		}
		~TargetHolder() {
			VirtualFree(_target, 0, MEM_RELEASE);
		}
	};
}

void RavenMemLightgrepTest::clean() {
	boost::system::error_code	ec;

	fs::remove(TRACE_FILENAME, ec);
}

void RavenMemLightgrepTest::query(AnsiStringArray const& patterns, Rows& result) {
	AnsiString		sql				{ make_sql(patterns) };
	AnsiString		pat				{ boost::join(patterns, "") };
	TargetHolder	target_holder	{ pat };
	osquery::Status	st				{ _osq_client->query(sql, result) };

	ASSERT_TRUE(st.ok()) << st.getMessage();
}

void RavenMemLightgrepTest::SetUp() {
	using namespace			boost;
	AnsiString				line;
	std::vector<FilePath>	paths{ this_process::path() };
	FilePath				shell_path{ bp::search_path(OSQUERY_SHELL) };
	FilePath				extension_path{ bp::search_path(LGM_EXTENSION_BINARY, {BIN_PATH}) };

	ASSERT_TRUE(is_elevated());

	clean();
	ASSERT_FALSE(shell_path.empty()) << "Could not find path to '" << OSQUERY_SHELL << "'";
	ASSERT_FALSE(extension_path.empty()) << "Could not find path to '" << LGM_EXTENSION_BINARY << "'";

	_osqueryi = bp::child(	  shell_path
							, bp::args += {	  "--allow_unsafe"
											, "--verbose"
											, "--disable_extensions=false"
											, "--extensions_socket", PIPE_PATH
											, "--extension", extension_path.string()
										  }
							, bp::std_in < _osq_cmd
						 );

	ASSERT_TRUE(_osqueryi.running());

	auto	ext_log_ready{ std::async([]() {while (!fs::exists(TRACE_FILENAME)) std::this_thread::yield(); }) };
	ASSERT_EQ(ext_log_ready.wait_for(START_EXTENSION_TIMEOUT), std::future_status::ready)
		<< "'" << TRACE_FILENAME << "' not ready within " << to_string(START_EXTENSION_TIMEOUT);

	ASSERT_TRUE(get_ext_log_line(line, START_EXTENSION_TIMEOUT))
		<< "'" << TRACE_FILENAME << "' no output within " << to_string(START_EXTENSION_TIMEOUT);
	ASSERT_EQ(line, "LightgrepMem::columns");

	ASSERT_TRUE(get_ext_log_line(line, START_EXTENSION_TIMEOUT))
		<< "'" << TRACE_FILENAME << "' no output within " << to_string(START_EXTENSION_TIMEOUT);
	ASSERT_EQ(line, "lightgrep_mem_extension started");


	for (auto limit{ now() + START_EXTENSION_TIMEOUT }; now() < limit; std::this_thread::yield())
		if (WaitNamedPipe(PIPE_PATH.c_str(), static_cast<DWORD>((1ms).count())))
			break;

	_osq_client = ClientOSQPtr(new ClientOSQPtr::element_type(PIPE_PATH));
}

void RavenMemLightgrepTest::TearDown() {

	_osq_cmd << ".exit" << std::endl;
	_osq_cmd.pipe().close();
	_osqueryi.wait();

	clean();
	ASSERT_EQ(_osqueryi.exit_code(), 0);
}

TEST_F(RavenMemLightgrepTest, SimpleSearch) {
	AnsiStringArray	patterns{ "123", "abc" };
	Rows			result;

	query(patterns, result);
	ASSERT_EQ(patterns.size(), result.size()) << "patterns: '" << to_string(patterns) << "'"
												 "result: '" << to_string(result) << "'";
}