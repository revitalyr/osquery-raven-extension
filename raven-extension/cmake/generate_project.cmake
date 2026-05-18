cmake_minimum_required(VERSION 3.15)

function( generate_project ARG_TARGET)
  
  list(APPEND _sources ${ARGN})
  list(FILTER _sources EXCLUDE REGEX "\.rc$")
  list(APPEND _resources ${ARGN})
  list(FILTER _resources EXCLUDE REGEX "\.cpp$")

  # generate @_guid@
  string(
    UUID      _guid 
    NAMESPACE "2e4779e9-c831-47b0-b138-3745b2ed6ba9" 
    NAME      "${ARG_TARGET}"
    TYPE      SHA1
    UPPER
  )

  # @<param_name>@
  set( _target              ${ARG_TARGET} )
  set( _common_props        ${CMAKE_MODULE_PATH}/common.props )
  set( _raven_bin_dir       ${RAVEN_BIN_DIR} )
  set( _3rdparty_dir        ${3RDPARTY_DIR} )
  set( _osquery_dir         ${OSQUERY_DIR} )
  set( _delay_load_dlls     ${DELAY_LOAD_DLLS} )

  # cmake's COMPILE_DEFINITIONS
  get_property(compile_dirs DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY COMPILE_DEFINITIONS)
  list( APPEND _compile_defs ${compile_dirs})

  # cmake's INCLUDE_DIRECTORIES
  get_property(inc_dirs DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY INCLUDE_DIRECTORIES)
  list( APPEND _include_dirs ${inc_dirs})

  # cmake's LINK_DIRECTORIES
  get_property(link_dirs DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY LINK_DIRECTORIES)
  list( APPEND _link_dirs ${link_dirs})

  set( proj_file ${CMAKE_CURRENT_BINARY_DIR}/${ARG_TARGET}.vcxproj)
  file(REMOVE ${proj_file})

  # substitute all @placeholder@
  configure_file(
    ${CMAKE_MODULE_PATH}/project_template.vcxproj.in
    ${proj_file}
    @ONLY
  )

  if(_resources)
    set( res_file ${CMAKE_CURRENT_BINARY_DIR}/resources.items)
    file(REMOVE ${res_file})
    configure_file(
      ${CMAKE_MODULE_PATH}/resources.items.in
      ${res_file}
      @ONLY
    )
  endif()

  # use custom template
  include_external_msproject(
    ${ARG_TARGET}
    ${proj_file}
    GUID "${_guid}"
  )
endfunction()

function(generate_static_lib_project ARG_TARGET)
  #create target with TYPE=STATIC_LIBRARY
  add_library(${ARG_TARGET} STATIC ${ARGN})

  set( _cfg_type "StaticLibrary" )
  generate_project( ${ARG_TARGET} ${ARGN} )
endfunction()

function(generate_app_project ARG_TARGET)
  set( _cfg_type "Application" )

  # cmake's LINK_LIBRARIES
  get_target_property(libs ${ARG_TARGET} LINK_LIBRARIES)
  foreach(lib ${libs})
    if(lib)
      if( NOT ${lib} MATCHES "\.${LIBEXT}$")
        set(lib ${lib}.${LIBEXT})
      endif()
      list( APPEND _library ${lib} )
    endif()
  endforeach()

  generate_project( ${ARG_TARGET} ${ARGN} )
endfunction()
