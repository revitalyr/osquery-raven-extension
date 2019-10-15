file( GLOB extension_SOURCES *.cpp )
file( GLOB extension_RES *.rc )

if (WIN32)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/win/ram_dump.cpp)

  link_directories(
    ../../third-party/lightgrep/$(Platform)/$(Configuration)

    ../../third-party/icu/icu/lib64
    ../../osquery-3.3.2/osquery/build/windows10/osquery/$(Configuration)
  )
elseif (UNIX)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/lin/ram_dump.cpp)

  link_directories(
    ../../third-party/lightgrep/lightgrep/src/lib/.libs
    ../../third-party/icu/icu/source/linux_build/lib
    ../../third-party/zlib/zlib
    ../../osquery-3.3.2/osquery/build/linux/osquery
    /usr/local/osquery/lib
  )
endif()

add_executable( lightgrep_mem_extension ${extension_SOURCES} ${extension_RES} )

include_directories(
  .
  ../common/include
  ../lightgrep-wrapper
  ../../osquery-3.3.2/osquery/include
  ../../osquery-3.3.2/osquery
  ../../osquery-3.3.2/osquery/third-party/sqlite3
  ../../third-party/lightgrep/lightgrep/include
)

if (WIN32)
  add_compile_definitions(
      DUMP_PROCESS="memkeeper.exe"
  )
  include_directories(
    ../../third-party/icu/icu/include
  )

  ENABLE_LANGUAGE(RC)
  target_link_options(lightgrep_mem_extension PRIVATE /ignore:4099)

  target_link_libraries( lightgrep_mem_extension
    libboost_system-mt-s$<$<CONFIG:Debug>:gd>
    libboost_filesystem-mt-s$<$<CONFIG:Debug>:gd>
    libboost_chrono-mt-s$<$<CONFIG:Debug>:gd>
    libboost_thread-mt-s$<$<CONFIG:Debug>:gd>
    libboost_context-mt-s$<$<CONFIG:Debug>:gd>
    libboost_iostreams-mt-s$<$<CONFIG:Debug>:gd>
    icudt$<$<CONFIG:Debug>:d>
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
      $<$<CONFIG:RelWithDebInfo>:DUMP_PROCESS="memkeeper">
  )
  include_directories(
    ../../third-party/icu/icu/source/common
    /usr/local/osquery/include
  )
  target_link_libraries( lightgrep_mem_extension
    boost_atomic-mt
    boost_chrono-mt
    boost_context-mt
    boost_date_time-mt
    boost_filesystem-mt
    boost_locale-mt
    boost_log-mt
    boost_log_setup-mt
    boost_regex-mt
    boost_serialization-mt
    boost_system-mt
    boost_thread-mt
    boost_wserialization-mt
    boost_iostreams-mt
    icudata
    ssl
    crypto
    glog
    gflags
    thrift
    dl
    pthread
    z
    rt
  )
endif()

target_link_libraries( lightgrep_mem_extension
  common
  lightgrep_wrapper
  lightgrep
  icuuc$<$<CONFIG:Debug>:d>
  osquery
)
