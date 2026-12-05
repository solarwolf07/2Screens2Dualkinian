# Project: 2Screens2Dualkinian (dual-screen 2 Ship 2 Harkinian for the Retroid Pocket Duo)

Goal: an Android build of 2 Ship 2 Harkinian (2Ship, the Majora's Mask PC port) that uses the second screen of
the Retroid Pocket Duo for the minimap, touch item buttons, an automatic randomizer check tracker, the Quest Status
and Masks pages, run stats, and the settings menu. It is the Majora's Mask sibling of **Dualkinian**, the user's
Ocarina of Time project (solarwolf07/Dualkinian, checked out in the sibling `ootrandods` folder; its Duo code in
`soh/soh/Enhancements/DualScreenHUD/` is the reference design).

The plan, decisions and status are in `PROJECT_PLAN.md`. Read it before doing any work.

## Hard rules

- NEVER commit or bundle Nintendo assets or ROMs. Game assets (icons, fonts, textures) are loaded at runtime from
  the player's own extracted archive. (`.github/workflows/privacy-scan.yml` rejects `.o2r`/`.otr` files.)
- The tracker's own UI elements (check marks, markers, panels) are original art or drawn procedurally.
- Hint text is written in our own words, as full sentences, in two tiers (hint, then a tap for the solution).
  Wikis are research only; do not paste their text. No commercial guide text.

## How to make changes

- Keep our changes an isolated patch: new files in `mm/2s2h/DualScreen/` plus small, commented hooks
  (`2Screens2Dualkinian:`) in upstream files. Do not reformat or refactor upstream code.
- Work in small chunks that each end in an APK the user installs on the Duo (see "Build-chunk workflow" in
  `PROJECT_PLAN.md`: short plan -> user OK -> autonomous build and versioned GitHub release with patch notes).
- Ask before: upgrading the build toolchain, changing submodule pins, or any large refactor.
- Do not invent APIs or file paths. Verify against the actual code, and say clearly when something is assumed.

## Environment

- The user is new to coding agents and terminals. Explain commands briefly.
- Claude Code cannot test on the device. Ask the user to test on the Duo and to paste `adb` output back.
- Base: linkzenic/2ship2harkinian-Ports tag `v5.0.1.ports.5` (2Ship 5.0.1), work branch `android-duo`.
  Remotes: `origin` (solarwolf07/2Screens2Dualkinian, a fork; builds the APK), `linkzenic`, `upstream`
  (HarbourMasters/2ship2harkinian).
- No Android SDK or cmake on the dev PC: APKs are built by GitHub Actions (`.github/workflows/duo-build.yml`).
  Local compile check: syntax-check changed files with g++ against header-only copies of the dependencies (see
  `PROJECT_PLAN.md`, "Local checks").
- In this shell `grep` is a wrapper function; use `command grep` for reliable results.
- App: name "2Screens2Dualkinian", application ID `com.mmrandods.twoship` (installs beside normal 2Ship and
  Dualkinian), data folder `2S2H-Duo`. Signed with the same key as Dualkinian (repo secrets).
