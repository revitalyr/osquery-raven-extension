file( GLOB memkeeper_SOURCES *.cpp )

if (UNIX)
link_directories(
  /usr/local/osquery/lib
)
endif()

add_executable( memkeeper ${memkeeper_SOURCES} )
