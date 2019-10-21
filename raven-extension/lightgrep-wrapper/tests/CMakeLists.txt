file( GLOB lightgrep_wrapper_tests_SOURCES *.cpp )
file( GLOB lightgrep_wrapper_tests_RES *.rc )

set( lightgrep_wrapper_tests_SOURCES ${lightgrep_wrapper_tests_SOURCES} ../LightGrepBinaryName.cpp )

if (WIN32)
  link_directories(
    ../../../osquery-3.3.2/osquery/build/windows10/osquery/$(Configuration)
    ../../../third-party/gtest/googletest/googletest/msvc/2019/gtest/$(Platform)-$<$<CONFIG:Debug>:Debug>$<$<CONFIG:RelWithDebInfo>:Release>$<$<CONFIG:Release>:Release>$<$<CONFIG:MinSizeRel>:Release>
    ../../../third-party/lightgrep/$(Platform)/$(Configuration)
    ../../../third-party/icu/icu/lib64
  )
elseif (UNIX)
  link_directories(
    ../../../third-party/gtest/googletest/build/googlemock/gtest
    ../../../third-party/lightgrep/lightgrep/src/lib/.libs
    ../../../third-party/icu/icu/source/linux_build/lib
    ../../../osquery-3.3.2/osquery/build/linux/osquery
    /usr/local/osquery/lib
  )
endif()

add_executable( lightgrep_wrapper_tests ${lightgrep_wrapper_tests_SOURCES} ${lightgrep_wrapper_tests_RES} )

include_directories(
  ..
  ../../common/include
  ../../raven-extension
  ../../../third-party/lightgrep/lightgrep/include
  ../../../third-party/icu/icu/source/i18n
  ../../../third-party/gtest/googletest/googletest/include
  ../../../common/include
  ../../../osquery-3.3.2/osquery/include
  ../../../osquery-3.3.2/osquery
)

if (WIN32)
  add_compile_definitions(
      BINARY_FN=\"lightgrep_wrapper.dll\"
      U_STATIC_IMPLEMENTATION
      $<$<CONFIG:Debug>:LBT_TRACE_ENABLED>
  )
  include_directories(
    ../../../third-party/icu/icu/include
  )

  ENABLE_LANGUAGE(RC)
  target_link_options(lightgrep_wrapper_tests PRIVATE /ignore:4099)

  target_link_libraries( lightgrep_wrapper_tests
    icudt$<$<CONFIG:Debug>:d>
    icuin$<$<CONFIG:Debug>:d>
    icuuc$<$<CONFIG:Debug>:d>
    libboost_system-mt-s$<$<CONFIG:Debug>:gd>
    libboost_filesystem-mt-s$<$<CONFIG:Debug>:gd>
    libboost_chrono-mt-s$<$<CONFIG:Debug>:gd>
    libboost_thread-mt-s$<$<CONFIG:Debug>:gd>
    libboost_context-mt-s$<$<CONFIG:Debug>:gd>
    libboost_iostreams-mt-s$<$<CONFIG:Debug>:gd>
	glog$<$<CONFIG:Debug>:_dbg>.lib
	thriftmt$<$<CONFIG:Debug>:d_dbg>.lib
	gflags_static$<$<CONFIG:Debug>:_dbg>.lib
	ssleay32.lib
	libeay32.lib
    Version.lib
    Netapi32.lib
    wbemuuid.lib
    bcrypt.lib
  )
elseif (UNIX)
  add_compile_definitions(
      BINARY_FN=\"liblightgrep_wrapper.so\"
  )
  include_directories(
    ../../../third-party/icu/icu/source/common
    /usr/local/osquery/include
  )
  target_link_libraries( lightgrep_wrapper_tests
    icudata
    icui18n
    boost_system-mt
    boost_chrono-mt
    boost_context-mt
    boost_filesystem-mt
    boost_thread-mt
    boost_locale-mt
    boost_iostreams-mt
    glog
    gflags
    thrift
    pthread
    dl
    rt
  )
endif()

target_link_libraries( lightgrep_wrapper_tests
  common
  osquery
  gtest$<$<CONFIG:Debug>:d>
  lightgrep
  icuuc$<$<CONFIG:Debug>:d>
)
