file( GLOB lightgrep_wrapper_tests_SOURCES *.cpp )
file( GLOB lightgrep_wrapper_tests_RES *.rc )

if (WIN32)
add_compile_definitions(
    BINARY_FN=\"lightgrep_wrapper.dll\"
)
elseif (UNIX)
add_compile_definitions(
    BINARY_FN=\"lightgrep_wrapper\"
)
endif()

include_directories(
  ..
  ../../common/include
  ../../raven-extension
  ../../../third-party/lightgrep/lightgrep/include
  ../../../third-party/gtest/googletest/googletest/include
  ../../../common/include
  ../../../osquery-3.3.2/osquery/include
  ../../../osquery-3.3.2/osquery
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
)

if (WIN32)
include_directories(
  ../../../third-party/icu/icu/include
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
  C:/ProgramData/chocolatey/lib/rapidjson/local/include
  C:/ProgramData/chocolatey/lib/gflags-dev/local/include
  C:/ProgramData/chocolatey/lib/glog/local/include
  C:/ProgramData/chocolatey/lib/openssl/local/include
)
link_directories(
  ../../../osquery-3.3.2/osquery/build/windows10/osquery/$(Configuration)
  ../../../third-party/gtest/googletest/googletest/msvc/2019/gtest/$(Platform)-$(Configuration)
  ../../../third-party/lightgrep/$(Platform)/$(Configuration)
  ../../../third-party/icu/icu/lib64
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/lib
)
ENABLE_LANGUAGE(RC)
elseif (UNIX)
include_directories(
  ../../../third-party/icu/icu/source/common
  /usr/local/osquery/include
)
link_directories(
  ../../../third-party/gtest/googletest/build/googlemock/gtest
  ../../../third-party/lightgrep/lightgrep/src/lib/.libs
  ../../../third-party/icu/icu/source/linux_build/lib
  ../../../osquery-3.3.2/osquery/build/linux/osquery
  /usr/local/osquery/lib
)
endif()

add_executable( lightgrep_wrapper_tests ${lightgrep_wrapper_tests_SOURCES} ${lightgrep_wrapper_tests_RES} )

target_link_libraries( lightgrep_wrapper_tests
  common
  osquery
  gtest$<$<CONFIG:Debug>:d>
  lightgrep
  icuuc$<$<CONFIG:Debug>:d>
)

if (WIN32)
target_link_options(lightgrep_wrapper_tests PRIVATE /ignore:4099)

target_link_libraries( lightgrep_wrapper_tests
  icudt
  libboost_system-mt-s$<$<CONFIG:Debug>:gd>
  libboost_filesystem-mt-s$<$<CONFIG:Debug>:gd>
  libboost_chrono-mt-s$<$<CONFIG:Debug>:gd>
  libboost_thread-mt-s$<$<CONFIG:Debug>:gd>
  libboost_context-mt-s$<$<CONFIG:Debug>:gd>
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
target_link_libraries( lightgrep_wrapper_tests
  icudata
  boost_system-mt
  boost_chrono-mt
  boost_context-mt
  boost_filesystem-mt
  boost_thread-mt
  boost_locale-mt
  glog
  gflags
  thrift
  pthread
  dl
)
endif()
