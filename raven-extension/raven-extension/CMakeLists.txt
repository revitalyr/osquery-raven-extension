file( GLOB extension_SOURCES *.cpp )
file( GLOB extension_RES *.rc )

if (WIN32)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/win/ram_dump.cpp)

  link_directories(
    ../../third-party/lightgrep/$(Platform)/$(Configuration)
    ../../third-party/bulk_extractor/be_api/$(Platform)/Release
    ../../third-party/icu/icu/lib64
    ../../osquery-3.3.2/osquery/build/windows10/osquery/$(Configuration)
  )
elseif (UNIX)
  link_directories(
    ../../third-party/lightgrep/lightgrep/src/lib/.libs
    ../../third-party/icu/icu/source/linux_build/lib
    ../../third-party/bulk_extractor/be_api/build/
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
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/mac/ram_dump.cpp)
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
  ../../third-party/bulk_extractor/be_api
  ../../third-party/tsk/src
  ../../third-party/boost
)

if (WIN32)
  add_compile_definitions(
      $<$<CONFIG:RelWithDebInfo>:DUMP_PROCESS="memkeeper.exe">
  )
  include_directories(
    ../../third-party/icu/icu/include
  )

  ENABLE_LANGUAGE(RC)
  target_link_options(lightgrep_mem_extension PRIVATE /ignore:4099)

  target_link_libraries( lightgrep_mem_extension
    lightgrep
    be_api.lib
    libboost_system-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_filesystem-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_chrono-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_thread-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_context-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_iostreams-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_locale-mt-s$<$<CONFIG:Debug>:gd>-x64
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
  )
  target_link_libraries( lightgrep_mem_extension
    boost_atomic
    boost_chrono
    boost_context
    boost_date_time
    boost_filesystem
    boost_locale
    boost_log
    boost_log_setup
    boost_regex
    boost_serialization
    boost_system
    boost_thread
    boost_wserialization
    boost_iostreams
    icudata
    ssl
    crypto
    glog
    gflags
    thrift
    dl
    pthread
    z
    be_api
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
    "-framework CoreFoundation"
    "-framework IOKit"
  )
endif()

target_link_libraries( lightgrep_mem_extension
  common
  common_gen_cpp
  lightgrep_wrapper
  icuuc$<$<CONFIG:Debug>:d>
  osquery
)
