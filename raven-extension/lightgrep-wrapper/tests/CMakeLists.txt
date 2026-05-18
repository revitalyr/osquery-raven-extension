file( GLOB lightgrep_wrapper_tests_SOURCES *.cpp )
file( GLOB lightgrep_wrapper_tests_RES *.rc )

include(../../cmake/osquery_dirs.cmake)

if (WIN32)
  list(APPEND lightgrep_wrapper_tests_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/win/WindowsEventsHistoryTest.cpp)
  list(APPEND lightgrep_wrapper_tests_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/win/AmcacheTablePluginTest.cpp)
  list(APPEND lightgrep_wrapper_tests_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/win/SyscacheTablePluginTest.cpp)
  list(APPEND lightgrep_wrapper_tests_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../../raven-extension/win/AmcacheTablePlugin.cpp)
  list(APPEND lightgrep_wrapper_tests_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../../raven-extension/win/SyscacheTablePlugin.cpp)
  list(APPEND lightgrep_wrapper_tests_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../../raven-extension/win/ORegKey.cpp)
  list(APPEND lightgrep_wrapper_tests_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../../raven-extension/win/TypedValue.cpp)
  list(APPEND lightgrep_wrapper_tests_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../../raven-extension/win/win_utils.cpp)
endif()

set( lightgrep_wrapper_tests_SOURCES ${lightgrep_wrapper_tests_SOURCES} )

if (WIN32)
  link_directories(
    ${3RDPARTY_DIR}/lightgrep/x64/Release
    ${3RDPARTY_DIR}/bulk_extractor/be_api/x64/Release
    ${3RDPARTY_DIR}/gtest/googletest/googletest/msvc/2019/gtest/x64-Release
  )
elseif (UNIX)
  link_directories(
    ${3RDPARTY_DIR}/lightgrep/build
    ${3RDPARTY_DIR}/bulk_extractor/be_api/build/
    ${3RDPARTY_DIR}/bulk_extractor/${OSS}/x64
    ${3RDPARTY_DIR}/gtest/googletest/build/googlemock/gtest
  )
endif()

add_executable( lightgrep_wrapper_tests ${lightgrep_wrapper_tests_SOURCES} ${lightgrep_wrapper_tests_RES} )

include_directories(
  ..
  ../../common/include
  ../../raven-extension
  ../../raven-extension/${OSS}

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
  ${OSQUERY_DIR}/libraries/cmake/source/boost/src/libs/dll/include
  ${OSQUERY_DIR}/libraries/cmake/source/sleuthkit/src
)

if (WIN32)
  include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${OSQUERY_OUTDIR}/.include
	${3RDPARTY_DIR}/offreg/include
  )
elseif (UNIX)
  include_directories(
  )
endif()

target_link_libraries( lightgrep_wrapper_tests
  lightgrep_wrapper
  common
  common_gen_cpp
  glog
  thirdparty_boost_chrono
  thirdparty_boost_context
  thirdparty_boost_filesystem
  thirdparty_boost_locale
  thirdparty_boost_regex
  thirdparty_boost_exception
  thirdparty_boost_thread
  thirdparty_boost_iostreams
  thirdparty_icu
  thirdparty_zstd
  thirdparty_sleuthkit_cpp
  thirdparty_sleuthkit_c
  gtest
  thirdparty_sqlite
  thirdparty_thrift
  thirdparty_libarchive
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
  osquery_remote_transports_transportstls
  osquery_remote_serializers_serializerjson
  osquery_remote_enroll_tlsenroll
  osquery_remote_httpclient
  osquery_remote_requests
  osquery_core_plugins
  osquery_carver
  osquery_utils_system_time
  osquery_utils_info
  osquery_utils_json
  osquery_extensions_thrift_osquerycpp2
  osquery_extensions_implthrift
  osquery_utils_system_env
  osquery_utils_conversions
  osquery_utils_status
  plugins_config_parsers
  plugins_config_tlsconfig
  plugins_remote_enroll_tlsenroll
  ${GROUP_END}
  libssl.${LIBEXT}
  libcrypto.${LIBEXT}
)

if (WIN32)
  add_compile_definitions(
      U_STATIC_IMPLEMENTATION
  )

  ENABLE_LANGUAGE(RC)
  target_link_options(lightgrep_wrapper_tests PRIVATE /ignore:4099)

  target_link_libraries( lightgrep_wrapper_tests
    lightgrep
    be_api
    osquery_utils_system_errno
    ${3RDPARTY_DIR}/bulk_extractor/x64/Release/bulk_extractor.lib
    ${3RDPARTY_DIR}/bulk_extractor/pthreads/x64/Release/pthread.lib
    ${3RDPARTY_DIR}/bulk_extractor/libtre/x64/Release/libtre_lib.lib
    ${3RDPARTY_DIR}/bulk_extractor/zlib/zlib/contrib/vstudio/vc14/x64/ZlibStatRelease/zlibstat.lib
    ${3RDPARTY_DIR}/offreg/x64/Release/offreg_64.lib
    gflags_static
  )
  generate_app_project( lightgrep_wrapper_tests ${lightgrep_wrapper_tests_SOURCES} ${lightgrep_wrapper_tests_RES} )
elseif (UNIX)
  target_link_libraries( lightgrep_wrapper_tests
    bulkextractor
    lightgrep
    tre
    be_api
    gflags
    dl
    pthread
    z
  )
endif()
if (APPLE)
  include_directories(
    ${OSQUERY_OUTDIR}/libs/fb/sleuthkit/sleuthkit/4.6.1/include
  )
  target_link_libraries( lightgrep_wrapper_tests
    ${OSQUERY_OUTDIR}/libs/fb/sleuthkit/sleuthkit/4.6.1/lib/libtsk.a
    "-framework CoreFoundation"
  )
endif()
