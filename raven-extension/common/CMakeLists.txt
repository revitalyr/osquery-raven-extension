file( GLOB common_SOURCES *.cpp )
include_directories(
  include
  ../../third-party/boost
)
if (UNIX)
include_directories(
  /usr/local/osquery/include
)
endif()

add_library( common ${common_SOURCES} )
