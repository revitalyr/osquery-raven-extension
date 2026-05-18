file( GLOB memkeeper_SOURCES *.cpp )

if (ADDRESS_SANITIZER)
string(REPLACE "-fsanitize=address" "" CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS})
endif()

include_directories(
  ../common/include
)

add_executable( memkeeper ${memkeeper_SOURCES} )

if (WIN32)
  generate_app_project( memkeeper ${memkeeper_SOURCES} )
elseif (UNIX)
  target_link_libraries( memkeeper
    dl
    pthread
  )
endif()

if (UNIX AND NOT APPLE)
target_link_libraries( memkeeper
  rt
  unwind
)
endif()
