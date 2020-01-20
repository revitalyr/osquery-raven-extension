file( GLOB common_SOURCES *.cpp )
include_directories(
  include
)
if (WIN32)
include_directories(
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
)
elseif (UNIX)
include_directories(
  /usr/local/osquery/include
  ../../third-party/boost
)
endif()

add_library( common ${common_SOURCES} )
