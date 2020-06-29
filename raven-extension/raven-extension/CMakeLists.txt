file( GLOB extension_SOURCES *.cpp )
file( GLOB extension_RES *.rc )

set( OSQUERY_LIBDIR ${OSQUERY_OUTDIR}/osquery)

link_directories(
  ${OSQUERY_LIBDIR}/core/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/distributed/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/utils/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/devtools/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/logger/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/core/sql/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/extensions/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/osquery/sql/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/registry/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/database/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/config/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/dispatcher/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/events/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/process/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/numeric_monitoring/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/hashing/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/tables/system/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/filesystem/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/osquery/sql/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/core/plugins/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/utils/system/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/utils/info/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/utils/json/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/extensions/thrift/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/utils/conversions/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/utils/status/${OSQUERY_CONFIG}
  ${OSQUERY_LIBDIR}/sql/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/sleuthkit/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/glog/submodule/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/sqlite/src/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/thrift/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/sleuthkit/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/plugins/config/parsers/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/openssl/openssl-prefix/src/openssl
  ${OSQUERY_OUTDIR}/libs/src/icu/${OSQUERY_CONFIG}
)

if (WIN32)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/win/ram_dump.cpp
                                ${CMAKE_CURRENT_SOURCE_DIR}/win/windows_events_history.cpp)

  link_directories(
    ${3RDPARTY_DIR}/lightgrep/x64/Release
    ${3RDPARTY_DIR}/bulk_extractor/be_api/x64/Release
  )
elseif (UNIX)
  link_directories(
    ${3RDPARTY_DIR}/lightgrep/build
    ${3RDPARTY_DIR}/bulk_extractor/be_api/build/
    ${3RDPARTY_DIR}/bulk_extractor/${OSS}/x64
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

  ${OSQUERY_OUTDIR}/ns_osquery_core_plugins
  ${OSQUERY_OUTDIR}/ns_osquery_utils_system_systemutils
  ${OSQUERY_OUTDIR}/ns_osquery_logger
  ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/include
  ${OSQUERY_OUTDIR}/openssl/openssl-prefix/src/openssl/include
  ${OSQUERY_DIR}/libraries/cmake/source/sqlite/src/src
  ${OSQUERY_OUTDIR}/libs/src/patched-source/googletest/src/googletest/include
  ${OSQUERY_DIR}/libraries/cmake/source/rapidjson/src/include
  ${OSQUERY_DIR}/libraries/cmake/source/icu/src/icu4c/source/common
  ${OSQUERY_DIR}/libraries/cmake/source/icu/src/icu4c/source/i18n
  ${OSQUERY_DIR}/libraries/cmake/source/sleuthkit/src
)

if (WIN32)
  include_directories(
    win
    ${OSQUERY_OUTDIR}/.include
  )
elseif (UNIX)
  include_directories(
  )
endif()

target_link_libraries( lightgrep_mem_extension
  lightgrep_wrapper
  common
  common_gen_cpp
  thirdparty_boost_chrono
  thirdparty_boost_context
  thirdparty_boost_filesystem
  thirdparty_boost_locale
  thirdparty_boost_regex
  thirdparty_boost_exception
  thirdparty_boost_thread
  thirdparty_boost_iostreams
  thirdparty_sleuthkit
  thirdparty_icu
  glog
  thirdparty_sqlite
  thirdparty_thrift
  thirdparty_sleuthkit
  ${GROUP_START}
  osquery_core
  osquery_distributed
  osquery_utils
  osquery_devtools
  osquery_logger_datalogger
  osquery_core_sql
  osquery_extensions
  osquery_sql
  osquery_registry
  osquery_database
  osquery_config
  osquery_dispatcher
  osquery_events
  osquery_events_eventsregistry
  osquery_process
  osquery_numericmonitoring
  osquery_extensions_extensionsinterface
  osquery_hashing
  osquery_tables_system_systemtable
  osquery_filesystem
  osquery_core_plugins
  osquery_utils_system_time
  osquery_utils_info
  osquery_utils_json
  osquery_extensions_thrift_osquerycpp2
  osquery_extensions_implthrift
  osquery_utils_system_env
  osquery_utils_conversions
  osquery_utils_status
  plugins_config_parsers
  ${GROUP_END}
  libssl.${LIBEXT}
  libcrypto.${LIBEXT}
)

if (WIN32)
  ENABLE_LANGUAGE(RC)
  target_link_options(lightgrep_mem_extension PRIVATE /ignore:4099)

  add_compile_definitions(
    DUMP_PROCESS_NAME="memkeeper.exe"
  )

  target_link_libraries( lightgrep_mem_extension
    lightgrep
    be_api
    osquery_utils_system_errno
    ${3RDPARTY_DIR}/bulk_extractor/x64/Release/bulk_extractor.lib
    ${3RDPARTY_DIR}/bulk_extractor/pthreads/x64/Release/pthread.lib
    ${3RDPARTY_DIR}/bulk_extractor/libtre/x64/Release/libtre_lib.lib
    ${3RDPARTY_DIR}/bulk_extractor/zlib/zlib/contrib/vstudio/vc14/x64/ZlibStatRelease/zlibstat.lib
    gflags_static
    glog
  )

  generate_app_project( lightgrep_mem_extension ${extension_SOURCES} ${extension_RES} )
elseif (UNIX)
  add_compile_definitions(
    $<$<CONFIG:Debug>:DUMP_PROCESS="memkeeper">
  )
  target_link_libraries( lightgrep_mem_extension
    bulkextractor
    lightgrep
    tre
    be_api
    stdc++
    gflags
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
