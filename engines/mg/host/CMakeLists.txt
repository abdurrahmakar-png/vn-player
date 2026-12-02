# Desktop (Linux) build of the full Higurashi player, for testing the renderer without a phone:
#   cmake -S engines/mg/host -B build/mg-host && cmake --build build/mg-host -j
#   xvfb-run -s "-screen 0 1280x720x24" build/mg-host/mg_player --root <StreamingAssets> \
#       --autotest 2000 --shots /tmp/shots
cmake_minimum_required(VERSION 3.22)
project(mg_host C CXX)
set(CMAKE_CXX_STANDARD 17)
set(TP ${CMAKE_CURRENT_SOURCE_DIR}/../../../third_party)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(BUILD_SHARED_LIBS OFF)

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(${TP}/SDL2 SDL2)

set(SDL2IMAGE_VENDORED OFF CACHE BOOL "" FORCE)
set(SDL2IMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
set(SDL2IMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2IMAGE_INSTALL OFF CACHE BOOL "" FORCE)
foreach(fmt AVIF JXL TIF WEBP SVG)
  set(SDL2IMAGE_${fmt} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(${TP}/SDL2_image SDL2_image)

set(SDL2MIXER_VENDORED OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_VORBIS "STB" CACHE STRING "" FORCE)
foreach(opt OPUS MOD GME WAVPACK MIDI_FLUIDSYNTH MIDI_TIMIDITY MIDI FLAC MP3)
  set(SDL2MIXER_${opt} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(${TP}/SDL2_mixer SDL2_mixer)

set(SDL2TTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDL2TTF_HARFBUZZ OFF CACHE BOOL "" FORCE)
set(SDL2TTF_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2TTF_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${TP}/SDL2_ttf SDL2_ttf)

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)
file(GLOB MG_SRC CONFIGURE_DEPENDS ${SRC}/*.cpp)
list(FILTER MG_SRC EXCLUDE REGEX "/log_android\\.cpp$")
add_executable(mg_player ${MG_SRC})
target_include_directories(mg_player PRIVATE ${SRC} ${TP}/SDL2/src/video/khronos)
target_link_libraries(mg_player SDL2::SDL2main SDL2::SDL2-static SDL2_image::SDL2_image-static
  SDL2_mixer::SDL2_mixer-static SDL2_ttf::SDL2_ttf-static)
