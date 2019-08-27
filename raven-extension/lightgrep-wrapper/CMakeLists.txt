file( GLOB lightgrep_wrapper_SOURCES *.cpp )

include_directories(
  ../common/include
  ../../third-party/boost
  ../../third-party/icu/icu/include
  ../../third-party/lightgrep/lightgrep/include
  ../../third-party/gtest/googletest/googletest/include
)
if (UNIX)
include_directories(
  ../../osquery-3.3.2/usr/local/osquery/include
)
endif()

if (WIN32)
link_directories(
  ../../third-party/boost/lib/win/x64
  ../../third-party/lightgrep/x64/Release
  ../../third-party/icu/icu/lib64
)
elseif (UNIX)
link_directories(
  ../../third-party/boost/lib/lin/x64
  ../../third-party/lightgrep/lightgrep/src/lib/.libs
  ../../third-party/icu/icu/source/linux_build/lib
)
endif()


add_library( lightgrep_wrapper SHARED ${lightgrep_wrapper_SOURCES} )
set_property(TARGET lightgrep_wrapper PROPERTY CXX_STANDARD 14)

target_link_libraries( lightgrep_wrapper
  common
  lightgrep
  icuuc
)

if (WIN32)
target_link_libraries( lightgrep_wrapper
  icudt
  C:/ProgramData/chocolatey/lib/openssl/local/lib/ssleay32.lib
  C:/ProgramData/chocolatey/lib/openssl/local/lib/libeay32.lib
)
elseif (UNIX)
target_link_libraries( lightgrep_wrapper
  icudata
)
endif()
