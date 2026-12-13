# MODLOG

Working notes for whoever touches this next. Game: **Geometry Dash 2.200, Windows x86** (`GeometryDash.exe` timestamp 1702921605, cocos2d-x in `libcocos2d.dll`, FMOD 2.x).

## Route
* Proxy DLL `XINPUT9_1_0.dll` (imported by libcocos2d) + MinHook. Geode uses the same file name, so the two cannot be installed together.
* `DllMain` hooks the exe entry point → there `CCApplication::run` → there everything else, when all DLLs are initialised.
* Cocos functions are found by export name. Addresses inside the exe are fixed offsets and are only used when the timestamp matches; on any other build the labels, sprites, 8-bit, FPS and 4K still install, the paragraph text, announcer events and levels do not.

## Text
* `CCLabelBMFont::setString` is the choke point. The English string stays in the label (the game reads it back), only the glyphs are Hebrew: the UTF-16 overload gets the visual-order text.
* Wrapped paragraphs go through `MultilineBitmapFont` (exe+0x48A40). The line splitter (0x496F0) reads widths from an int table at `this+0x1FC`, indexed by a **signed** char; the upper half of the table is uninitialised memory, so Hebrew widths must always be written there, never "if empty".
* Colour tags look letters up by tag = position in the text. The engine tags left to right, so the tags are renumbered after `createFontChars` (the call runs more than once per line).
* Level names may contain cp1255 Hebrew bytes; the hook converts them.

## Sprites
Words that are painted into the sheets are edited in video memory after `initWithData`. No image of the game is shipped. The full-screen switch recreates the GL context and reloads the sheets, so the edit runs again.

## Render
* 4K: the game draws into a 2160-line FBO (`glBindFramebuffer(0)` is redirected) and is scaled to the window with mipmaps. `setFrameSize` has to follow, and touches are scaled back.
* Full-screen switch must use `GameManager::reloadAll` (exe+0x12C590). `toggleFullScreen` alone leaves a black screen.
* FPS limit: QPC wait after the swap, vsync off while it is on.

## Announcer
WinRT `SpeechSynthesizer`, voice with language `he*` (Windows: Asaf), synthesised on a worker thread in 0–30 ms, played by FMOD from memory. `PlayLayer::destroyPlayer` is also called for the anti-cheat spike at x=0, so a death is "player+0x7B0 went from 0 to 1".

## Levels
* `levelgen.cpp`: spectral flux → autocorrelation tempo → dynamic-programming beat tracking; phrases of 16 beats get a mode by rank of loudness. Cube constants: gravity 2794 u/s², jump 603.7 u/s, 0.432 s in the air, speeds 251/312/387/468/576 u/s.
* Saved y = screen y − 90.
* The level enters the game as a `DS_Dictionary` → `GJGameLevel::dataLoaded` → `LocalLevelManager+0x124` (array) → `PlayLayer::scene` (ecx, edx, one stack argument, caller cleans).
* `GameManager+0x21C = 3` makes the exit go to the level's page.
* Song ids 99xxxxx: below 10,000,000 (above it the game looks in the music library) and far above real Newgrounds ids. File: `%LOCALAPPDATA%\GeometryDash\<id>.mp3`; FMOD looks at the content, so OGG/WAV/FLAC under that name work.
* **Oracle:** the generator also returns the route it had in mind. In `-Dev` builds `bot 1` plays it in the real game.

## Dev build
`build.ps1 -Dev` reads `gdhe\cmd.txt`: `wait N`, `shot file`, `click x y`, `key HEX`, `size W H`, `set name value`, `play i`, `week diff file`, `bot 0|1`, `speed f`, `until deaths`, `quit`, `pop`, `log text`.
