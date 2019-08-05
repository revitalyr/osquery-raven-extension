file( GLOB common_SOURCES *.cpp )
include_directories(
  include
)
if (WIN32)
include_directories(
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
)
endif (WIN32)
add_library( common ${common_SOURCES} )
set_property(TARGET common PROPERTY CXX_STANDARD 14)