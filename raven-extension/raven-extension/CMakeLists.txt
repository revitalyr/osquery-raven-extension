file( GLOB extension_SOURCES *.cpp )
file( GLOB extension_RES *.rc )

include_directories(
  ../common/include
  ../lightgrep-wrapper
  ../../third-party/icu/icu/include
  ../../third-party/lightgrep/lightgrep/include
  ../../osquery-3.3.2/osquery/include
  ../../osquery-3.3.2/osquery
)

if (WIN32)
include_directories(
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
  C:/ProgramData/chocolatey/lib/rapidjson/local/include
  C:/ProgramData/chocolatey/lib/gflags-dev/local/include
  C:/ProgramData/chocolatey/lib/glog/local/include
)

link_directories(
  ${CMAKE_CURRENT_SOURCE_DIR}/../../osquery-3.3.2/osquery/build/windows10/osquery/RelWithDebInfo
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/lib
)
endif (WIN32)

ENABLE_LANGUAGE(RC)
add_executable( lightgrep_mem_extension ${extension_SOURCES} ${extension_RES} )
set_property(TARGET lightgrep_mem_extension PROPERTY CXX_STANDARD 14)

target_link_libraries( lightgrep_mem_extension common
  osquery
  libboost_atomic-mt-s
  libboost_chrono-mt-s
  libboost_context-mt-s
  libboost_date_time-mt-s
  libboost_filesystem-mt-s
  libboost_locale-mt-s
  libboost_log-mt-s
  libboost_log_setup-mt-s
  libboost_regex-mt-s
  libboost_serialization-mt-s
  libboost_system-mt-s
  libboost_thread-mt-s
  libboost_wserialization-mt-s
)

if (WIN32)
target_link_libraries( lightgrep_mem_extension
  C:/ProgramData/chocolatey/lib/glog/local/lib/glog.lib
  C:/ProgramData/chocolatey/lib/thrift-dev/local/lib/thriftmt.lib
  C:/ProgramData/chocolatey/lib/gflags-dev/local/lib/gflags_static.lib
  C:/ProgramData/chocolatey/lib/openssl/local/lib/ssleay32.lib
  C:/ProgramData/chocolatey/lib/openssl/local/lib/libeay32.lib
  Version.lib
  Netapi32.lib
  wbemuuid.lib
)
endif (WIN32)