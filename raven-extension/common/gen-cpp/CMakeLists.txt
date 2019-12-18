file( GLOB gen-cpp_SOURCES *.cpp )
include_directories(
  include
)
add_compile_definitions(
  NOMINMAX
)

if (WIN32)
include_directories(
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
)
elseif (UNIX)
include_directories(
  /usr/local/osquery/include
)
endif()

add_library( gen-cpp ${gen-cpp_SOURCES} )
