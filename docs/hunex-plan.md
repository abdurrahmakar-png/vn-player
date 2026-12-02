# Plan: Add HUNEX engine support (Witch on the Holy Night) to vn-player

## Context
vn-player is an Android-only app (Kotlin/Compose UI + native SDL2 engines, arm64). NScripter works via
ONScripter-Jh; Ren'Py and KiriKiri are detected and routed but only show a "coming soon" placeholder.
The user wants HUNEX added. HUNEX is the engine behind the Steam release of Mahoyo (Witch on the Holy
Night). The work has to be reverse engineered from the user's own copy at
`C:\Users\kalibre\Documents\WITCH ON THE HOLY NIGHT`.
That folder could not be shared with the cloud session, so **this plan is executed in a Claude Code
session running on the user's PC** (DESKTOP-EMIQMUM), with `abdurrahmakar-png/vn-player` cloned locally,
on branch `claude/charming-gauss-3oazbp`. Game files are read only and never committed.

## Phase 1: Reverse engineer the formats (read-only, on the PC)
Write throwaway Python analysis scripts in a scratch dir outside both the repo and the game folder.
- Inventory: list every file with its size and extension, and group by type.
- Archives (`.hfa` expected): hexdump the first 4 KB. Decode the magic (expected `HUNEXGGEFA10`), the
  entry count, and the table layout (name / offset / size / padding). Write `hfa_list.py` and
  `hfa_extract.py`, then check that the extracted sizes add up exactly to the archive.
- Inner formats, identified by magic and entropy in the extracted files:
  - script/text (`.ctd` or similar; check for XOR or other obfuscation and for the string encoding)
  - images (look for PNG/WebP, or a custom container with RGBA/compression)
  - audio (Ogg or other)
  - movies, fonts, and the layout of scenario/route control data
- Document everything in `docs/hunex-format.md`: byte layouts, decoding algorithms and open questions.
- Confirmed when all assets extract and decode into viewable images, playable audio and readable script text.

## Phase 2: Detection and routing in the app — DONE (cloud session; re-run unit tests on PC)
Follow the existing engine pattern:
- `app/src/main/java/com/vnplayer/library/Game.kt`: add `Engine.HUNEX("HUNEX")`.
- `library/EngineDetector.kt` `detectIn`: add a HUNEX rule (`*.hfa`, or whatever Phase 1 finds as the
  signature) ahead of NScripter. Update the NotFound message.
- `engine/EngineLauncher.kt`: add a `when` branch. The `when` is exhaustive, so the build fails until this is done.
- `engine/hunex/HunexActivity.kt`: currently an `EngineNotReadyActivity` placeholder; switch to `EngineActivity` with `getLibraries()` and `getArguments()`
  (`--root`, `--save-dir`), the same way `engine/ons/ONScripter.kt` does.
- `AndroidManifest.xml`: declare the activity with `android:process=":hunex"`, copying the existing engine entries.
- `EngineDetectorTest.kt` (HUNEX case), `README.md` engine table, and the empty-state text in `ui/LibraryScreen.kt`.

## Phase 3: Native HUNEX engine, `engines/hunex/` (C++17 on the shared SDL2 stack)
- `CMakeLists.txt` with `SDL_JAVA_PACKAGE_PATH=com_vnplayer_engine_hunex`, linking SDL2, SDL2_image,
  SDL2_mixer and SDL2_ttf. Add `add_subdirectory(hunex)` to `engines/CMakeLists.txt`.
- Modules:
  - `hfa.cpp`: archive reader that maps the archive and serves entries from it.
  - `assets.cpp`: decoders found in Phase 1.
  - `script.cpp`: interpreter for text, choices, bg/sprite/bgm/se commands and jumps.
  - `render.cpp`: SDL renderer, 16:9 letterbox, textbox, fades.
  - `audio.cpp`: SDL2_mixer.
  - `save.cpp`: saves in the save dir.
  - `input.cpp`: tap to advance, Escape opens the menu.
- MVP order: archive reader, then the first scene plays text over a background, then sprites and audio,
  then choices and saves, then transitions and movies (movies may stay out of scope).
- Host build: the same reader and decoders compile as a desktop CLI (`engines/hunex/tools/`) for fast
  testing against the real files on the PC.

## Verification
- `./gradlew :app:testDebugUnitTest`, which includes the new HUNEX detection test.
- Run the host CLI against the user's `.hfa` files: it should list and extract everything and decode a
  sample of the images and scripts.
- `scripts/fetch-deps.sh` followed by `./gradlew assembleDebug`. Note that `gradle.properties:3`
  hardcodes a macOS JDK path, which needs overriding on Windows.
- Install the APK on a phone, copy the game folder over, add it in the library, and confirm it is
  detected as HUNEX and the first scene plays.

## Phase 4: Push and release
- Commit the code and `docs/hunex-format.md` (no game files or extracted assets; add them to
  `.gitignore` if needed). Push to `claude/charming-gauss-3oazbp` with `git push -u origin claude/charming-gauss-3oazbp`.
- Build the release APK: `./gradlew assembleRelease`, which is debug-key signed per `app/build.gradle.kts`.
- Create a GitHub release, e.g. tag `v0.2.0-hunex`, targeting the pushed branch. Write notes listing
  HUNEX support and its known limitations, attach the APK, and use `gh api` (`POST repos/.../releases`,
  then upload the asset).
