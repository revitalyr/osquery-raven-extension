file( GLOB extension_SOURCES *.cpp )
file( GLOB extension_RES *.rc )

if (UNIX)
  list(REMOVE_ITEM extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/ram_dump.cpp)
endif()

if (WIN32)
add_compile_definitions(
    BINARY_FN=\"lightgrep_mem_extension\"
    DUMP_PROCESS="memkeeper.exe"
)
elseif (UNIX)
add_compile_definitions(
    BINARY_FN=\"lightgrep_wrapper\"
    DUMP_PROCESS="memkeeper"
)
endif()

include_directories(
  ../common/include
  ../lightgrep-wrapper
  ../../osquery-3.3.2/osquery/include
  ../../osquery-3.3.2/osquery
  ../../osquery-3.3.2/osquery/third-party/sqlite3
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
  C:/ProgramData/chocolatey/lib/thrift-dev/local/include
  C:/ProgramData/chocolatey/lib/sqlite3/local/include
)
elseif (UNIX)
include_directories(
  ../../third-party/icu/icu/source/common
  /usr/local/osquery/include
)
endif()

if (WIN32)
link_directories(
  ../../third-party/lightgrep/$(Platform)/$(Configuration)
  ../../third-party/icu/icu/lib64
  ../../osquery-3.3.2/osquery/build/windows10/osquery/$(Configuration)
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/lib
  C:/ProgramData/chocolatey/lib/openssl/local/lib
)
ENABLE_LANGUAGE(RC)

elseif (UNIX)
link_directories(
  ../../third-party/lightgrep/lightgrep/src/lib/.libs
  ../../third-party/icu/icu/source/linux_build/lib
  ../../third-party/zlib/zlib
  ../../osquery-3.3.2/osquery/build/linux/osquery
  /usr/local/osquery/lib
)
endif()

add_executable( lightgrep_mem_extension ${extension_SOURCES} ${extension_RES} )

target_link_libraries( lightgrep_mem_extension
  common
  osquery
)

if (WIN32)
target_link_options(lightgrep_wrapper_tests PRIVATE /ignore:4099)

target_link_libraries( lightgrep_mem_extension
  libboost_system-mt-s$<$<CONFIG:Debug>:gd>
  libboost_filesystem-mt-s$<$<CONFIG:Debug>:gd>
  libboost_chrono-mt-s$<$<CONFIG:Debug>:gd>
  libboost_thread-mt-s$<$<CONFIG:Debug>:gd>
  libboost_context-mt-s$<$<CONFIG:Debug>:gd>
  libboost_iostreams-mt-s$<$<CONFIG:Debug>:gd>
  C:/ProgramData/chocolatey/lib/glog/local/lib/glog$<$<CONFIG:Debug>:_dbg>.lib
  C:/ProgramData/chocolatey/lib/thrift-dev/local/lib/thriftmt$<$<CONFIG:Debug>:d_dbg>.lib
  C:/ProgramData/chocolatey/lib/gflags-dev/local/lib/gflags_static$<$<CONFIG:Debug>:_dbg>.lib
  C:/ProgramData/chocolatey/lib/openssl/local/lib/ssleay32.lib
  C:/ProgramData/chocolatey/lib/openssl/local/lib/libeay32.lib
  Version.lib
  Netapi32.lib
  wbemuuid.lib
  bcrypt.lib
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
  boost_iostreams-mt
  ssl
  crypto
  glog
  gflags
  thrift
  dl
  pthread
  z
)
endif()
