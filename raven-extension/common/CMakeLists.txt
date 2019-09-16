file( GLOB common_SOURCES *.cpp )
include_directories(
  include
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
)
if (UNIX)
include_directories(
  /usr/local/osquery/include
)
endif()

add_library( common ${common_SOURCES} )
