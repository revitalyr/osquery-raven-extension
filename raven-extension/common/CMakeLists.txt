file( GLOB common_SOURCES *.cpp )
include_directories(
  include
)
if (WIN32)
  generate_static_lib_project(common ${common_SOURCES})
elseif (UNIX)
  include_directories(
    ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/include
  )
  add_library( common ${common_SOURCES} )
endif()
