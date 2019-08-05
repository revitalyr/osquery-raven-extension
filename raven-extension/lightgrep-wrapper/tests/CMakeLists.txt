file( GLOB lightgrep_wrapper_tests_SOURCES *.cpp )
file( GLOB lightgrep_wrapper_tests_RES *.rc )

include_directories(
  ..
  ../../common/include
  ../../raven-extension
  ../../../third-party/icu/icu/include
  ../../../third-party/lightgrep/lightgrep/include
  ../../../third-party/gtest/googletest/googletest/include
  ../../../common/include
)

if (WIN32)
include_directories(
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
)

link_directories(
  ../../../third-party/gtest/googletest/googletest/msvc/2019/gtest/x64-Release
  ../../../third-party/boost/lib/win/x64
  ../../../third-party/lightgrep/x64/Release
  ../../../third-party/icu/icu/lib64
)
endif (WIN32)

ENABLE_LANGUAGE(RC)
add_executable( lightgrep_wrapper_tests ${lightgrep_wrapper_tests_SOURCES} ${lightgrep_wrapper_tests_RES} )
set_property(TARGET lightgrep_wrapper_tests PROPERTY CXX_STANDARD 14)

target_link_libraries( lightgrep_wrapper_tests
  common
  gtest
  lightgrep
  icuuc
  icudt
  libboost_system-mt-s-x64
  libboost_filesystem-mt-s-x64
)
