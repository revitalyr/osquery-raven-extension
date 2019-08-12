//RavenMemLightgrepTest.cpp
#include "tests_pch.h"

#include "RavenMemLightgrepTest.h"

#include <iostream>
#include <chrono>
#include <thread>

#include <boost/process/search_path.hpp>
#include <boost/dll.hpp>

#include "memlightgrep.h"

using namespace	std::literals;
//using namespace	boost;

using			Clock		= std::chrono::steady_clock;
using			Duration	= Clock::duration;
using			PointInTime	= Clock::time_point;
using			LogLine		= std::future<AnsiString>;

namespace {
	char const	OSQUERY_SHELL[]			{ "osqueryi" };
	char const	LGM_EXTENSION_BINARY[]	{ "lightgrep-mem-extension" };
	char const	LGM_EXTENSION_NAME[]	{ "lightgrep_mem_extension" };
	char const	LGM_LOG_PATH[]			{ "." };
	Duration	START_EXTENSION_TIMEOUT	{ 30s };
	Duration	STOP_EXTENSION_TIMEOUT	{ 10s };
	Duration	LOG_EXTENSION_TIMEOUT	{ 10s };
	
	PointInTime	now() {
		return PointInTime::clock::now();
	}

	bool get_line(fs::ifstream& stream, AnsiString& line, Duration const &timeout) {
		using namespace		std;
		mutex				m;
		unique_lock<mutex>	lk(m);
		condition_variable	ready_flag;
		std::promise<void>	exit_signal;
		auto				exit_flag{ exit_signal.get_future() };
		std::thread			reader{ [&]()	{	char	ch;
												line.resize(0);
												while (true) {
													stream.sync();
													if (stream.readsome(&ch, 1)) {
														line += ch;
														if (ch == '\n')
															break;
													}
													if (exit_flag.wait_for(1ms) != std::future_status::timeout)
														break;
												}
												ready_flag.notify_all();
											} };

		if (ready_flag.wait_for(lk, timeout) == cv_status::no_timeout) {
			std::cout << line << std::endl;
		}

		exit_signal.set_value();
		reader.join();

		return !line.empty();
	}

	AnsiString	to_string(Duration const& v) {
		std::stringstream	buf;
		buf << std::chrono::duration_cast<std::chrono::seconds>(v).count() << "sec";
		return buf.str();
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
}

void RavenMemLightgrepTest::clean() {
	boost::system::error_code	ec;

	fs::remove(TRACE_FILENAME, ec);
}

void RavenMemLightgrepTest::SetUp() {
	using namespace			boost;
	AnsiString				line;
	std::vector<FilePath>	paths{ this_process::path() };
	FilePath				shell_path{ bp::search_path(OSQUERY_SHELL) };
	FilePath				extension_path{ bp::search_path(LGM_EXTENSION_BINARY, { dll::program_location().parent_path() }) };

	ASSERT_TRUE(is_elevated());

	clean();
	ASSERT_FALSE(shell_path.empty()) << "Could not find path to '" << OSQUERY_SHELL << "'";
	ASSERT_FALSE(extension_path.empty()) << "Could not find path to '" << LGM_EXTENSION_BINARY << "'";

	_osqueryi = bp::child(	  shell_path
							, bp::args += {	  "--allow_unsafe"
											, "--verbose"
											, "--disable_extensions=false"
											, "--extension", extension_path.string()
										  }
							, bp::std_in < _osq_cmd
						 );

	ASSERT_TRUE(_osqueryi.running());

	auto	ext_log_ready{ std::async([]() {while (!fs::exists(TRACE_FILENAME)) std::this_thread::yield(); }) };
	ASSERT_EQ(ext_log_ready.wait_for(START_EXTENSION_TIMEOUT), std::future_status::ready)
		<< "'" << TRACE_FILENAME << "' not ready within " << to_string(START_EXTENSION_TIMEOUT);

	_ext_log.open(TRACE_FILENAME);
	ASSERT_TRUE(_ext_log);
	ASSERT_TRUE(get_line(_ext_log, line, START_EXTENSION_TIMEOUT))
		<< "'" << TRACE_FILENAME << "' no output within " << to_string(START_EXTENSION_TIMEOUT);
	ASSERT_EQ(line, "LightgrepMem::columns");

	ASSERT_TRUE(get_line(_ext_log, line, START_EXTENSION_TIMEOUT))
		<< "'" << TRACE_FILENAME << "' no output within " << to_string(START_EXTENSION_TIMEOUT);
	ASSERT_EQ(line, "lightgrep_mem_extension started");
}

void RavenMemLightgrepTest::TearDown() {
	_osq_cmd << ".exit" << std::endl;
	_osq_cmd.pipe().close();
	_osqueryi.wait();

	clean();
	ASSERT_EQ(_osqueryi.exit_code(), 0);
}

TEST_F(RavenMemLightgrepTest, StartShellAndExtension) {
	using	Paths		= std::vector<FilePath>;

	try {
		AnsiString		line;

		_osq_cmd << "select * from lightgrep_mem where keyword in ('123', 'abc');" << std::endl;

		for (size_t cnt = 0; cnt < 4; ) {
			if (get_line(_ext_log, line, LOG_EXTENSION_TIMEOUT)) {
				++cnt;
			}
		}
	}
	catch (std::exception const& ex) {
		FAIL() << "exception : " << ex.what();
	}
}