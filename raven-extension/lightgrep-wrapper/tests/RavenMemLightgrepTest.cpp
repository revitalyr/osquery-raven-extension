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
using namespace	boost;

using			Clock		= std::chrono::steady_clock;
using			Duration	= Clock::duration;
using			PointInTime	= Clock::time_point;
using			LogLine		= std::future<AnsiString>;

namespace {
	char const	OSQUERY_SHELL[]			{ "osqueryi" };
	char const	LGM_EXTENSION_BINARY[]	{ "lightgrep-mem-extension" };
	char const	LGM_EXTENSION_NAME[]	{ "lightgrep_mem_extension" };
	char const	LGM_LOG_PATH[]			{ "." };
	Duration	START_EXTENSION_TIMEOUT	{ 10s };
	Duration	STOP_EXTENSION_TIMEOUT	{ 10s };
	
	PointInTime	now() {
		return PointInTime::clock::now();
	}

	bool get_line(RavenMemLightgrepTest::CatchStream& stream, AnsiString& line) {
		if (std::getline(stream, line) && !line.empty()) {
			std::cout << line << std::endl;
			return true;
		}

		return false;
	}

	bool get_line(std::istream& stream, AnsiString& line, Duration const &timeout) {
		std::future<void>	reader{ std::async([&stream, &line]() { 
													while(!std::getline(stream, line))
														std::this_thread::yield();
												}) };
		while(!reader.valid())
			std::this_thread::yield();

		if (reader.wait_for(timeout) == std::future_status::ready) {
			std::cout << line << std::endl;
			return true;
		}

		return false;
	}


	void		dump(AnsiString const & title, RavenMemLightgrepTest::CatchStream & stream) {
		AnsiString	line;

		std::cout << title << "\n";
		while(std::getline(stream, line))
			std::cout << line << std::endl;
	}

	AnsiString	to_string(Duration const& v) {
		std::stringstream	buf;
		buf << std::chrono::duration_cast<std::chrono::seconds>(v).count() << "sec";
		return buf.str();
	}
}

void RavenMemLightgrepTest::clean() {
	system::error_code		ec;

	fs::remove(TRACE_FILENAME, ec);
}

void RavenMemLightgrepTest::SetUp() {
	AnsiString				line;
	std::vector<FilePath>	paths{ this_process::path() };
	FilePath				shell_path{ bp::search_path(OSQUERY_SHELL) };
	FilePath				extension_path{ bp::search_path(LGM_EXTENSION_BINARY, { dll::program_location().parent_path() }) };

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
							, bp::std_out > _osq_out
							, bp::std_err > _osq_log
						 );

	ASSERT_TRUE(_osqueryi.running());

	auto	ext_log_ready{ std::async([]() {while (!fs::exists(TRACE_FILENAME)) std::this_thread::yield(); }) };
	ASSERT_EQ(ext_log_ready.wait_for(START_EXTENSION_TIMEOUT), std::future_status::ready)
		<< "'" << TRACE_FILENAME << "' not ready within " << to_string(START_EXTENSION_TIMEOUT);

	_ext_log.open(TRACE_FILENAME);
	ASSERT_TRUE(_ext_log);

	std::this_thread::sleep_for(1s);//???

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

		while (_osqueryi.running()) {
			if (std::getline(_osq_log, line) && !line.empty())
				std::cout << "log: " << line << std::endl;
			if (std::getline(_osq_out, line) && !line.empty())
				std::cout << "out: " << line << std::endl;
		}

		_osq_cmd.pipe().close();
		_osqueryi.wait();

		//dump("osqueryi stdout:", out_osq);		dump("osqueryi stderr:", err_osq);
		//dump("extension stdout:", out_rex);		dump("extension stderr:", err_rex);

		ASSERT_EQ(_osqueryi.exit_code(), 0);
		//ASSERT_EQ(_raven_extension.exit_code(), 0);
	}
	catch (std::exception const& ex) {
		FAIL() << "exception : " << ex.what();
	}
}