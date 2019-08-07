//RavenMemLightgrepTest.cpp
#include "tests_pch.h"

#include "RavenMemLightgrepTest.h"

#include <iostream>
#include <chrono>
#include <thread>

#include <boost/process/search_path.hpp>
#include <boost/dll.hpp>

#include <osquery/remote/http_client.h>

using namespace	std::literals;
using namespace	boost;

using			Clock		= std::chrono::steady_clock;
using			Duration	= Clock::duration;
using			PointInTime	= Clock::time_point;

namespace {
	char const	OSQUERY_SHELL[]			{ "osqueryi" };
	char const	LGM_EXTENSION_BINARY[]	{ "lightgrep-mem-extension" };
	char const	LGM_EXTENSION_NAME[]	{ "raven_memlightgrep" };
	Duration	START_EXTENSION_TIMEOUT	{ 30min };
	Duration	STOP_EXTENSION_TIMEOUT	{ 10s };
	

	PointInTime	now() {
		return PointInTime::clock::now();
	}

	bool get_line(RavenMemLightgrepTest::CatchStream& stream, AnsiString& line) {
		if ((stream.rdbuf()->in_avail() > 0) && std::getline(stream, line) && !line.empty()) {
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
}

void RavenMemLightgrepTest::SetUp() {
	AnsiString				line;
	std::vector<FilePath>	paths{ this_process::path() };
	FilePath				shell_path{ bp::search_path(OSQUERY_SHELL) };
	FilePath				extension_path{ bp::search_path(LGM_EXTENSION_BINARY, { dll::program_location().parent_path() }) };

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
							, _svc
						 );

	_svc.run();
	ASSERT_TRUE(_osqueryi.running());

	_osq_cmd << ".tables" << std::endl;
	
	for (PointInTime time_limit{ now() + START_EXTENSION_TIMEOUT }; now() < time_limit; std::this_thread::sleep_for(1s)) {
		get_line(_osq_out, line);
		if (get_line(_osq_log, line) && (line.find(LGM_EXTENSION_NAME) != line.npos)) 
			break;
	}

	ASSERT_NE(line.find(LGM_EXTENSION_NAME), line.npos) << "LGM_EXTENSION_NAME: '" << LGM_EXTENSION_NAME << "'";
}

void RavenMemLightgrepTest::TearDown() {
	_osq_cmd.pipe().close();
	_osqueryi.wait();

	ASSERT_EQ(_osqueryi.exit_code(), 0);
}

TEST_F(RavenMemLightgrepTest, StartShellAndExtension) {
	using	Paths		= std::vector<FilePath>;

	try {
		AnsiString		line;
/*
		OStream			cmd_osq;
		Stream			err_osq, out_osq, err_rex, out_rex;
		IO_Service		svc;
		Paths			paths{ this_process::path() };
		FilePath		shell_path{ bp::search_path(OSQUERY_SHELL) };
		FilePath		extension_path{ bp::search_path(LGM_EXTENSION, { dll::program_location().parent_path() }) };

		ASSERT_FALSE(shell_path.empty()) << "Could not find path to '" << OSQUERY_SHELL << "'";
		ASSERT_FALSE(extension_path.empty()) << "Could not find path to '" << LGM_EXTENSION << "'";
		
		_osqueryi = bp::child(	  shell_path
								, bp::args += {"--allow_unsafe", "--verbose", "--disable_extensions=false", "--extension", extension_path.string()}
								, bp::std_in < cmd_osq
								, bp::std_out > out_osq
								, bp::std_err > err_osq
								, svc
							  );

		svc.run();

		ASSERT_TRUE(_osqueryi.running());
		//ASSERT_TRUE(_raven_extension.running());

		//for (size_t i = 0; i < 10; ++i) {
		//	if ((out_rex.rdbuf()->in_avail() != 0) || (err_rex.rdbuf()->in_avail() != 0))
		//		break;

		//	if (err_osq.rdbuf()->in_avail() > 0) {

		//		err_osq >> line;
		//		std::cout << line << std::endl;

		//		if (line.find("raven_memlightgrep") != line.npos)
		//			break;
		//	}

		//	std::this_thread::sleep_for(1s);
		//}
*/
		_osq_cmd << "select * from lightgrep_mem where keyword in ('123', 'abc');" << std::endl;
		_osq_cmd << ".exit" << std::endl;

		while (_osqueryi.running() && std::getline(_osq_log, line) && !line.empty())
			std::cout << line << std::endl;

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