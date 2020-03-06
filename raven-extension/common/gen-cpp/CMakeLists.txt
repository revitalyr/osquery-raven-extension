file( GLOB common_gen_cpp_SOURCES *.cpp )
include_directories(
  include
)
if (WIN32)
  include_directories(
    ${OSQUERY_DIR}/third-party/boost
  )
endif()

add_compile_definitions( NOMINMAX )

add_library( common_gen_cpp ${common_gen_cpp_SOURCES} )
