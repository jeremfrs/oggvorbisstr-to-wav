cmake_minimum_required(VERSION 3.11)
project(oggvorbisstr-to-wav LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(oggvorbisstr-to-wav main.cpp)

option(OGGVORBISSTR_USE_THIRDPARTY "Build bundled libogg/libvorbis" ON)

if (OGGVORBISSTR_USE_THIRDPARTY)
  set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
  add_subdirectory(thirdparty)
  target_link_libraries(oggvorbisstr-to-wav PRIVATE ogg vorbis)
else()
  find_package(Ogg REQUIRED)
  find_package(Vorbis REQUIRED)

  if (TARGET Ogg::ogg)
    target_link_libraries(oggvorbisstr-to-wav PRIVATE Ogg::ogg)
  else()
    target_include_directories(oggvorbisstr-to-wav PRIVATE ${OGG_INCLUDE_DIRS})
    target_link_libraries(oggvorbisstr-to-wav PRIVATE ${OGG_LIBRARIES})
  endif()

  if (TARGET Vorbis::vorbis)
    target_link_libraries(oggvorbisstr-to-wav PRIVATE Vorbis::vorbis)
  elseif(TARGET Vorbis::Vorbis)
    target_link_libraries(oggvorbisstr-to-wav PRIVATE Vorbis::Vorbis)
  else()
    target_include_directories(oggvorbisstr-to-wav PRIVATE ${VORBIS_INCLUDE_DIRS})
    target_link_libraries(oggvorbisstr-to-wav PRIVATE ${VORBIS_LIBRARIES})
  endif()
endif()
