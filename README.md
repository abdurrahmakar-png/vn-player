# VN Player

Android app that runs visual novels from several engines in one app:

| Engine    | Backend                        | Status        |
|-----------|--------------------------------|---------------|
| NScripter | ONScripter-Jh (C++/SDL2)       | Phase 2: built |
| Ren'Py    | CPython + Ren'Py 7/8 runtimes  | Phase 3: todo |
| KiriKiri  | krkrz / Kirikiroid2 core       | Phase 4: todo |
| HUNEX     | Custom C++/SDL2 (reverse engineered) | Detection done, engine todo |
| Higurashi (MangaGamer, Steam) | Own C++/SDL2/GLES2 reimplementation (`engines/mg`) | Chapter 1: in progress |

Each engine runs in its own Android process (`:ons`, `:renpy`, `:krkr`, `:hunex`, `:mg`), so a crashing game never takes down the launcher.

## Build (macOS)
    scripts/fetch-deps.sh
    ./gradlew assembleDebug
APK: `app/build/outputs/apk/debug/app-debug.apk` (arm64 phones).

ONScripter-Jh fixes live in `engines/onscripter/patches/`; `fetch-deps.sh` applies them (re-run it after
pulling). Archive test: `sh engines/onscripter/tests/run.sh`.

Needs JDK 21 (path set in `gradle.properties`), Android SDK with compile SDK 37.2, NDK 28.2.13676358 and CMake 3.31.6.

## Using it on the phone
1. Install the APK and open **VN Player**, then grant **All files access**.
2. Copy a game folder to the phone (e.g. `Internal storage/VN/MyGame`).
3. Tap **Add game** and select that folder. The engine is detected automatically.
4. Tap a game to play it. Long-press a game for options (text encoding, remove).

In game: tap = click / advance, the ☰ button (top-right) or Back = the game's menu (Save / Load),
Back again within 2.5 s = quit to the library. NScripter also: two-finger tap = menu, swipe up = text
history, hold three fingers = skip.

Higurashi (Steam/MangaGamer release): copy the game's `HigurashiEp01_Data` folder (at least its
`StreamingAssets` folder and `tips.json`) to the phone and add that folder. Works with and without
the 07th-Mod patch. In game: tap = next line, hold = skip, Back or ☰ = menu (history, auto, skip,
ADV/NVL text, language). The picture is stretched to fill the screen. See `docs/higurashi-engine.md`.

Saves are stored in `Android/data/com.vnplayer/files/saves/<game>/` (deleted if the app is uninstalled).

## License
ONScripter-Jh is GPL-2.0, so this app as a whole is distributed under the GPL.
