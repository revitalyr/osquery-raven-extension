file( GLOB lightgrep_wrapper_tests_SOURCES *.cpp )
file( GLOB lightgrep_wrapper_tests_RES *.rc )

include_directories(
  ..
  ../../common/include
  ../../raven-extension
  ../../../osquery-3.3.2/osquery/include
  ../../../osquery-3.3.2/osquery
  ../../../third-party/lightgrep/lightgrep/include
  ../../../third-party/gtest/googletest/googletest/include
  ../../../common/include
)
add_compile_definitions(
    BINARY_FN=\"lightgrep_wrapper_tests\"
)

if (WIN32)
include_directories(
  ../../../third-party/boost
  ../../../third-party/icu/icu/include
)
link_directories(
  ../../../third-party/gtest/googletest/googletest/msvc/2019/gtest/x64-Release
  ../../../third-party/boost/lib/win/x64
  ../../../third-party/lightgrep/x64/Release
  ../../../third-party/icu/icu/lib64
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
  gtest
  lightgrep
  icuuc
)

if (WIN32)
target_link_libraries( lightgrep_wrapper_tests
  icudt
  libboost_system-mt-s-x64
  libboost_filesystem-mt-s-x64
)
elseif (UNIX)
target_link_libraries( lightgrep_wrapper_tests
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
