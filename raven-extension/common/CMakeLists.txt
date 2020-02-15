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
  "${OSQUERY_OUTDIR}/third-party/gflags/gflags_2.2.1_${OS}-x86_64_header_dir/include"
)
endif()

add_library( common ${common_SOURCES} )
