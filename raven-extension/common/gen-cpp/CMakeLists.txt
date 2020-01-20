file( GLOB common_gen_cpp_SOURCES *.cpp )
include_directories(
  include
  C:/ProgramData/chocolatey/lib/boost-msvc14/local/include
)
if (UNIX)
include_directories(
  /usr/local/osquery/include
  ../../../third-party/boost
)
endif()

add_compile_definitions( NOMINMAX )

add_library( common_gen_cpp ${common_gen_cpp_SOURCES} )
