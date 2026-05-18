#include "stdafx.h"

#include <stdlib.h>
#include <boost/thread.hpp>

#include <osquery/system.h>

#include <cstdlib>

#include "memlightgrep.h"
#include "vmemlightgrep.h"
#include "quick_hash.h"
#include "lightgrep_host.h"
#include "res_extract.h"
#include "ram_dump.h"
#include "LightGrep.h"

using namespace osquery;

REGISTER_EXTERNAL(LightgrepMem, "table", "lightgrep_mem");
REGISTER_EXTERNAL(LightgrepVirtualMem, "table", "lightgrep_virtual_mem");
REGISTER_EXTERNAL(LightgrepHost, "table", "lightgrep_host");
REGISTER_EXTERNAL(QuickHash, "table", "quick_hash");

#ifdef _WIN32
  #include "windows_events_history.h"
  #include "AmcacheTablePlugin.h"
  #include "SyscacheTablePlugin.h"

  using namespace osquery::tables;
  REGISTER_EXTERNAL(WindowsEventsHistory, "table", "windows_events_history");
  REGISTER_EXTERNAL(SyscacheTablePlugin, "table", SyscacheTablePlugin::NAME);

  #define PluginClass( table_name )   amcache_##table_name
  #define AMCACHE_TABLE( inventory, table_name )                                    \
            struct  PluginClass(table_name)                                         \
                : public tables::AmcacheTablePlugin {                               \
                        PluginClass(table_name)()                                   \
                            : tables::AmcacheTablePlugin("amcache_" #table_name,  \
                                                        "Inventory" #inventory)     \
                        {}                                                          \
          };                                                                        \
          REGISTER_EXTERNAL(amcache_##table_name, "table", "amcache_" #table_name);

  AMCACHE_TABLE(ApplicationFile,      application_file);
  AMCACHE_TABLE(Application,          application);
  AMCACHE_TABLE(ApplicationShortcut,  application_shortcut);
  AMCACHE_TABLE(DevicePnp,            device_pnp);
  AMCACHE_TABLE(DriverBinary,         driver_binary);
  AMCACHE_TABLE(DeviceContainer,      device_container);
  AMCACHE_TABLE(DriverPackage,        driver_package);
#endif

void cleanup()
{
#if defined(_WIN32) || defined(__APPLE__)
  UninstallDriver();
#endif
    clean_extracted_libs();
}

#ifdef _WIN32
namespace {
  BOOL CtrlHandler(DWORD fdwCtrlType) {
    cleanup();
    return TRUE;
  }
}
#endif

#include "Notifier.h"
raven_ipc_ns::Notifier gNotifier(raven_ipc_ns::Notifier::Conduct::StopOnFailure);

int main(int argc, char* argv[]) {
  try {
#ifdef _WIN32
    SetConsoleCtrlHandler((PHANDLER_ROUTINE)CtrlHandler, TRUE);
#endif
    initICUData();
    atexit(&cleanup);

    Initializer runner(argc, argv, ToolType::EXTENSION);

    if (char const* p = std::getenv("GLOG_log_dir")) {
      FLAGS_log_dir = p;
    }

    if (char const* p = std::getenv("GLOG_minloglevel")) {
      FLAGS_minloglevel = std::atoi(p);
    }

#ifdef _DEBUG
    if (FLAGS_logtostderr) {
      FLAGS_logtostderr = false;
      LOG(WARNING) << "'--logtostderr=true' prevents logging to file";
    }
#endif // _DEBUG

    //Distributed::getCurrentRequestId(); //force link

    auto status = startExtension("lightgrep_mem_extension", "1.0");
    if (!status.ok()) {
      LOG(ERROR) << status.getMessage();
      return -1;
    }

    LOG(INFO) << "lightgrep_mem_extension started";
    gNotifier.notify("lightgrep_mem_extension started");

    runner.waitForShutdown();
    runner.shutdown(0);
  }
  catch (std::exception const& ex) {
    LOG(ERROR) << (AnsiString(typeid(ex).name()) + ": " + ex.what());
    return -1;
  }


  return 0;
}
