cmake_minimum_required(VERSION 3.15)
cmake_policy(SET CMP0091 NEW)

project( be_api )

if (WIN32)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  set(CMAKE_CXX_FLAGS "/EHsc")
  add_compile_definitions(
	_WIN32
	WIN32_LEAN_AND_MEAN
  )
  include_directories(
    win
  )
elseif(UNIX)
  set(CMAKE_POSITION_INDEPENDEND_CODE ON)
  include_directories(
    .
    nix
    /usr/local/osquery/include
  )
endif()

add_compile_definitions(
  LIBRARY_EXPORTS
)

include_directories(
  ../../../raven-extension/common/include
)

file( GLOB srcs *.cpp )

if (WIN32)
list (APPEND srcs win/DriveQueueImpl.cpp)
list (APPEND srcs win/FileQueueImpl.cpp)
list (APPEND srcs win/UtilsImpl.cpp)
list (APPEND srcs win/dllmain.cpp)
elseif (UNIX)
list (REMOVE_ITEM srcs ${PROJECT_SOURCE_DIR}/MemoryModule.cpp)
list (APPEND srcs nix/DriveQueueImpl.cpp)
list (APPEND srcs nix/FileQueueImpl.cpp)
list (APPEND srcs nix/UtilsImpl_nix.cpp)
if(UNIX AND NOT APPLE)
  list (APPEND srcs lin/UtilsImpl.cpp)
elseif(APPLE)
  list (APPEND srcs mac/UtilsImpl.cpp)
endif()
endif()

add_library( be_api ${srcs} )

