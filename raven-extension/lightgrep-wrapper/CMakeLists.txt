file( GLOB lightgrep_wrapper_SOURCES *.cpp )

include_directories(
  ../common/include
  ../../third-party/icu/icu/include
  ../../third-party/lightgrep/lightgrep/include
  ../../third-party/gtest/googletest/googletest/include
)

if (WIN32)
include_directories(
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
)

link_directories(
  ../../third-party/boost/lib/win/x64
  ../../third-party/lightgrep/x64/Release
  ../../third-party/icu/icu/lib64
)
endif (WIN32)

add_library( lightgrep_wrapper SHARED ${lightgrep_wrapper_SOURCES} )
set_property(TARGET lightgrep_wrapper PROPERTY CXX_STANDARD 14)

target_link_libraries( lightgrep_wrapper common
  lightgrep
  icuuc
  icudt
)