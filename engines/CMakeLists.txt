# Native build for all VN engines in the app.
# Shared base: SDL2 + SDL2_image + SDL2_mixer + SDL2_ttf (one copy, used by every engine).
# Each engine is its own shared library, loaded only by that engine's Activity/process.
cmake_minimum_required(VERSION 3.22)
project(vnplayer_engines C CXX)

set(TP ${CMAKE_CURRENT_SOURCE_DIR}/../third_party)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------- SDL2
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(${TP}/SDL2 SDL2)

# ---------------------------------------------------------------- SDL2_image (stb backend, no external libs)
set(SDL2IMAGE_VENDORED OFF CACHE BOOL "" FORCE)
set(SDL2IMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
set(SDL2IMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2IMAGE_INSTALL OFF CACHE BOOL "" FORCE)
foreach(fmt AVIF JXL TIF WEBP SVG)
    set(SDL2IMAGE_${fmt} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(${TP}/SDL2_image SDL2_image)

# ---------------------------------------------------------------- SDL2_mixer (built-in decoders: stb_vorbis, minimp3, dr_flac, timidity)
set(SDL2MIXER_VENDORED OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL2MIXER_VORBIS "STB" CACHE STRING "" FORCE)
foreach(opt OPUS MOD GME WAVPACK MIDI_FLUIDSYNTH)
    set(SDL2MIXER_${opt} OFF CACHE BOOL "" FORCE)
endforeach()
set(SDL2MIXER_MIDI_TIMIDITY ON CACHE BOOL "" FORCE)
add_subdirectory(${TP}/SDL2_mixer SDL2_mixer)

# ---------------------------------------------------------------- SDL2_ttf (vendored freetype)
set(SDL2TTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDL2TTF_HARFBUZZ OFF CACHE BOOL "" FORCE)
set(SDL2TTF_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2TTF_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${TP}/SDL2_ttf SDL2_ttf)

# ---------------------------------------------------------------- engines
add_subdirectory(bzip2)
add_subdirectory(onscripter)
add_subdirectory(mg)
