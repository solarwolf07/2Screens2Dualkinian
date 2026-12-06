Fixes from the first Duo test of **2Screens2Dualkinian** (2 Ship 2 Harkinian 5.0.1 for the Retroid Pocket Duo).
Not an official 2 Ship 2 Harkinian release. Install over duo-0.1.0; your settings and saves stay.

### Fixed
- **Checklist and Run Stats pages froze the game.** Switching to either page stopped the picture and the sound
  until you switched back. Their text needed more drawing commands than the game's buffer holds, so the game
  dropped every frame. The bottom screen now has its own, much larger buffer.
- **Menu Scale did nothing** while the settings menu was on the bottom screen. The slider now resizes the menu.

### New
- **Settings > Dual Screen > Disable Touch Controls**: the same switch as in Settings > Touch Controls, so you
  can hide the main screen's touch controls from the Dual Screen tab. The bottom screen's touch buttons stay.

### Known limits
- The pause-page backgrounds are stretched to the bottom screen and darkened under the text.
