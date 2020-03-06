# Copyright (c) 2014-present, Facebook, Inc.
# All rights reserved.
#
# This source code is licensed in accordance with the terms specified in
# the LICENSE file found in the root directory of this source tree.

include(ExternalProject)

find_program(MAKE_PROGRAM make)

if (UNIX AND NOT APPLE)
  set(CMAKE_SYSROOT "${OSQUERY_TOOLCHAIN_SYSROOT}")

  set(HOST_CFLAGS "${CMAKE_C_FLAGS} --sysroot=${CMAKE_SYSROOT} -fPIC")
  set(HOST_CXXFLAGS "${CMAKE_CXX_FLAGS} --sysroot=${CMAKE_SYSROOT} -fPIC")
  set(HOST_CC "${CMAKE_C_COMPILER}")
  set(HOST_CXX "${CMAKE_CXX_COMPILER}")
  set(HOST_LDFLAGS "${CMAKE_MODULE_LINKER_FLAGS} -lc++abi -lunwind")

  set(HOST_ENV_CMAKE ${CMAKE_COMMAND} -E env
    CC=${HOST_CC}
    CXX=${HOST_CXX}
    CFLAGS=${HOST_CFLAGS}
    CXXFLAGS=${HOST_CXXFLAGS}
    LDFLAGS=${HOST_LDFLAGS}
  )
endif()

ExternalProject_Add(
  icu_host
  SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/icu4c/source"
  BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR}/icu_host-build
  CONFIGURE_COMMAND ${HOST_ENV_CMAKE} <SOURCE_DIR>/configure --enable-static --disable-shared --with-data-packaging=static --disable-tests --disable-samples --prefix=${CMAKE_CURRENT_BINARY_DIR}/icu_host --libdir=${CMAKE_CURRENT_BINARY_DIR}/icu_host/lib/
  BUILD_COMMAND ${HOST_ENV_CMAKE} ${MAKE_PROGRAM} -j ${NUM_JOBS}
  BUILD_BYPRODUCTS ${ICU_LIBRARIES}
  INSTALL_COMMAND ${HOST_ENV_CMAKE} ${MAKE_PROGRAM} install
)
set(ICU_TARGET icu_host)

function(icuMain)
  set(library_root "${CMAKE_CURRENT_SOURCE_DIR}/src/icu4c/source")

  add_library(thirdparty_icu INTERFACE)

  target_include_directories(thirdparty_icu SYSTEM INTERFACE
    "${library_root}/i18n"
    "${library_root}/common"
  )

  add_dependencies(thirdparty_icu icu_host)

  target_link_libraries(thirdparty_icu INTERFACE
    ${CMAKE_CURRENT_BINARY_DIR}/icu_host-build/lib/libicuuc.a
    ${CMAKE_CURRENT_BINARY_DIR}/icu_host-build/lib/libicui18n.a
    ${CMAKE_CURRENT_BINARY_DIR}/icu_host-build/lib/libicudata.a
  )
endfunction()

icuMain()
