//RavenMemLightgrepTest.cpp
#include "tests_pch.h"

#include "RavenMemLightgrepTest.h"

#include <iostream>
#include <chrono>
#include <thread>

#include <boost/asio.hpp>
#include <boost/process.hpp>
#include <boost/process/search_path.hpp>
#include <boost/dll.hpp>

#include <osquery/remote/http_client.h>

using namespace std::literals;
using namespace boost;
namespace       bp		= boost::process;
using			Stream	= bp::ipstream;

namespace {
	void	dump(AnsiString const & title, Stream& stream) {
		AnsiString	line;

		std::cout << title << "\n";
		while(std::getline(stream, line))
			std::cout << line << std::endl;
	}
}

void RavenMemLightgrepTest::SetUp() {
	FilePath	extension_path{ dll::program_location().parent_path() / "raven-extension" };

	//_raven_extension = bp::child(extension_path);

}

void RavenMemLightgrepTest::TearDown() {
	_raven_extension.terminate();
}

TEST_F(RavenMemLightgrepTest, StartShellAndExtension) {
	using	IO_Service	= asio::io_service;
	using	OStream		= bp::opstream;
	using	Paths		= std::vector<FilePath>;

	try {
		OStream			in;
		Stream			err_osq, out_osq, err_rex, out_rex;
		IO_Service		svc;
		Paths			paths{ this_process::path() };
		FilePath		shell_path{ bp::search_path("osqueryi") };
		FilePath		extension_path{ bp::search_path("raven-extension", { dll::program_location().parent_path() }) };

		ASSERT_FALSE(shell_path.empty()) << "Could not find path to 'osqueryi'";
		ASSERT_FALSE(extension_path.empty()) << "Could not find path to 'raven-extension'";
		
		_osqueryi = bp::child(	  shell_path
								, bp::args += {"--allow_unsafe", "--verbose", "--disable_extensions=false"}
								, bp::std_in < in
								, bp::std_out > out_osq
								, bp::std_err > err_osq
								, svc
							  );
		_raven_extension = bp::child(extension_path
								, bp::args += {R"(--socket \\.\pipe\shell.em)"}
								, bp::std_out > out_rex
								, bp::std_err > err_rex
								, svc
							  );
		
		svc.run();

		ASSERT_TRUE(_osqueryi.running());
		ASSERT_TRUE(_raven_extension.running());

		for (size_t i = 0; i < 10; ++i) {
			if ((out_rex.rdbuf()->in_avail() != 0) || (err_rex.rdbuf()->in_avail() != 0))
				break;

			std::this_thread::sleep_for(1s);
		}

		in << "select * from lightgrep_mem where matched in ('123', 'abc');" << std::endl;
		in.pipe().close();

		_osqueryi.wait();

		dump("osqueryi stdout:", out_osq);		dump("osqueryi stderr:", err_osq);
		dump("extension stdout:", out_rex);		dump("extension stderr:", err_rex);

		ASSERT_EQ(_osqueryi.exit_code(), 0);
		ASSERT_EQ(_raven_extension.exit_code(), 0);
	}
	catch (std::exception const& ex) {
		FAIL() << "exception : " << ex.what();
	}
}