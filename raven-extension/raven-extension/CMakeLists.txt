file( GLOB extension_SOURCES *.cpp )
file( GLOB extension_RES *.rc )

if (WIN32)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/win/ram_dump.cpp)

  link_directories(
    ${3RDPARTY_DIR}/lightgrep/$(Platform)/$(Configuration)
    ${3RDPARTY_DIR}/bulk_extractor/be_api/$(Platform)/Release
    ${3RDPARTY_DIR}/icu/icu/lib64
  )
elseif (UNIX)
  link_directories(
    ${3RDPARTY_DIR}/lightgrep/lightgrep/src/lib/.libs
    ${3RDPARTY_DIR}/icu/icu/source/linux_build/lib
    ${3RDPARTY_DIR}/bulk_extractor/be_api/build/
    ${3RDPARTY_DIR}/zlib/zlib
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

  ${OSQUERY_DIR}
  ${OSQUERY_DIR}/osquery/include
  "${OSQUERY_OUTDIR}/osquery/core/plugins/plugins#header-mode-symlink-tree-only,headers"
  "${OSQUERY_OUTDIR}/osquery/utils/system/system_utils#headers,windows-x86_64"
  "${OSQUERY_OUTDIR}/osquery/logger/logger#header-mode-symlink-tree-only,headers"

  ${3RDPARTY_DIR}/lightgrep/lightgrep/include
  ${3RDPARTY_DIR}/bulk_extractor/be_api
  ${3RDPARTY_DIR}/tsk/src
  ${OSQUERY_DIR}/third-party/boost

  ${OSQUERY_OUTDIR}/third-party/gflags/gflags_2.2.1_windows-x86_64_header_dir/include
  ${OSQUERY_OUTDIR}/third-party/openssl/openssl_1.0.2o_windows-x86_64_header_dir/include
  ${OSQUERY_OUTDIR}/third-party/sqlite/sqlite_include_dir/include
  ${OSQUERY_OUTDIR}/third-party/googletest/gtest_include_dir/include
  ${OSQUERY_OUTDIR}/third-party/rapidjson/rapidjson_1.1.0-1a825d24_windows-x86_64_header_dir/include
)

