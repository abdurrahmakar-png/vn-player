# MangaGamer (Higurashi) engine notes

VN Player's `engines/mg` reimplements the script player of MangaGamer's Unity releases of
*Higurashi When They Cry* (with or without the 07th-Mod patch). These notes describe the data
the engine reads; they were worked out from the public 07th-Mod chapter-1 scripts and the
documented behaviour of the original engine.

## Game data
Everything the engine needs is in `HigurashiEp0X_Data/StreamingAssets/` plus `tips.json` next to it:

| Path | Contents |
|---|---|
| `Update/*.txt` | Scripts (UTF-8, C-like). `init.txt` (07th-Mod) or `flow.txt` is the entry point. |
| `CompiledScripts/*.mg`, `CompiledUpdateScripts/*.mg` | The same scripts compiled ("MGSC" v1). The Steam release ships these; `Scripts/` and `Update/` text files override them by name. Read by `engines/mg/src/mgfile.cpp`. |
| `CG/`, `CGAlt/`, `OGSprites/`, `OGBackgrounds/` | PNG images; the artset (`ModAddArtset`, flag `GArtStyle`) picks the folder order. |
| `BGM/`, `SE/`, `voice/` (+ Mod variants) | OGG audio. |
| `../tips.json` | Tips: `{"0":[{Id, Script, UnlockChapter, Title, TitleJp}]}`. |

Fonts and all menus live inside Unity assets, so VN Player draws its own menus and uses system fonts.

## Script language
```
void main()
{
	int chapter;  char Item[2];
	chapter = LoadValueFromLocalWork( ChapterNumber );
	if (GetGlobalFlag(GADVMode)) { ClearMessage(); } else { OutputLineAll(NULL, "\n", Line_ContinueAfterTyping); }
	OutputLine(NULL, "日本語", NULL, "English", Line_Normal);
}
```
* `if` takes the then-branch only when the value is exactly 1.
* Bare identifiers are flags or declared variables. Flag names map to fixed numeric IDs
  (`engines/mg/src/memory.cpp`); local and global flags are separate tables.
* `Line_Normal`=0 (wait for tap, then clear), `Line_Continue`=1, `Line_WaitForInput`=2 (wait, keep text),
  `Line_ContinueAfterTyping`=3.
* Calls: `CallScript`/`CallSection` push a frame, `JumpScript`/`JumpSection` clear the stack,
  `ModCallScriptSection(file, block)` calls into another file.

## Flow (chapter 1)
`init` → `flow`: logos → `Title` (`TitleScreen()`, menu) → `ChapterPreview` → `Game` → `Day1..Day15_3`.
Each day ends with `SavePoint`, `SetDay` and `ViewTips` → `ShowChapterScreen()`; the screens report
back through the local flags `LOCALWORK_NO_RESULT` and `TipsMode` (see `Game::uiDone`).

## Graphics model
Virtual screen 480 units tall (width from `SetScreenAspect`, 16:9 with 07th-Mod), origin in the centre,
y down. 64 layers sorted by priority; priority ≥ 32 survives `DrawScene`. Images are scaled to 480 tall.
The finished picture is stretched to fill the window; text and menus are laid out for the window's own aspect.
`z` scales by `1 - z/400`. Sprite names ending in `_0/_1/_2` are lip-sync mouth frames.

## Tests
```
scripts/fetch-higurashi-testdata.sh
cmake -S engines/mg/tests -B build/mg-tests && cmake --build build/mg-tests -j
ctest --test-dir build/mg-tests --output-on-failure
```
`mg_headless` plays the whole chapter without graphics, tapping through every line and answering
every menu, and fails on script errors or unknown commands.
