file( GLOB memkeeper_SOURCES *.cpp )

if (ADDRESS_SANITIZER)
string(REPLACE "-fsanitize=address" "" CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS})
endif()

include_directories(
  ../common/include
  ${OSQUERY_DIR}/third-party/boost
)

add_executable( memkeeper ${memkeeper_SOURCES} )

if (UNIX)
target_link_libraries( memkeeper
  dl
  pthread
)
endif()

if (APPLE)
target_link_libraries( memkeeper
)
else()
target_link_libraries( memkeeper
  rt
  unwind
)
endif()
