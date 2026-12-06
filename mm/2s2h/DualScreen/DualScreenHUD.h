#ifndef DUAL_SCREEN_HUD_H
#define DUAL_SCREEN_HUD_H

// 2Screens2Dualkinian: bottom-screen support for dual-screen Android handhelds (Retroid Pocket Duo).
// Ported from the Dualkinian (Ship of Harkinian) Duo build. Single-screen devices are never affected:
// DualScreenHUD_IsActive() is always false for them, and every hook falls back to the normal behaviour.

#include <stdint.h>
#include <libultraship/libultra.h>

// Console variables (one place, so C and C++ code agree).
#define DUO_CVAR(name) "gDualScreen." name
#define DUO_CVAR_ENABLED DUO_CVAR("Enabled")                   // use the bottom screen (default on)
#define DUO_CVAR_MINIMAP_ON_BOTTOM DUO_CVAR("MinimapOnBottom") // minimap moves to the Map page (default on)
#define DUO_CVAR_PAGE DUO_CVAR("Page")                         // current bottom-screen page
#define DUO_CVAR_MAP_BUTTONS DUO_CVAR("MapButtons")            // 0 Full, 1 Compact, 2 None
#define DUO_CVAR_CHECKLIST_BUTTONS DUO_CVAR("ChecklistButtons")
#define DUO_CVAR_MENU_ON_BOTTOM DUO_CVAR("MenuOnBottom")       // settings menu on the bottom screen
#define DUO_CVAR_MENU_SWAP_AB DUO_CVAR("MenuSwapAB")
#define DUO_CVAR_GAME_FONT DUO_CVAR("GameFont")                // 1 game font, 0 plain debug font
#define DUO_CVAR_TEXT_SIZE DUO_CVAR("TextSize")                // 0 Small, 1 Normal, 2 Large
#define DUO_CVAR_LOGIC_ONLY DUO_CVAR("LogicOnly")
#define DUO_CVAR_HINTS DUO_CVAR("HintsEnabled")

#ifdef __cplusplus
extern "C" {
#endif

// True when a secondary (physically separate) display is attached and the "Use Bottom Screen" option is on.
uint8_t DualScreenHUD_IsActive(void);

// Lazily creates and returns the 320x240 offscreen framebuffer the bottom-screen pages are drawn into
// (gsSPSetFB / gsSPResetFB in Play_PostWorldDraw). Returns -1 on failure.
int32_t DualScreenHUD_GetFrameBufferId(void);

// Presents the bottom-screen framebuffer (or the settings menu texture) on the secondary display. Called once
// per rendered frame from RunCommands (BenPort.cpp) while the main GL context is current. No-op elsewhere.
void DualScreenHUD_PresentFrame(void);

// The bottom screen's own command list (double-buffered, much larger than the game's overlay buffer). Returns
// the start of this frame's list; the caller ends it with gSPEndDisplayList and calls it from OVERLAY_DISP.
Gfx* DualScreenHUD_BeginBottomList(void);
// False once `gfx` is near the end of the bottom list: drawing helpers then skip further commands instead of
// overflowing it.
uint8_t DualScreenHUD_GfxHasRoom(const Gfx* gfx);

// Switch the renderer to the buffer's fixed 4:3 aspect for the bottom-screen pass, and back.
void DualScreenHUD_BeginHudPass(void);
void DualScreenHUD_EndHudPass(void);

// Size in pixels of the secondary display's surface. Returns 0 if none is attached.
uint8_t DualScreenHUD_GetSecondarySize(int32_t* width, int32_t* height);

// Present this GL texture (the settings menu, see DuoBottomMenu.cpp) instead of the pages this frame.
void DualScreenHUD_ShowMenuTextureThisFrame(uint32_t glTexture);

// True when the minimap is drawn on the bottom screen (and so skipped in Interface_Draw).
uint8_t DualScreenHUD_MinimapOnBottom(void);

struct PlayState;

// Draws the bottom screen (current page, page-swap buttons) into the bound bottom-screen buffer and handles
// bottom-screen touch. DuoBottomScreen.cpp.
void DuoBottomScreen_Draw(struct PlayState* play, Gfx** gfxp);

// z_map_disp.c: draws the minimap centred in [x0,x1)x[y0,y1), zoomed to fit (at most maxZoom), by pointing the
// HUD Editor's minimap values at that spot for this one call. Draws to OVERLAY_DISP.
void MapDisp_DuoDrawMinimapInBox(struct PlayState* play, s32 x0, s32 y0, s32 x1, s32 y1, f32 maxZoom);

// Drawing helpers (DualScreenHUDDraw.cpp), native 320x240 coordinates of the buffer currently bound.
void DualScreenHUD_DrawRect(Gfx** gfxp, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t r, uint8_t g,
                            uint8_t b, uint8_t a);
// Texture `tex` (format/size given) stretched into [x0,x1)x[y0,y1), colour = texel * (r,g,b), alpha = texel * a.
void DualScreenHUD_DrawTexture(Gfx** gfxp, const void* tex, int32_t fmt, int32_t siz, int32_t texW, int32_t texH,
                               float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a);

// The pause screen's page panels (game textures, 3x5 tiles of 80x32 IA8), stretched over the whole buffer and
// tinted like the pause screen does it.
enum DuoPausePanel { DUO_PANEL_SELECT_ITEM, DUO_PANEL_MAP, DUO_PANEL_QUEST, DUO_PANEL_MASKS, DUO_PANEL_COUNT };
void DualScreenHUD_DrawPausePanel(Gfx** gfxp, int32_t panel);

// Quest Status page contents (remains, songs, notebook, ...) in the pause page's own layout. DuoQuestPage.cpp.
void DuoQuestPage_Draw(Gfx** gfxp);
// Masks page contents (the 6x4 mask grid) in the pause page's own layout. DuoQuestPage.cpp.
void DuoMasksPage_Draw(Gfx** gfxp);

#ifdef __cplusplus
}
#endif

#endif // DUAL_SCREEN_HUD_H
