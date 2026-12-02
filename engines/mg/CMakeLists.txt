# MangaGamer (Higurashi) engine -> libmgengine.so (SDL main entry point, see src/main.cpp).
file(GLOB MG_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
list(FILTER MG_SRC EXCLUDE REGEX "/log_stderr\\.cpp$")
add_library(mgengine SHARED ${MG_SRC})
target_compile_features(mgengine PRIVATE cxx_std_17)
target_compile_options(mgengine PRIVATE -O2 -Wall -Wno-unused-parameter)
target_link_libraries(mgengine PRIVATE
    SDL2::SDL2 SDL2_image::SDL2_image SDL2_mixer::SDL2_mixer SDL2_ttf::SDL2_ttf GLESv2 log m)
