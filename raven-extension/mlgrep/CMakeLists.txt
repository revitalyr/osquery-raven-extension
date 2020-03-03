file( GLOB extension_SOURCES *.cpp )
file( GLOB extension_RES *.rc )

if (WIN32)
  list(APPEND extension_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/../raven-extension/win/ram_dump.cpp)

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
  )
endif()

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
)

if (WIN32)
  include_directories(
    ${3RDPARTY_DIR}/tsk/src
    ${3RDPARTY_DIR}/icu/icu/include
    ${OSQUERY_DIR}/third-party/boost
  )
elseif (UNIX)
  include_directories(
    ${OSQUERY_DIR}/libraries/cmake/source/sleuthkit/src
    ${OSQUERY_DIR}/libraries/cmake/source/sleuthkit/config
  )
endif()

target_link_libraries( mlgrep
  lightgrep_wrapper
  common
)

if (WIN32)
  add_compile_definitions(
      $<$<CONFIG:RelWithDebInfo>:DUMP_PROCESS="mlgrep.exe">
  )
  include_directories(
    ${3RDPARTY_DIR}/icu/icu/include
  )

  ENABLE_LANGUAGE(RC)
  target_link_options(mlgrep PRIVATE /ignore:4099)

  target_link_libraries( mlgrep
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
    icuuc$<$<CONFIG:Debug>:d>
    icudt$<$<CONFIG:Debug>:d>
    glog$<$<CONFIG:Debug>:_dbg>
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
  target_link_libraries( mlgrep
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
    ${OSQUERY_OUTDIR}/libs/src/sleuthkit/libthirdparty_sleuthkit.a
    ${OSQUERY_OUTDIR}/libs/src/glog/submodule/libglog.a
    dl
    pthread
    z
    be_api
  )
endif()
if (UNIX AND NOT APPLE)
  target_link_libraries( mlgrep
    lightgrep
    rt
    unwind
  )
elseif (APPLE)
  target_link_libraries( mlgrep
    lightgrepint
    iconv
    "-framework CoreFoundation"
    "-framework IOKit"
  )
endif()
