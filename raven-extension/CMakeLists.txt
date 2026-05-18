cmake_minimum_required(VERSION 3.15)
cmake_policy(SET CMP0091 NEW)

project( lightgrep_mem_extension )

set(CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake)
set(OSQUERY_CONFIG "")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/${CMAKE_CFG_INTDIR})

set(GROUP_START "")
set(GROUP_END "")

function(set_env_or_default VAR DEF_VALUE)
  if(NOT DEFINED ${VAR})
    if(DEFINED ENV{${VAR}})
      set(${VAR} $ENV{${VAR}} PARENT_SCOPE)
    else()
      set(${VAR} ${DEF_VALUE} PARENT_SCOPE)
    endif()
  endif()
endfunction()

set_env_or_default( RAVEN_BIN_DIR  ${CMAKE_RUNTIME_OUTPUT_DIRECTORY} )
set_env_or_default( 3RDPARTY_DIR   ${PROJECT_SOURCE_DIR}/../third-party)
set_env_or_default( OSQUERY_DIR    ${PROJECT_SOURCE_DIR}/../osquery/osquery_trunc)
set_env_or_default( LIGHTGREP_DIR  ${3RDPARTY_DIR}/lightgrep)
set_env_or_default( OSQUERY_OUTDIR ${OSQUERY_DIR}/build)

include(${OSQUERY_DIR}/cmake/globals.cmake)
include(${OSQUERY_DIR}/cmake/utilities.cmake)
include(${OSQUERY_DIR}/cmake/flags.cmake)

set(CMAKE_MODULE_PATH ${CMAKE_CURRENT_LIST_DIR}/cmake)

if (WIN32)
  set(OS windows)
  set(OSS win)
  set(LIBEXT "lib")
  set(OSQUERY_CONFIG Release)
elseif(UNIX AND NOT APPLE)
  set(OS linux)
  set(OSS lin)
  set(LIBEXT "a")
  set(GROUP_START "-Wl,--start-group")
  set(GROUP_END "-Wl,--end-group")
elseif(APPLE)
  set(OS macos)
  set(OSS mac)
  set(LIBEXT "a")
endif()

link_directories(
  ${OSQUERY_OUTDIR}/libs/src/boost/${OSQUERY_CONFIG}
)

if (WIN32)
  add_compile_definitions(
    OSQUERY_BUILD_PLATFORM=windows
    OSQUERY_BUILD_DISTRO=windows10
    _CRT_SECURE_NO_WARNINGS
    _WIN32_WINNT=0x0601
    WIN32
    RAPIDJSON_HAS_STDSTRING=1
    _UNICODE
    UNICODE
  )

  include_directories(
    ${OSQUERY_DIR}/libraries/cmake/source/thrift/src/lib/cpp/src
    ${OSQUERY_DIR}/libraries/cmake/source/thrift/config/windows
    ${OSQUERY_DIR}/libraries/cmake/source/glog/src/src
    ${OSQUERY_OUTDIR}/libs/src/glog/submodule
    ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/include
  )

  include("generate_project")

elseif(UNIX)

  execute_process(
    COMMAND find ${OSQUERY_DIR}/libraries/cmake/source/boost/src/libs -name include -exec echo -n {}\; \;
    OUTPUT_VARIABLE BOOST_DIRS
  )
  set(BOOST_DIRS_LIST ${BOOST_DIRS})
  FOREACH(boost_dir ${BOOST_DIRS_LIST})
    include_directories(${boost_dir})
  ENDFOREACH()


  set(CMAKE_POSITION_INDEPENDEND_CODE ON)
  set(GENERIC_LINKER_FLAGS "${GENERIC_LINKER_FLAGS} -lc++abi")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17 -fstack-protector-all -fdata-sections -ffunction-sections -fvisibility=hidden -fvisibility-inlines-hidden -fno-limit-debug-info -fPIC -march=x86-64")
  add_compile_definitions(
    OSQUERY_BUILD_PLATFORM=ubuntu
    OSQUERY_BUILD_DISTRO=disco
    OSQUERY_POSIX
  )
  if (ADDRESS_SANITIZER)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address -O1 -fno-omit-frame-pointer -g")
  endif()
  include_directories(
    ${OSQUERY_DIR}/libraries/cmake/source/thrift/src/lib/cpp/src
    ${OSQUERY_DIR}/libraries/cmake/source/thrift/config/linux
    ${OSQUERY_DIR}/libraries/cmake/source/glog/src/src
    ${OSQUERY_OUTDIR}/libs/src/glog/submodule
    ${OSQUERY_OUTDIR}/libs/src/gflags/submodule/include
  )
endif()
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${GENERIC_LINKER_FLAGS}")
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${GENERIC_LINKER_FLAGS}")

add_compile_definitions(
  OSQUERY_BUILD_SDK_VERSION=4.1.2
  BOOST_ALL_NO_LIB
  BOOST_CONFIG_SUPPRESS_OUTDATED_MESSAGE
)

add_subdirectory( common )
add_subdirectory( common/gen-cpp )
add_subdirectory( lightgrep-wrapper )
add_subdirectory( lightgrep-wrapper/tests )
add_subdirectory( raven-extension )
add_subdirectory( mlgrep )

add_dependencies( lightgrep_wrapper common )
add_dependencies( lightgrep_mem_extension lightgrep_wrapper common )
add_dependencies( mlgrep lightgrep_wrapper common )
add_dependencies( lightgrep_wrapper_tests lightgrep_wrapper lightgrep_mem_extension memkeeper common )

add_subdirectory( memkeeper )
