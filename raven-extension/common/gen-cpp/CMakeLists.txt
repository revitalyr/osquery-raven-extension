file( GLOB common_gen_cpp_SOURCES *.cpp )
include_directories(
  include
)
add_compile_definitions( NOMINMAX )

add_library( common_gen_cpp ${common_gen_cpp_SOURCES} )
