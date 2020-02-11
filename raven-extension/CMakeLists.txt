cmake_minimum_required(VERSION 3.15)
cmake_policy(SET CMP0091 NEW)

project( lightgrep_mem_extension )
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

set(OSQUERY_DIR ${PROJECT_SOURCE_DIR}/../osquery/osquery_trunc)
set(OSQUERY_OUTDIR ${OSQUERY_DIR}/buck-out/release/gen)
set(3RDPARTY_DIR ${PROJECT_SOURCE_DIR}/../third-party)

if (WIN32)
  set(OS windows)
  set(LIBEXT "lib")
  set(GROUP_START "")
  set(GROUP_END "")
elseif(UNIX AND NOT APPLE)
  set(OS linux)
  set(LIBEXT "a")
  set(GROUP_START "-Wl,--start-group")
  set(GROUP_END "-Wl,--end-group")
elseif(APPLE)
  set(OS macosx)
  set(LIBEXT "a")
  set(GROUP_START "-Wl,--start-group")
  set(GROUP_END "-Wl,--end-group")
endif()

if (WIN32)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  set(CMAKE_CXX_FLAGS "/EHsc")
  add_compile_definitions(
    OSQUERY_BUILD_PLATFORM=windows
    OSQUERY_BUILD_DISTRO=windows10
    _CRT_SECURE_NO_WARNINGS
    _WIN32_WINNT=0x0601
	WIN32
    RAPIDJSON_HAS_STDSTRING=1
  )

  include_directories(
    ${OSQUERY_OUTDIR}/third-party/thrift/thrift_0.11.0_windows-x86_64_header_dir/include
    ${OSQUERY_OUTDIR}/third-party/glog/glog_0.3.5_windows-x86_64_header_dir/include
  )

  link_directories(
    ${OSQUERY_DIR}/third-party/boost/lib/win/x64
    ${OSQUERY_OUTDIR}/third-party/thrift/thrift_0.11.0_windows-x86_64_lib/thriftmt.lib_static_lib_file/lib
    ${OSQUERY_OUTDIR}/third-party/glog/glog_0.3.5_windows-x86_64_lib/glog.lib_static_lib_file/lib
  )

elseif(UNIX)
  set(CMAKE_POSITION_INDEPENDEND_CODE ON)
  set(GENERIC_LINKER_FLAGS "${GENERIC_LINKER_FLAGS} -std=c++14 -stdlib=libc++")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++14 -stdlib=libc++ -fstack-protector-all -fdata-sections -ffunction-sections -fvisibility=hidden -fvisibility-inlines-hidden -fno-limit-debug-info -fPIC -march=x86-64")
  add_compile_definitions(
    OSQUERY_BUILD_PLATFORM=ubuntu
    OSQUERY_BUILD_DISTRO=disco
    OSQUERY_POSIX
  )
  if (ADDRESS_SANITIZER)
      set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address -O1 -fno-omit-frame-pointer -g")
  endif()
  include_directories(
      ${OSQUERY_DIR}/third-party/boost
      ${OSQUERY_OUTDIR}/third-party/thrift/thrift_0.11.0_linux-x86_64_header_dir/include
      ${OSQUERY_OUTDIR}/third-party/glog/glog_0.3.5_linux-x86_64_header_dir/include
  )
  link_directories(
      ${OSQUERY_DIR}/third-party/boost/lib/lin/x64
  )
endif()
if (UNIX AND NOT APPLE)
  set(GENERIC_LINKER_FLAGS "${GENERIC_LINKER_FLAGS}")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${GENERIC_LINKER_FLAGS}")
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${GENERIC_LINKER_FLAGS}")

add_compile_definitions(
  OSQUERY_BUILD_SDK_VERSION=4.1.2
  BOOST_ALL_NO_LIB
  BOOST_CONFIG_SUPPRESS_OUTDATED_MESSAGE
  $<$<CONFIG:RelWithDebInfo>:TRACE_TO_PIPE>
  $<$<CONFIG:Debug>:TRACE_TO_PIPE>
  $<$<CONFIG:MinSizeRel>:TRACE_TO_PIPE>
)

add_subdirectory( common )
add_subdirectory( common/gen-cpp )
add_subdirectory( lightgrep-wrapper )
add_subdirectory( lightgrep-wrapper/tests )
add_subdirectory( raven-extension )

add_dependencies( lightgrep_wrapper common )
add_dependencies( lightgrep_mem_extension lightgrep_wrapper common )
add_dependencies( lightgrep_wrapper_tests lightgrep_wrapper lightgrep_mem_extension memkeeper common )

add_subdirectory( memkeeper )
