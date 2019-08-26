file( GLOB extension_SOURCES *.cpp )
file( GLOB extension_RES *.rc )

if (UNIX)
  list(REMOVE_ITEM extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/ram_dump.cpp)
endif()

include_directories(
  ../common/include
  ../lightgrep-wrapper
  ../../osquery-3.3.2/osquery/include
  ../../osquery-3.3.2/osquery
  ../../third-party/lightgrep/lightgrep/include
)

if (WIN32)
include_directories(
  ../../third-party/icu/icu/include
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
  C:/ProgramData/chocolatey/lib/rapidjson/local/include
  C:/ProgramData/chocolatey/lib/gflags-dev/local/include
  C:/ProgramData/chocolatey/lib/glog/local/include
  C:/ProgramData/chocolatey/lib/openssl/local/include
)
elseif (UNIX)
include_directories(
  ../../third-party/icu/icu/source/common
  ../../osquery-3.3.2/usr/local/osquery/Cellar/boost/1.66.0_300/include
  ../../osquery-3.3.2/usr/local/osquery/Cellar/rapidjson/1.1.0_201/include
  ../../osquery-3.3.2/usr/local/osquery/Cellar/gflags/2.2.1_200/include
  ../../osquery-3.3.2/usr/local/osquery/Cellar/glog/0.3.5_200/include
)
endif()

if (WIN32)
link_directories(
  ../../third-party/lightgrep/x64/Release
  ../../third-party/icu/icu/lib64
  ${CMAKE_CURRENT_SOURCE_DIR}/../../osquery-3.3.2/osquery/build/windows10/osquery/RelWithDebInfo
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/lib
  C:/ProgramData/chocolatey/lib/openssl/local/lib
)
ENABLE_LANGUAGE(RC)

elseif (UNIX)
link_directories(
  ../../third-party/lightgrep/lightgrep/src/lib/.libs
  ../../third-party/icu/icu/source/linux_build/lib
  ../../osquery-3.3.2/usr/local/osquery/lib
  ../../osquery-3.3.2/osquery/build/linux/osquery
)
endif()

add_executable( lightgrep_mem_extension ${extension_SOURCES} ${extension_RES} )
set_property(TARGET lightgrep_mem_extension PROPERTY CXX_STANDARD 14)

target_link_libraries( lightgrep_mem_extension
  common
  osquery
)

if (WIN32)
target_link_libraries( lightgrep_mem_extension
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
  C:/ProgramData/chocolatey/lib/glog/local/lib/glog.lib
  C:/ProgramData/chocolatey/lib/thrift-dev/local/lib/thriftmt.lib
  C:/ProgramData/chocolatey/lib/gflags-dev/local/lib/gflags_static.lib
  C:/ProgramData/chocolatey/lib/openssl/local/lib/ssleay32.lib
  C:/ProgramData/chocolatey/lib/openssl/local/lib/libeay32.lib
  Version.lib
  Netapi32.lib
  wbemuuid.lib
)
elseif (UNIX)
target_link_libraries( lightgrep_mem_extension
  boost_atomic-mt
  boost_chrono-mt
  boost_context-mt
  boost_date_time-mt
  boost_filesystem-mt
  boost_locale-mt
  boost_log-mt
  boost_log_setup-mt
  boost_regex-mt
  boost_serialization-mt
  boost_system-mt
  boost_thread-mt
  boost_wserialization-mt
  glog
  gflags
  thrift
  dl
  pthread
)
endif()