if (WIN32)
  add_compile_definitions(
      $<$<CONFIG:RelWithDebInfo>:DUMP_PROCESS="memkeeper.exe">
  )
  include_directories(
    ${3RDPARTY_DIR}/icu/icu/include
  )

  ENABLE_LANGUAGE(RC)
  target_link_options(lightgrep_mem_extension PRIVATE /ignore:4099)

  target_link_libraries( lightgrep_mem_extension
    "${OSQUERY_OUTDIR}/osquery/core/core#static,windows-x86_64/libcore.lib"
    "${OSQUERY_OUTDIR}/osquery/core/sql/core_sql#static,windows-x86_64/libcore_sql.lib"
    "${OSQUERY_OUTDIR}/osquery/utils/json/json#static,windows-x86_64/libjson.lib"
    "${OSQUERY_OUTDIR}/osquery/extensions/extensions#static,windows-x86_64/libextensions.lib"
    "${OSQUERY_OUTDIR}/osquery/extensions/impl_thrift#static,windows-x86_64/libimpl_thrift.lib"
    "${OSQUERY_OUTDIR}/osquery/sql/sql#static,windows-x86_64/libsql.lib"
    "${OSQUERY_OUTDIR}/plugins/config/parsers/parsers#static,windows-x86_64/libparsers.lib"
    "${OSQUERY_OUTDIR}/osquery/registry/registry#static,windows-x86_64/libregistry.lib"
    "${OSQUERY_OUTDIR}/osquery/database/database#static,windows-x86_64/libdatabase.lib"
    "${OSQUERY_OUTDIR}/osquery/utils/info/info#static,windows-x86_64/libinfo.lib"
    "${OSQUERY_OUTDIR}/osquery/config/config#static,windows-x86_64/libconfig.lib"
    "${OSQUERY_OUTDIR}/osquery/logger/data_logger#static,windows-x86_64/libdata_logger.lib"
    "${OSQUERY_OUTDIR}/osquery/dispatcher/dispatcher#static,windows-x86_64/libdispatcher.lib"
    "${OSQUERY_OUTDIR}/osquery/events/events#static,windows-x86_64/libevents.lib"
    "${OSQUERY_OUTDIR}/osquery/events/events_registry#static,windows-x86_64/libevents_registry.lib"
    "${OSQUERY_OUTDIR}/osquery/process/process#static,windows-x86_64/libprocess.lib"
    "${OSQUERY_OUTDIR}/osquery/utils/system/env#static,windows-x86_64/libenv.lib"
    "${OSQUERY_OUTDIR}/osquery/utils/system/time#static,windows-x86_64/libtime.lib"
    "${OSQUERY_OUTDIR}/osquery/numeric_monitoring/numeric_monitoring#static,windows-x86_64/libnumeric_monitoring.lib"
    "${OSQUERY_OUTDIR}/osquery/dispatcher/dispatcher#static,windows-x86_64/libdispatcher.lib"
    "${OSQUERY_OUTDIR}/osquery/distributed/distributed#static,windows-x86_64/libdistributed.lib"
    "${OSQUERY_OUTDIR}/osquery/extensions/extensions_interface#static,windows-x86_64/libextensions_interface.lib"
    "${OSQUERY_OUTDIR}/osquery/utils/conversions/conversions#static,windows-x86_64/libconversions.lib"
    "${OSQUERY_OUTDIR}/osquery/extensions/thrift/osquery-cpp2#static,windows-x86_64/libosquery-cpp2.lib"
    "${OSQUERY_OUTDIR}/osquery/hashing/hashing#static,windows-x86_64/libhashing.lib"
    "${OSQUERY_OUTDIR}/osquery/utils/status/status#static,windows-x86_64/libstatus.lib"
    "${OSQUERY_OUTDIR}/third-party/sqlite/sqlite#static,windows-x86_64/libsqlite.lib"
    "${OSQUERY_OUTDIR}/osquery/tables/system/system_table#static,windows-x86_64/libsystem_table.lib"
    "${OSQUERY_OUTDIR}/osquery/filesystem/osquery_filesystem#static,windows-x86_64/libosquery_filesystem.lib"
    "${OSQUERY_OUTDIR}/osquery/core/plugins/plugins#static,windows-x86_64/libplugins.lib"
    lightgrep
    "${3RDPARTY_DIR}/tsk/x64/Release/libtsk.lib"
    be_api
    libboost_system-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_filesystem-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_chrono-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_thread-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_context-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_iostreams-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_locale-mt-s$<$<CONFIG:Debug>:gd>-x64
    icudt$<$<CONFIG:Debug>:d>
    glog$<$<CONFIG:Debug>:_dbg>
    thriftmt$<$<CONFIG:Debug>:d_dbg>
    "${OSQUERY_OUTDIR}/third-party/gflags/gflags_2.2.1_windows-x86_64_lib/gflags_static.lib_static_lib_file/lib/gflags_static$<$<CONFIG:Debug>:_dbg>.lib"
    "${OSQUERY_OUTDIR}/third-party/openssl/openssl_1.0.2o_windows-x86_64_lib/ssleay32.lib_static_lib_file/lib/ssleay32.lib"
    "${OSQUERY_OUTDIR}/third-party/openssl/openssl_1.0.2o_windows-x86_64_lib/libeay32.lib_static_lib_file/lib/libeay32.lib"
    Version
    Netapi32
    wbemuuid
    bcrypt
  )
elseif (UNIX)
  add_compile_definitions(
      $<$<CONFIG:RelWithDebInfo>:DUMP_PROCESS="memkeeper">
  )
  include_directories(
    ${3RDPARTY_DIR}/icu/icu/source/common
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
)
