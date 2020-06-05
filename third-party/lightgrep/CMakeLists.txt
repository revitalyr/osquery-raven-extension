cmake_minimum_required(VERSION 3.15)
cmake_policy(SET CMP0091 NEW)

project( lightgrep )

set(OSQUERY_DIR ${PROJECT_SOURCE_DIR}/../../osquery/osquery_trunc)

if (WIN32)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  set(CMAKE_CXX_FLAGS "/EHsc")
  add_compile_definitions(
	_WIN32
	WIN32_LEAN_AND_MEAN
  )
elseif(UNIX)
  set(CMAKE_POSITION_INDEPENDEND_CODE ON)
endif()

include_directories(
  lightgrep
  lightgrep/include
  ${OSQUERY_DIR}/libraries/cmake/source/icu/src/icu4c/source/common
)

file(GLOB srcs lightgrep/src/lib/*.cpp lightgrep/src/lib/decoders/*.cpp)

if (WIN32)
elseif (UNIX)
  find_package(BISON 3.0.0 REQUIRED)
  bison_target(parser lightgrep/src/lib/re_grammar.ypp re_grammar.cpp)
  list(APPEND srcs ${BISON_parser_OUTPUTS})

  execute_process(
    COMMAND find ${OSQUERY_DIR}/libraries/cmake/source/boost/src/libs -name include -exec echo -n {}\; \;
    OUTPUT_VARIABLE BOOST_DIRS
  )
  set(BOOST_DIRS_LIST ${BOOST_DIRS})
  FOREACH(boost_dir ${BOOST_DIRS_LIST})
    include_directories(${boost_dir})
  ENDFOREACH()
if(UNIX AND NOT APPLE)
elseif(APPLE)
endif()

endif()

add_library( lightgrep ${srcs} )

add_executable( enc lightgrep/src/enc/encodings.cpp )
target_link_libraries( enc
  ${OSQUERY_DIR}/build/libs/src/icu/libthirdparty_icu.a
  dl
  rt
  c++abi
  unwind
)
set(encodings ../lightgrep/include/lightgrep/encodings.h)
add_custom_command(OUTPUT ${encodings}
  BYPRODUCTS ${encodings}
  DEPENDS enc
  COMMAND enc > ${encodings}
  VERBATIM
)
add_custom_target(encodings_h ALL DEPENDS ${encodings} enc)
add_dependencies(lightgrep enc encodings_h)
