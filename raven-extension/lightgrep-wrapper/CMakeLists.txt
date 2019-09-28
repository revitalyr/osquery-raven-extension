file( GLOB lightgrep_wrapper_SOURCES *.cpp )

if (WIN32)
add_compile_definitions(
    BINARY_FN=\"lightgrep_wrapper.dll\"
)
elseif (UNIX)
add_compile_definitions(
    BINARY_FN=\"lightgrep_wrapper\"
)
endif()

include_directories(
  ../common/include
  ../../third-party/icu/icu/include
  ../../third-party/lightgrep/lightgrep/include
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
)
if (UNIX)
include_directories(
  /usr/local/osquery/include
)
endif()

if (WIN32)
link_directories(
  ../../third-party/lightgrep/$(Platform)/$(Configuration)
  ../../third-party/icu/icu/lib64
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/lib
)
elseif (UNIX)
link_directories(
  /usr/local/osquery/lib
  ../../third-party/lightgrep/lightgrep/src/lib/.libs
  ../../third-party/icu/icu/source/linux_build/lib
)
endif()


add_library( lightgrep_wrapper SHARED ${lightgrep_wrapper_SOURCES} )

target_link_libraries( lightgrep_wrapper
  common
  lightgrep
  icuuc$<$<CONFIG:Debug>:d>
)

if (WIN32)
target_link_libraries( lightgrep_wrapper
  icudt$<$<CONFIG:Debug>:d>
  C:/ProgramData/chocolatey/lib/openssl/local/lib/ssleay32.lib
  C:/ProgramData/chocolatey/lib/openssl/local/lib/libeay32.lib
)
elseif (UNIX)
target_link_libraries( lightgrep_wrapper
  dl
  icudata
  boost_system-mt
  pthread
)
endif()

if (WIN32)
add_custom_command(TARGET lightgrep_wrapper POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$(OutputPath)../$(Configuration)"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$(OutputPath)lightgrep_wrapper.dll"
        "$(OutputPath)../$(Configuration)/"
)
endif()
