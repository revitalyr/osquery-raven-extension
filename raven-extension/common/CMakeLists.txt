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
  ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/include
)
endif()

add_library( common ${common_SOURCES} )
