file( GLOB memkeeper_SOURCES *.cpp )

if (ADDRESS_SANITIZER)
string(REPLACE "-fsanitize=address" "" CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS})
endif()

include_directories(
  ../common/include
  ../../third-party/boost
)

add_executable( memkeeper ${memkeeper_SOURCES} )
