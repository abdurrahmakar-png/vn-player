# NScripter backend: ONScripter-Jh -> libonscripter.so (SDL main entry point).
set(ONS ${TP}/onscripter-jh)
file(GLOB ONS_SRC ${ONS}/*.cpp ${ONS}/builtin_dll/*.cpp ${ONS}/renderer/*.cpp)
# Exclude the standalone archive tools (they have their own main()).
list(FILTER ONS_SRC EXCLUDE REGEX "/(nsaconv|nsadec|sarconv|sardec|nscriptdecode|simple_aviplay|conv_shared|AVIWrapper|LUAHandler)\\.cpp$")

add_library(onscripter SHARED ${ONS_SRC})
target_include_directories(onscripter PRIVATE ${ONS})
target_compile_definitions(onscripter PRIVATE
    ANDROID LINUX
    SDL_JAVA_PACKAGE_PATH=com_vnplayer_engine_ons
    USE_SIMD USE_SIMD_ARM_NEON USE_PARALLEL
    USE_BUILTIN_EFFECTS USE_BUILTIN_LAYER_EFFECTS
    ENABLE_1BYTE_CHAR)
target_compile_options(onscripter PRIVATE -O2 -Wno-everything -fno-strict-aliasing)
target_link_libraries(onscripter PRIVATE
    SDL2::SDL2 SDL2_image::SDL2_image SDL2_mixer::SDL2_mixer SDL2_ttf::SDL2_ttf
    bz2 GLESv2 log m)
