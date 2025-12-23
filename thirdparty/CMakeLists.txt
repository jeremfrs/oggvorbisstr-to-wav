cmake_minimum_required(VERSION 3.11)

include(FetchContent)

option(OGGVORBISSTR_THIRDPARTY_SHARED "Build thirdparty libs as shared" OFF)

set(BUILD_SHARED_LIBS ${OGGVORBISSTR_THIRDPARTY_SHARED} CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OGG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(OGG_INSTALL_DOCS OFF CACHE BOOL "" FORCE)
set(OGG_INSTALL_MANPAGES OFF CACHE BOOL "" FORCE)
set(INSTALL_CMAKE_PACKAGE_MODULE OFF CACHE BOOL "" FORCE)

set(OGG_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ogg")
if (EXISTS "${OGG_SOURCE_DIR}/CMakeLists.txt")
  FetchContent_Declare(
    ogg
    SOURCE_DIR "${OGG_SOURCE_DIR}"
  )
else()
  FetchContent_Declare(
    ogg
    URL https://github.com/xiph/ogg/archive/refs/tags/v1.3.5.zip
    URL_HASH SHA256=4FD31A41AB178BAF2F2204C48D67EC21292C69CCC03DF126451B4701862C13F8
  )
endif()

set(VORBIS_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vorbis")
if (EXISTS "${VORBIS_SOURCE_DIR}/CMakeLists.txt")
  FetchContent_Declare(
    vorbis
    SOURCE_DIR "${VORBIS_SOURCE_DIR}"
  )
else()
  FetchContent_Declare(
    vorbis
    URL https://github.com/xiph/vorbis/archive/refs/tags/v1.3.7.zip
    URL_HASH SHA256=0580E02B3A3E566FB2178C5536D7E47E04EA2E90AC47C742D152AFC32324BEF4
  )
endif()

FetchContent_GetProperties(ogg)
if (NOT ogg_POPULATED)
  FetchContent_Populate(ogg)
  add_subdirectory(${ogg_SOURCE_DIR} ${ogg_BINARY_DIR} EXCLUDE_FROM_ALL)
endif()
if (ogg_SOURCE_DIR)
  set(OGG_INCLUDE_DIR "${ogg_SOURCE_DIR}/include" CACHE PATH "" FORCE)
endif()
if (TARGET ogg)
  set(OGG_LIBRARY ogg CACHE STRING "" FORCE)
endif()
if (ogg_BINARY_DIR)
  set(Ogg_DIR "${ogg_BINARY_DIR}" CACHE PATH "" FORCE)
endif()

FetchContent_GetProperties(vorbis)
if (NOT vorbis_POPULATED)
  FetchContent_Populate(vorbis)
  add_subdirectory(${vorbis_SOURCE_DIR} ${vorbis_BINARY_DIR} EXCLUDE_FROM_ALL)
endif()

if (TARGET ogg AND NOT TARGET Ogg::ogg)
  add_library(Ogg::ogg ALIAS ogg)
endif()
if (TARGET vorbis AND NOT TARGET Vorbis::vorbis)
  add_library(Vorbis::vorbis ALIAS vorbis)
endif()
