file( GLOB lightgrep_wrapper_tests_SOURCES *.cpp )
file( GLOB lightgrep_wrapper_tests_RES *.rc )

include_directories(
  ..
  ../../common/include
  ../../raven-extension
  ../../../third-party/boost
  ../../../third-party/lightgrep/lightgrep/include
  ../../../third-party/gtest/googletest/googletest/include
  ../../../common/include
)

if (WIN32)
include_directories(
  ../../../third-party/icu/icu/include
)
link_directories(
  ../../../third-party/gtest/googletest/googletest/msvc/2019/gtest/x64-Release
  ../../../third-party/boost/lib/win/x64
  ../../../third-party/lightgrep/x64/Release
  ../../../third-party/icu/icu/lib64
)
ENABLE_LANGUAGE(RC)
add_executable( lightgrep_wrapper_tests ${lightgrep_wrapper_tests_RES} )
elseif (UNIX)
include_directories(
  ../../../third-party/icu/icu/source/common
)
link_directories(
  ../../../third-party/gtest/googletest/build/googlemock/gtest
  ../../../third-party/boost/lib/lin/x64
  ../../../third-party/lightgrep/lightgrep/src/lib/.libs
  ../../../third-party/icu/icu/source/linux_build/lib
)
endif()

add_executable( lightgrep_wrapper_tests ${lightgrep_wrapper_tests_SOURCES} )
set_property(TARGET lightgrep_wrapper_tests PROPERTY CXX_STANDARD 14)

target_link_libraries( lightgrep_wrapper_tests
  common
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
  icudata
  boost_system
  boost_filesystem
  boost_thread
  pthread
  dl
)
endif()
