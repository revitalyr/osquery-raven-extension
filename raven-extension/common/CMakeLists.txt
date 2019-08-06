file( GLOB common_SOURCES *.cpp )
include_directories(
  include
  ../../third-party/boost
)
add_library( common ${common_SOURCES} )
set_property(TARGET common PROPERTY CXX_STANDARD 14)