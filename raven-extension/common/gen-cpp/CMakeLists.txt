file( GLOB common_gen_cpp_SOURCES *.cpp )
include_directories(
  include
)
if (WIN32)
  generate_static_lib_project( common_gen_cpp ${common_gen_cpp_SOURCES} )
elseif (UNIX)
  add_compile_definitions( NOMINMAX )
  add_library( common_gen_cpp ${common_gen_cpp_SOURCES} )
endif()