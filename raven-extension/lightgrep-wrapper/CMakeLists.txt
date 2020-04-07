file( GLOB lightgrep_wrapper_SOURCES *.cpp )

if (WIN32)
  link_directories(
    ${3RDPARTY_DIR}/lightgrep/$(Platform)/$(Configuration)
    ${3RDPARTY_DIR}/icu/icu/lib64
  )
elseif (UNIX)
  link_directories(
    ${3RDPARTY_DIR}/lightgrep/lightgrep/src/lib/.libs
    ${3RDPARTY_DIR}/icu/icu/source/linux_build/lib
  )
endif()

add_library( lightgrep_wrapper ${lightgrep_wrapper_SOURCES} )

include_directories(
  ../common/include
  ${3RDPARTY_DIR}/lightgrep/lightgrep/include
  ${OSQUERY_DIR}/third-party/boost
)

if (WIN32)
  add_compile_definitions(
    $<$<CONFIG:Debug>:LBT_TRACE_ENABLED>
  )
  include_directories(
    ${3RDPARTY_DIR}/icu/icu/include
  )
elseif (UNIX)
  include_directories(
    ${OSQUERY_OUTDIR}/libs/src/icu/icu_host/include
  )
endif()
