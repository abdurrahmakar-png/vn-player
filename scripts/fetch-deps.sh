#!/bin/sh
# Downloads the engine/library sources into third_party/ (pinned versions).
set -e
cd "$(dirname "$0")/.."
mkdir -p third_party && cd third_party
get() { [ -d "$2" ] || git clone -q --depth 1 ${3:+--branch "$3"} "$1" "$2"; echo "ok  $2"; }
get https://github.com/libsdl-org/SDL        SDL2       release-2.32.10
get https://github.com/libsdl-org/SDL_image  SDL2_image release-2.8.8
get https://github.com/libsdl-org/SDL_mixer  SDL2_mixer release-2.8.2
get https://github.com/libsdl-org/SDL_ttf    SDL2_ttf   release-2.24.0
git -C SDL2_ttf submodule update --init --depth 1 external/freetype
get https://gitlab.com/bzip2/bzip2.git       bzip2
# ONScripter-Jh has no releases: pin the commit our patches are made against, then apply them.
ONS_COMMIT=6b098c77962f102cd43b15b50047faf8cce0a163
if [ ! -d onscripter-jh ]; then
    git init -q onscripter-jh
    git -C onscripter-jh remote add origin https://github.com/jh10001/ONScripter-Jh
    git -C onscripter-jh fetch -q --depth 1 origin "$ONS_COMMIT"
    git -C onscripter-jh checkout -q FETCH_HEAD
fi
echo "ok  onscripter-jh"
for p in ../engines/onscripter/patches/*.patch; do
    patch=$(cd "$(dirname "$p")" && pwd)/$(basename "$p")
    if git -C onscripter-jh apply --reverse --check "$patch" 2>/dev/null; then
        echo "ok  $(basename "$p") (already applied)"
    else
        git -C onscripter-jh apply "$patch"
        echo "ok  $(basename "$p")"
    fi
done
