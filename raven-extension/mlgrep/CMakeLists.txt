file( GLOB extension_SOURCES *.cpp )
file( GLOB extension_RES *.rc )

link_directories(
  ${OSQUERY_OUTDIR}/libs/src/sleuthkit/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/glog/submodule/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/${OSQUERY_CONFIG}
  ${OSQUERY_OUTDIR}/openssl/openssl-prefix/src/openssl
)

if (WIN32)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../raven-extension/win/ram_dump.cpp)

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
  list(APPEND extension_SOURCES ../../common/ErrorInfo.cpp)
  list(APPEND extension_SOURCES ../../common/MemoryRegions.cpp)
  list(APPEND extension_SOURCES ../../common/res_extract.cpp)
endif()

list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../raven-extension/ram_dump.cpp)

if (UNIX AND NOT APPLE)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../raven-extension/lin/ram_dump.cpp)
elseif (APPLE)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../raven-extension/mac/ram_dump.cpp)
endif()

add_executable( mlgrep ${extension_SOURCES} ${extension_RES} )

include_directories(
  ../raven-extension
  ../common/include
  ../lightgrep-wrapper

  ${3RDPARTY_DIR}/lightgrep/lightgrep/include
  ${3RDPARTY_DIR}/bulk_extractor/be_api
  ${OSQUERY_DIR}/libraries/cmake/source/icu/src/icu4c/source/common
  ${OSQUERY_DIR}/libraries/cmake/source/icu/src/icu4c/source/i18n
)

if (WIN32)
  include_directories(
    ${3RDPARTY_DIR}/tsk/src
  )
endif()

target_link_libraries( mlgrep
  lightgrep_wrapper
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
  libssl.${LIBEXT}
  libcrypto.${LIBEXT}
)

if (WIN32)
  add_compile_definitions(
      $<$<CONFIG:Debug>:DUMP_PROCESS="mlgrep.exe">
  )
  ENABLE_LANGUAGE(RC)
  target_link_options(mlgrep PRIVATE /ignore:4099)

  target_link_libraries( mlgrep
    common
    lightgrep
    be_api
    thirdparty_icu
    gflags_static
    Version
    Netapi32
    wbemuuid
    bcrypt
    shlwapi
  )
elseif (UNIX)
  add_compile_definitions(
      $<$<CONFIG:Debug>:DUMP_PROCESS="memkeeper">
  )
  target_link_libraries( mlgrep
    ${OSQUERY_OUTDIR}/libs/src/icu/icu_host/lib/libicuuc.a
    ${OSQUERY_OUTDIR}/libs/src/icu/icu_host/lib/libicui18n.a
    gflags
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
  target_link_libraries( mlgrep
    ${OSQUERY_OUTDIR}/libs/src/sleuthkit/libthirdparty_sleuthkit.a
    rt
    unwind
  )
elseif (APPLE)
  include_directories(
    ${OSQUERY_OUTDIR}/libs/fb/sleuthkit/sleuthkit/4.6.1/include
  )
  target_link_libraries( mlgrep
    ${OSQUERY_OUTDIR}/libs/fb/sleuthkit/sleuthkit/4.6.1/lib/libtsk.a
    iconv
    "-framework CoreFoundation"
    "-framework IOKit"
  )
endif()
