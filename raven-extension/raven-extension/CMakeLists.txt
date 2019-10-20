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
  link_directories(
    ../../third-party/lightgrep/lightgrep/src/lib/.libs
    ../../third-party/icu/icu/source/linux_build/lib
    ../../third-party/zlib/zlib
    /usr/local/osquery/lib
  )
endif()
if (UNIX AND NOT APPLE)
  link_directories(
    ../../osquery-3.3.2/osquery/build/linux/osquery
  )
elseif (APPLE)
  link_directories(
    ../../osquery-3.3.2/osquery/build/darwin/osquery
  )
endif()

if (UNIX AND NOT APPLE)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/lin/ram_dump.cpp)
elseif (APPLE)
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
    lightgrep
    libboost_system${BOOST_SUFFIX}-s$<$<CONFIG:Debug>:gd>
    libboost_filesystem${BOOST_SUFFIX}-s$<$<CONFIG:Debug>:gd>
    libboost_chrono${BOOST_SUFFIX}-s$<$<CONFIG:Debug>:gd>
    libboost_thread${BOOST_SUFFIX}-s$<$<CONFIG:Debug>:gd>
    libboost_context${BOOST_SUFFIX}-s$<$<CONFIG:Debug>:gd>
    libboost_iostreams${BOOST_SUFFIX}-s$<$<CONFIG:Debug>:gd>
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
  if (NOT APPLE)
    set(BOOST_SUFFIX "-mt")
  endif()
  add_compile_definitions(
      $<$<CONFIG:RelWithDebInfo>:DUMP_PROCESS="memkeeper">
  )
  include_directories(
    ../../third-party/icu/icu/source/common
  )
  target_link_libraries( lightgrep_mem_extension
    boost_atomic${BOOST_SUFFIX}
    boost_chrono${BOOST_SUFFIX}
    boost_context${BOOST_SUFFIX}
    boost_date_time${BOOST_SUFFIX}
    boost_filesystem${BOOST_SUFFIX}
    boost_locale${BOOST_SUFFIX}
    boost_log${BOOST_SUFFIX}
    boost_log_setup${BOOST_SUFFIX}
    boost_regex${BOOST_SUFFIX}
    boost_serialization${BOOST_SUFFIX}
    boost_system${BOOST_SUFFIX}
    boost_thread${BOOST_SUFFIX}
    boost_wserialization${BOOST_SUFFIX}
    boost_iostreams${BOOST_SUFFIX}
    icudata
    ssl
    crypto
    glog
    gflags
    thrift
    dl
    pthread
    z
  )
endif()
if (UNIX AND NOT APPLE)
  target_link_libraries( lightgrep_mem_extension
    lightgrep
    rt
  )
elseif (APPLE)
  target_link_libraries( lightgrep_mem_extension
    lightgrepint
  )
endif()

target_link_libraries( lightgrep_mem_extension
  common
  lightgrep_wrapper
  icuuc$<$<CONFIG:Debug>:d>
  osquery
)
