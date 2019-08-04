//RavenMemLightgrepTest.cpp
#include "tests_pch.h"

#include "RavenMemLightgrepTest.h"

#include <future>

#include <boost/process/search_path.hpp>
#include <boost/dll.hpp>

#include <osquery/remote/http_client.h>

using namespace boost;
namespace       bp = boost::process;

void RavenMemLightgrepTest::SetUp() {
	FilePath	extension_path{ dll::program_location().parent_path() / "raven-extension" };

	//_raven_extension = bp::child(extension_path);

}

void RavenMemLightgrepTest::TearDown() {
	_raven_extension.terminate();
}

TEST_F(RavenMemLightgrepTest, StartShell) {
	using	Stream = std::future<AnsiString>;

	try {
		bp::opstream	script;
		FilePath		shell_path{ bp::search_path("osqueryi") };
		Stream			err_strm;
		Stream			out_strm;

		ASSERT_FALSE(shell_path.empty()) << "Could not find path to 'osqueryi'";
		//_osqueryi = 
		int				res = bp::system(   shell_path
								, bp::std_in < script
								, bp::std_out > out_strm
								, bp::std_err > err_strm
								, bp::shell
							  );

		script << "...";
	}
	catch (std::exception const& ex) {
		FAIL() << "exception : " << ex.what();
	}
}