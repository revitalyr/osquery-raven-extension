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

add_library( lightgrep_wrapper SHARED ${lightgrep_wrapper_SOURCES} )

include_directories(
  ../common/include
  ../../third-party/icu/icu/include
  ../../third-party/lightgrep/lightgrep/include
)

if (WIN32)
  add_compile_definitions(
      BINARY_FN=\"lightgrep_wrapper.dll\"
	  $<$<CONFIG:Debug>:LBT_TRACE_ENABLED>
  )
  target_link_libraries( lightgrep_wrapper
    icudt$<$<CONFIG:Debug>:d>
    ssleay32.lib
    libeay32.lib
    libboost_iostreams-mt-s$<$<CONFIG:Debug>:gd>
  )
elseif (UNIX)
  add_compile_definitions(
      BINARY_FN=\"liblightgrep_wrapper.so\"
  )
  include_directories(
    /usr/local/osquery/include
  )
  target_link_libraries( lightgrep_wrapper
    dl
    icudata
    boost_system-mt
    pthread
  )
endif()

target_link_libraries( lightgrep_wrapper
  common
  lightgrep
  icuuc$<$<CONFIG:Debug>:d>
)

