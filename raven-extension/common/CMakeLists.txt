file( GLOB common_SOURCES *.cpp )
include_directories(
  include
)
if (WIN32)
include_directories(
  ${OSQUERY_DIR}/third-party/boost
)
elseif (UNIX)
include_directories(
  ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/include
)
endif()

add_library( common ${common_SOURCES} )
