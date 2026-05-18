//OsQueryClient.cpp
#include "tests_pch.h"

#include "OsQueryClient.h"

#ifdef _WIN32
#include <ShlObj_core.h>
#endif

#include <boost/dll.hpp>

#define GLOG_NO_ABBREVIATED_SEVERITIES
#include <glog/logging.h>
#include <gflags/gflags.h>

#include "TestEnv.h"
#include "RavenUtils.h"

using namespace std::literals;

DEFINE_int32(start_extension_timeout, 10, "how many seconds to wait for the osqueryi's pipe to appear");
DEFINE_int32(stop_extension_timeout, 10, "");

#define START_EXTENSION_TIMEOUT Seconds(FLAGS_start_extension_timeout)
#define STOP_EXTENSION_TIMEOUT  Seconds(FLAGS_stop_extension_timeout)


namespace {
    char const  OSQUERY_SHELL[]         { "osqueryi" };
    FilePath    BIN_PATH                { boost::dll::program_location().parent_path().string() };
#ifdef _WIN32
    AnsiString  PIPE_PATH               { R"(\\.\pipe\shell.em)" };
#else
    AnsiString  PIPE_PATH               { R"(/tmp/shell.em)" };
#endif

    bool is_elevated() {
#ifdef _WIN32
        return IsUserAnAdmin();
#else
        return true;
#endif
    }
}

namespace raven_ns {
    OsQueryClient::OsQueryClient(FilePath const& extension_binary)
        : _extension_binary{ extension_binary }
    {
    }

    OsQueryClient::~OsQueryClient() {
    }

    void OsQueryClient::SetUp() {
        using namespace boost;

        using           PATH = std::vector<FilePath>;
        AnsiString      line;
        auto          & report_pipe{ TestEnv::instance->_report_pipe };
        PATH            path{ BIN_PATH };
        FilePath        shell_path{ bp::search_path(OSQUERY_SHELL) };
        FilePath        extension_path{ bp::search_path(_extension_binary, path) };

        ASSERT_TRUE(is_elevated());
        ASSERT_FALSE(shell_path.empty()) << "Could not find path to '" << OSQUERY_SHELL << "'";
        ASSERT_FALSE(extension_path.empty()) << "Could not find path to '" << _extension_binary << "' relative to '" << BIN_PATH.string() << "'";

        LOG(INFO) << "starting '" << shell_path.string() << "'";
        _osqueryi = bp::child(shell_path
                                    , bp::args += {   
                                                      "--allow_unsafe"
                                                    , "--logger_min_status=0"
                                                    , "--disable_extensions=false"
                                                    , "--extensions_socket", PIPE_PATH
                                                    , "--extension", extension_path.string()
                                                  }
                                    , bp::std_in < _osq_cmd
                                    , bp::std_out > stdout
                                    , bp::std_err > stderr
                                );

        ASSERT_TRUE(_osqueryi.running());

        ASSERT_TRUE(report_pipe.wait(START_EXTENSION_TIMEOUT) && report_pipe.pop_front(line, false))
            << "no messages within " << raven_utils_ns::to_string(START_EXTENSION_TIMEOUT);
        ASSERT_EQ(line, _extension_binary.string() + " started");

#ifdef _WIN32
        for (auto limit{ SystemClock::now() + START_EXTENSION_TIMEOUT }; SystemClock::now() < limit; std::this_thread::yield())
            if (WaitNamedPipeA(PIPE_PATH.c_str(), static_cast<DWORD>((1000ms).count())))
                break;
#else
        sleep(1);
#endif
        _osq_client = ClientOSQPtr(new ClientOSQPtr::element_type(PIPE_PATH));
    }

    void OsQueryClient::TearDown() {
        if (_osq_client) {
            LOG(INFO) << "stopping " << _extension_binary.string();
            _osq_client.reset();
            _osq_cmd << ".exit" << std::endl;
            _osq_cmd.pipe().close();

            if (!_osqueryi.wait_for(std::chrono::seconds(boost::chrono::duration_cast<boost::chrono::seconds>(STOP_EXTENSION_TIMEOUT).count()))) {
                _osqueryi.terminate();
                LOG(ERROR) << "exceeded STOP_EXTENSION_TIMEOUT " << raven_utils_ns::to_string(STOP_EXTENSION_TIMEOUT);
            }

            EXPECT_EQ(_osqueryi.exit_code(), 0);
        }
    }

    OsQueryClient::ClientOSQ & OsQueryClient::osq_client() {
        return *_osq_client;
    }
}

