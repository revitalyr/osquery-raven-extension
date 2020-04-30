file( GLOB extension_SOURCES *.cpp )
file( GLOB extension_RES *.rc )

link_directories(
  ${OSQUERY_OUTDIR}/osquery/.lib
  ${OSQUERY_OUTDIR}/libs/src/sleuthkit/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/glog/submodule/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/sqlite/src/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/thrift/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/sleuthkit/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/plugins/config/parsers/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/openssl/openssl-prefix/src/openssl
)

if (WIN32)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/win/ram_dump.cpp
                                ${CMAKE_CURRENT_SOURCE_DIR}/win/windows_events_history.cpp)

  link_directories(
    ${3RDPARTY_DIR}/lightgrep/x64/Release
    ${3RDPARTY_DIR}/bulk_extractor/be_api/x64/Release
    ${OSQUERY_OUTDIR}/libs/src/icu/${OSQUERY_CONFIG}
  )
elseif (UNIX)
  link_directories(
    ${3RDPARTY_DIR}/lightgrep/build
    ${3RDPARTY_DIR}/icu/icu/source/linux_build/lib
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
  add_compile_definitions(
      $<$<CONFIG:Debug>:DUMP_PROCESS="memkeeper.exe">
  )
  ENABLE_LANGUAGE(RC)
  target_link_options(lightgrep_mem_extension PRIVATE /ignore:4099)

  target_link_libraries( lightgrep_mem_extension
    lightgrep
    be_api
    osquery_utils_system_errno
    ${3RDPARTY_DIR}/bulk_extractor/x64/Release/bulk_extractor.lib
    ${3RDPARTY_DIR}/bulk_extractor/pthreads/x64/Release/pthread.lib
    ${3RDPARTY_DIR}/bulk_extractor/libtre/x64/Release/libtre_lib.lib
    ${3RDPARTY_DIR}/bulk_extractor/zlib/zlib/contrib/vstudio/vc14/x64/ZlibStatRelease/zlibstat.lib
    thirdparty_icu
    gflags_static
    glog
    Version
    Crypt32
    Netapi32
    wbemuuid
    bcrypt
    Wevtapi
    shlwapi
  )
elseif (UNIX)
  add_compile_definitions(
      $<$<CONFIG:Debug>:DUMP_PROCESS="memkeeper">
  )
  target_link_libraries( lightgrep_mem_extension
    ${OSQUERY_OUTDIR}/libs/src/icu/icu_host/lib/libicuuc.a
    ${OSQUERY_OUTDIR}/libs/src/icu/icu_host/lib/libicudata.a
    ${OSQUERY_OUTDIR}/libs/src/icu/icu_host/lib/libicui18n.a
    bulkextractor
    lightgrep
    be_api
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
