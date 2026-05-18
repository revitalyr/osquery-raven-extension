file( GLOB lightgrep_wrapper_SOURCES *.cpp )

include_directories(
  ../common/include
  ${3RDPARTY_DIR}/lightgrep/lightgrep/include
  ${OSQUERY_DIR}/libraries/cmake/source/icu/src/icu4c/source/common
)

if (WIN32)
  link_directories(
    ${3RDPARTY_DIR}/lightgrep/x64/Release
  )
  generate_static_lib_project( lightgrep_wrapper ${lightgrep_wrapper_SOURCES} )
elseif (UNIX)
  link_directories(
    ${3RDPARTY_DIR}/lightgrep/lightgrep/src/lib/.libs
  )
  add_library( lightgrep_wrapper ${lightgrep_wrapper_SOURCES} )
endif()

if (WIN32)
  add_compile_definitions(
    $<$<CONFIG:Debug>:LBT_TRACE_ENABLED>
  )
endif()
