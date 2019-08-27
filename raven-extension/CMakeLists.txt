cmake_minimum_required(VERSION 3.15)
cmake_policy(SET CMP0091 NEW)

project( lightgrep_mem_extension )

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if (UNIX)
  set(CMAKE_POSITION_INDEPENDEND_CODE ON)
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -stdlib=libc++")
  set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fuse-ld=lld")

  add_compile_definitions(
    OSQUERY_BUILD_SDK_VERSION=3.3.2
    OSQUERY_BUILD_PLATFORM=ubuntu
    OSQUERY_BUILD_DISTRO=bionic
    OSQUERY_POSIX
  )
elseif(WIN32)
add_compile_definitions(
  OSQUERY_BUILD_SDK_VERSION=3.3.2
  OSQUERY_BUILD_PLATFORM=windows
  OSQUERY_BUILD_DISTRO=windows10
  _CRT_SECURE_NO_WARNINGS
)
endif()

add_compile_definitions(
  BOOST_ALL_NO_LIB
  BOOST_CONFIG_SUPPRESS_OUTDATED_MESSAGE
  RAPIDJSON_NO_SIZETYPEDEFINE
)

add_subdirectory( common )
add_subdirectory( lightgrep-wrapper )
add_subdirectory( lightgrep-wrapper/tests )
add_subdirectory( raven-extension )

add_dependencies( lightgrep_wrapper common )
add_dependencies( lightgrep_wrapper_tests lightgrep_wrapper )
add_dependencies( lightgrep_mem_extension common )
add_dependencies( lightgrep_mem_extension lightgrep_wrapper )

if (WIN32)
  add_subdirectory( memkeeper )
endif()
