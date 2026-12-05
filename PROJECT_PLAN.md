# Project Plan: 2Screens2Dualkinian

Status key: **DECIDED** (the owner chose it), **RECOMMENDED** (a planning suggestion), **UNVERIFIED** (must be
checked on the device or in the code).

## 1. Goal (DECIDED, 2026-12-05)

Bring the Dualkinian (Ocarina of Time, Ship of Harkinian) bottom-screen work to 2 Ship 2 Harkinian on Android,
following the same bottom-screen layout idea, implemented for Majora's Mask. The owner asked for as close to
parity as possible on the first build ("blast through it, fixes later").

Target device: Retroid Pocket Duo. Top screen 1920x1080; bottom screen 4:3 (reported 1280x960). The bottom
screen is a standard Android presentation display (verified on the OoT project).

## 2. Base (DECIDED)

linkzenic/2ship2harkinian-Ports, tag `v5.0.1.ports.5` (2Ship 5.0.1), by the same maintainer as the Dualkinian
base. Has 2Ship's randomizer and check tracker. Its libultraship has the same framebuffer and interpreter APIs as
Dualkinian's, so the renderer side ports almost verbatim.

App identity (DECIDED): repo `solarwolf07/2Screens2Dualkinian`; installs side by side with normal 2Ship
(application ID `com.mmrandods.twoship`, data folder `2S2H-Duo`); same signing key as Dualkinian (different
application IDs do not conflict).

## 3. Architecture (as built in duo-0.1.0)

Native code, all in `mm/2s2h/DualScreen/`:

| File | What it does |
| --- | --- |
| `DualScreenHUD.cpp/.h` | Offscreen 320x240 buffer, EGL present to the second display's Surface, JNI surface callbacks, CVar names |
| `DualScreenHUDDraw.cpp` | Rect/texture helpers; pause-page panels (Select Item, Map, Quest Status, Masks) |
| `DuoBottomScreen.cpp` | Page system, Z/R page buttons, touch, Map page, Run Stats page, touch C-buttons and Ocarina button |
| `DuoChecklistPage.cpp/.h` | Randomizer checklist, all-areas grid, hint page, shared text helpers |
| `DuoQuestPage.cpp` | Quest Status and Masks page contents, in the pause screen's own layout |
| `DuoFontText.c/.h` | Game-font and plain-font text |
| `DuoBottomMenu.cpp/.h` | Settings menu in its own ImGui context on the bottom screen; touch and controller input |
| `DuoHints.cpp/.h` | Hint text and general tips by check type |

Hooks in upstream files (each marked `2Screens2Dualkinian`):
- `mm/src/code/z_play.c` (`Play_PostWorldDraw`): draws the bottom screen into its buffer after `Interface_Draw`.
- `mm/src/code/z_parameter.c`: skips the top-screen minimap when it is on the bottom screen.
- `mm/src/code/z_map_disp.c`: `MapDisp_DuoDrawMinimapInBox`, which centres and zooms the minimap by pointing the
  HUD Editor's minimap values at a box for one draw call.
- `mm/2s2h/BenPort.cpp` (`RunCommands`): `DualScreenHUD_PresentFrame()` after each frame.
- `mm/2s2h/BenGui/Menu.cpp`: menu on the bottom screen, flattened controller navigation, default focus.
- `mm/2s2h/BenGui/BenMenu.cpp`: Settings > Dual Screen.
- `mm/CMakeLists.txt`: links android, EGL, GLESv3.
- Android: `DualScreenManager.java`, `DualScreenHudPresentation.java`, hooks in `MainActivity.java`.

Randomizer data: the checklist reuses the check tracker's per-scene lists (`sceneChecks`, `sortedSceneIds`,
`initializeSceneChecks`, `GetCheckTrackerSceneName`, `GetScrollTargetScene` in `CheckTracker.cpp`, declared
`extern` in `DuoChecklistPage.cpp`). The in-logic search is a copy of the tracker's `RefreshChecksInLogic`, run on
load, scene change, item gain and every 90 frames (time of day matters in MM logic).

## 4. Differences from Dualkinian (by design)

- Pages: Map, Checklist, Quest Status, **Masks** (new), Run Stats. Page buttons are MM's own Z and R art.
- Panels: MM tints every pause page with one colour (180,180,120), so there are no per-page colours and no
  Cosmetics Editor link. The OoT "stone box" and "frame panel" rebuilds were measured on OoT textures and are not
  ported; content sits in dark boxes over the stretched pause page instead.
- Touch buttons: C-left/down/right and Ocarina (no Boots in MM). Touch presses are merged into the player's input
  through `OnPassPlayerInputs`; the Ocarina button makes a short C-left press play the ocarina
  (`VB_GET_ITEM_ON_BUTTON`), and respects the game's own "trade items" restriction.
- Areas are the check tracker's scenes (shops and grottos are folded into their parent area, as in the tracker).
  Check names in the list drop the area name at the front.
- Run Stats: 2Ship has no gameplay-stats system, so the page shows play time, checks, day and time, remains,
  masks, songs, hearts, Stray Fairies per temple, Gold Skulltulas, rupees and bank.
- Hints: the framework and a general tip for every check type are in; per-check hints are not written yet.

## 5. Build-chunk workflow (DECIDED, carried over from Dualkinian)

1. **Plan.** Investigate, post a short plan, wait for the owner's OK. (Exception: the owner asked for duo-0.1.0 to
   be built in one go without a plan stop.)
2. **Build autonomously.** Implement, commit, push to `android-duo`. GitHub Actions builds and signs the APK.
3. **Release.** Bump `duo-release/VERSION`, rewrite `duo-release/NOTES.md` (patch notes against the previous
   build). The workflow creates the release and refreshes the rolling `latest-duo` pre-release.
   Versioning: fix/polish rounds bump the patch number, new features the minor number.
4. **CI failures.** Read the log, fix, push again until green. Only a green build gets a release.
5. **Report.** Release link, patch notes summary, decisions made, and an on-device test checklist.

## 6. Local checks

No cmake or Android SDK on the dev PC. Changed files are syntax-checked with g++/gcc using the mm target's
include paths, header-only copies of ImGui (v1.91.9b-docking with libultraship's config patch), spdlog, json,
SDL2, tinyxml2, thread-pool, stb_image, the `CVAR_*` defines from `CMake/*-cvars.cmake`, and, for the Android
pass, `-D__ANDROID__` with Khronos EGL/GLES3 headers and small JNI/NDK stubs. This catches compile errors before
the ~20 minute CI run; it does not link. Lesson from duo-0.1.0: libultraship declares some bridge functions it
never implements (`CVarExists`), so check that any new LUS call has a definition in `libultraship/src`.
If CI fails without an obvious message, download the raw job log through the API (`gh run view --log` can be
truncated); the build step prints its errors at the end.

## 7. Next steps (RECOMMENDED)

- Device feedback on duo-0.1.0, then a polish round (layout, the Map page title band, minimap zoom).
- Per-check hints for MM, in the two-tier full-sentence style (start with hard-to-find checks: Stray Fairies,
  Gold Skulltulas, Bombers' Notebook events with day/time).
- Possibly: transformation-mask touch buttons on the Map page; Bombers' Notebook page.

## 8. Credits and licensing

- 2 Ship 2 Harkinian (HarbourMasters) and linkzenic's mobile port; libultraship. Check their licences before
  distributing more widely.
- Dual-screen approach from chilhaps/Shipwright-Android-Dual-Screen, via Dualkinian.
- Do not bundle ROMs or extracted assets. Hint text is original.
