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
    ${3RDPARTY_DIR}/lightgrep/build
    ${3RDPARTY_DIR}/icu/icu/source/linux_build/lib
    ${3RDPARTY_DIR}/bulk_extractor/be_api/build/
    ${3RDPARTY_DIR}/bulk_extractor/${OSS}/x64
    ${OSQUERY_OUTDIR}/osquery/.lib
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
  ${OSQUERY_DIR}/osquery/core

  ${3RDPARTY_DIR}/lightgrep/lightgrep/include
  ${3RDPARTY_DIR}/bulk_extractor/be_api
)

if (WIN32)
  include_directories(
    ${OSQUERY_OUTDIR}/.include
    ${3RDPARTY_DIR}/tsk/src
    ${3RDPARTY_DIR}/icu/icu/include
    ${OSQUERY_DIR}/third-party/boost
    ${OSQUERY_OUTDIR}/third-party/gflags/gflags_2.2.1_${OS}-x86_64_header_dir/include
    ${OSQUERY_OUTDIR}/third-party/openssl/openssl_1.0.2o_${OS}-x86_64_header_dir/include
    ${OSQUERY_OUTDIR}/third-party/sqlite/sqlite_include_dir/include
    ${OSQUERY_OUTDIR}/third-party/googletest/gtest_include_dir/include
    ${OSQUERY_OUTDIR}/third-party/rapidjson/rapidjson_1.1.0-1a825d24_${OS}-x86_64_header_dir/include
  )
elseif (UNIX)
  include_directories(
    ${OSQUERY_OUTDIR}/ns_osquery_core_plugins
    ${OSQUERY_OUTDIR}/ns_osquery_utils_system_systemutils
    ${OSQUERY_OUTDIR}/ns_osquery_logger
    ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/include
    ${OSQUERY_OUTDIR}/openssl/openssl-prefix/src/openssl/include
    ${OSQUERY_DIR}/libraries/cmake/source/sqlite/src/src
    ${OSQUERY_OUTDIR}/libs/src/patched-source/googletest/src/googletest/include
    ${OSQUERY_DIR}/libraries/cmake/source/rapidjson/src/include
  )
endif()

target_link_libraries( lightgrep_mem_extension
  lightgrep_wrapper
  common
  common_gen_cpp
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
    "${OSQUERY_OUTDIR}/.lib/libcore.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libdistributed.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libutility_table.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libdevtools.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libdata_logger.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libcore_sql.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libjson.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libextensions.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libimpl_thrift.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libsql.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libparsers.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libregistry.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libdatabase.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libinfo.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libconfig.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libdispatcher.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libevents.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libevents_registry.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libprocess.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libenv.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/liberrno.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libtime.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libtables.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libnumeric_monitoring.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libdispatcher.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libextensions_interface.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libconversions.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libosquery-cpp2.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libhashing.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libstatus.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libsystem_table.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libosquery_filesystem.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libplugins.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libsqlite.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libutils.${LIBEXT}"
    "${OSQUERY_OUTDIR}/.lib/libtsk.${LIBEXT}"
    lightgrep
    "${3RDPARTY_DIR}/tsk/x64/Release/libtsk.lib"
    be_api
    ${3RDPARTY_DIR}/bulk_extractor/x64/Release/bulk_extractor.lib
    ${3RDPARTY_DIR}/bulk_extractor/pthreads/VS/x64/Release/pthread.lib
    ${3RDPARTY_DIR}/bulk_extractor/libtre/win32/bin/x64_MSVC2010.Release/libtre_lib.2010.lib
    ${3RDPARTY_DIR}/bulk_extractor/zlib/contrib/vstudio/vc14/x64/ZlibStatRelease/zlibstat.lib
    libboost_system-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_filesystem-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_chrono-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_thread-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_context-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_iostreams-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_locale-mt-s$<$<CONFIG:Debug>:gd>-x64
    icuuc$<$<CONFIG:Debug>:d>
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
    ${GROUP_START}
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_core.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_distributed.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_utils.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_devtools.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_logger_datalogger.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_core_sql.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_extensions.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_sql.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_registry.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_database.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_config.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_dispatcher.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_events.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_events_eventsregistry.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_process.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_numericmonitoring.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_extensions_extensionsinterface.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_hashing.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_tables_system_systemtable.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_filesystem.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_core_plugins.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_utils_system_time.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_utils_info.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_utils_json.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_extensions_thrift_osquerycpp2.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_extensions_implthrift.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_utils_system_env.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_utils_conversions.${LIBEXT}"
    "${OSQUERY_OUTDIR}/osquery/.lib/libosquery_utils_status.${LIBEXT}"
    "${OSQUERY_OUTDIR}/plugins/config/parsers/libplugins_config_parsers.${LIBEXT}"
    ${GROUP_END}
    thirdparty_boost_chrono
    thirdparty_boost_context
    thirdparty_boost_filesystem
    thirdparty_boost_locale
    thirdparty_boost_regex
    thirdparty_boost_exception
    thirdparty_boost_thread
    thirdparty_boost_iostreams
    ${OSQUERY_OUTDIR}/libs/src/icu/icu_host/lib/libicuuc.a
    ${OSQUERY_OUTDIR}/libs/src/icu/icu_host/lib/libicudata.a
    ${OSQUERY_OUTDIR}/libs/src/icu/icu_host/lib/libicui18n.a
    ${OSQUERY_OUTDIR}/openssl/openssl-prefix/src/openssl/libssl.a
    ${OSQUERY_OUTDIR}/openssl/openssl-prefix/src/openssl/libcrypto.a
    ${OSQUERY_OUTDIR}/libs/src/glog/submodule/libglog.a
    ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/libgflags.a
    ${OSQUERY_OUTDIR}/libs/src/sqlite/src/libthirdparty_sqlite.a
    ${OSQUERY_OUTDIR}/libs/src/thrift/libthirdparty_thrift.a
    bulkextractor
    lightgrep
    be_api
    dl
    pthread
    z
  )
endif()
if (UNIX AND NOT APPLE)
  include_directories(
    ${OSQUERY_DIR}/libraries/cmake/source/sleuthkit/src
    ${OSQUERY_DIR}/libraries/cmake/source/sleuthkit/config
  )
  target_link_libraries( lightgrep_mem_extension
    ${OSQUERY_OUTDIR}/libs/src/sleuthkit/libthirdparty_sleuthkit.a
    rt
    unwind
  )
elseif (APPLE)
  include_directories(
    ${OSQUERY_OUTDIR}/libs/fb/sleuthkit/sleuthkit/4.6.1/include
  )
  target_link_libraries( lightgrep_mem_extension
    ${OSQUERY_OUTDIR}/libs/fb/sleuthkit/sleuthkit/4.6.1/lib/libtsk.a
    iconv
    "-framework CoreFoundation"
    "-framework IOKit"
  )
endif()
