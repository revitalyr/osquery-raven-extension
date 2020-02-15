file( GLOB lightgrep_wrapper_tests_SOURCES *.cpp )
file( GLOB lightgrep_wrapper_tests_RES *.rc )

set( lightgrep_wrapper_tests_SOURCES ${lightgrep_wrapper_tests_SOURCES} )

if (WIN32)
  link_directories(
    ${3RDPARTY_DIR}/gtest/googletest/googletest/msvc/2019/gtest/$(Platform)-$<$<CONFIG:Debug>:Debug>$<$<CONFIG:RelWithDebInfo>:Release>$<$<CONFIG:Release>:Release>$<$<CONFIG:MinSizeRel>:Release>
    ${3RDPARTY_DIR}/lightgrep/$(Platform)/$(Configuration)
    ${3RDPARTY_DIR}/icu/icu/lib64
  )
elseif (UNIX)
  link_directories(
    ${3RDPARTY_DIR}/lightgrep/lightgrep/src/lib/.libs
    ${3RDPARTY_DIR}/icu/icu/source/linux_build/lib
    ${3RDPARTY_DIR}/gtest/googletest/build/googlemock/gtest
  )
endif()

add_executable( lightgrep_wrapper_tests ${lightgrep_wrapper_tests_SOURCES} ${lightgrep_wrapper_tests_RES} )

include_directories(
  ..
  ../../common/include
  ../../raven-extension

  ${OSQUERY_DIR}
  ${OSQUERY_DIR}/osquery/include
  ${OSQUERY_DIR}/osquery/core
  ${OSQUERY_OUTDIR}/.include

  ${3RDPARTY_DIR}/lightgrep/lightgrep/include
  ${3RDPARTY_DIR}/bulk_extractor/be_api
  ${3RDPARTY_DIR}/tsk/src
  ${3RDPARTY_DIR}/icu/icu/source/i18n
  ${3RDPARTY_DIR}/gtest/googletest/googletest/include
  ${OSQUERY_DIR}/third-party/boost

  ${OSQUERY_OUTDIR}/third-party/gflags/gflags_2.2.1_${OS}-x86_64_header_dir/include
  ${OSQUERY_OUTDIR}/third-party/openssl/openssl_1.0.2o_${OS}-x86_64_header_dir/include
  ${OSQUERY_OUTDIR}/third-party/sqlite/sqlite_include_dir/include
  ${OSQUERY_OUTDIR}/third-party/googletest/gtest_include_dir/include
  ${OSQUERY_OUTDIR}/third-party/rapidjson/rapidjson_1.1.0-1a825d24_${OS}-x86_64_header_dir/include
)

target_link_libraries( lightgrep_wrapper_tests
  lightgrep_wrapper
  common
  common_gen_cpp
  ${GROUP_START}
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
  "${OSQUERY_OUTDIR}/.lib/libtsk.${LIBEXT}"
  ${GROUP_END}
)

if (WIN32)
  add_compile_definitions(
      U_STATIC_IMPLEMENTATION
      $<$<CONFIG:Debug>:LBT_TRACE_ENABLED>
  )
  include_directories(
    ${3RDPARTY_DIR}/icu/icu/include
    ${OSQUERY_OUTDIR}/third-party/rapidjson/rapidjson_1.1.0-1a825d24_windows-x86_64_header_dir/include
  )

  ENABLE_LANGUAGE(RC)
  target_link_options(lightgrep_wrapper_tests PRIVATE /ignore:4099)

  target_link_libraries( lightgrep_wrapper_tests
    lightgrep
    "${3RDPARTY_DIR}/tsk/x64/Release/libtsk.lib"
    "${3RDPARTY_DIR}/gtest/googletest/googletest/msvc/2019/gtest/x64-Release/gtest.lib"
    libboost_system-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_filesystem-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_chrono-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_thread-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_context-mt-s$<$<CONFIG:Debug>:gd>-x64
    libboost_iostreams-mt-s$<$<CONFIG:Debug>:gd>-x64
    icuuc$<$<CONFIG:Debug>:d>
    icudt$<$<CONFIG:Debug>:d>
    icuin$<$<CONFIG:Debug>:d>
	glog$<$<CONFIG:Debug>:_dbg>.lib
	thriftmt$<$<CONFIG:Debug>:d_dbg>.lib
    "${OSQUERY_OUTDIR}/third-party/gflags/gflags_2.2.1_windows-x86_64_lib/gflags_static.lib_static_lib_file/lib/gflags_static$<$<CONFIG:Debug>:_dbg>.lib"
    "${OSQUERY_OUTDIR}/third-party/openssl/openssl_1.0.2o_windows-x86_64_lib/ssleay32.lib_static_lib_file/lib/ssleay32.lib"
    "${OSQUERY_OUTDIR}/third-party/openssl/openssl_1.0.2o_windows-x86_64_lib/libeay32.lib_static_lib_file/lib/libeay32.lib"
    Version.lib
    Netapi32.lib
    wbemuuid.lib
    bcrypt.lib
  )
elseif (UNIX)
  include_directories(
    ${3RDPARTY_DIR}/icu/icu/source/common
  )
  target_link_libraries( lightgrep_wrapper_tests
    boost_system
    boost_chrono
    boost_context
    boost_filesystem
    boost_thread
    boost_locale
    boost_iostreams
    gtest
    icuuc
    icui18n
    icudata
    ${OSQUERY_OUTDIR}/third-party/openssl/openssl_1.0.2o_${OS}-x86_64_lib/libssl.a_static_lib_file/lib/libssl.a
    ${OSQUERY_OUTDIR}/third-party/openssl/openssl_1.0.2o_${OS}-x86_64_lib/libcrypto.a_static_lib_file/lib/libcrypto.a
    ${OSQUERY_OUTDIR}/third-party/glog/glog_0.3.5_${OS}-x86_64_lib/libglog.a_static_lib_file/lib/libglog.a
    ${OSQUERY_OUTDIR}/third-party/gflags/gflags_2.2.1_${OS}-x86_64_lib/libgflags.a_static_lib_file/lib/libgflags.a
    ${OSQUERY_OUTDIR}/third-party/thrift/thrift_0.11.0_${OS}-x86_64_lib/libthrift.a_static_lib_file/lib/libthrift.a
    pthread
    dl
  )
endif()
if (UNIX AND NOT APPLE)
  target_link_libraries( lightgrep_wrapper_tests
    lightgrep
    rt
  )
elseif (APPLE)
  target_link_libraries( lightgrep_wrapper_tests
    lightgrepint
    "-framework CoreFoundation"
  )
endif()
