file( GLOB lightgrep_wrapper_SOURCES *.cpp )

if (WIN32)
  link_directories(
    ../../third-party/lightgrep/$(Platform)/$(Configuration)
    ../../third-party/icu/icu/lib64
  )
elseif (UNIX)
  link_directories(
    /usr/local/osquery/lib
    ../../third-party/lightgrep/lightgrep/src/lib/.libs
    ../../third-party/icu/icu/source/linux_build/lib
  )
endif()

add_library( lightgrep_wrapper ${lightgrep_wrapper_SOURCES} )

include_directories(
  ../common/include
  ../../third-party/icu/icu/include
  ../../third-party/lightgrep/lightgrep/include
)

if (UNIX)
  include_directories(
    /usr/local/osquery/include
  )
endif()
