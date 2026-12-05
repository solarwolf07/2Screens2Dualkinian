#pragma once

// 2Screens2Dualkinian: the bottom screen's randomizer checklist page (C++ only). Reads 2Ship's randomizer state
// and the check tracker's per-scene check lists; writes nothing back except the logic-only event cache that the
// check tracker itself also recomputes. Coordinates are the bottom screen's native 320x240 space; the page uses
// x 36..284 (the page-swap buttons sit at the edges).

#include <libultraship/libultra.h>
#include <string>
#include <vector>

// Draws the page into the bound bottom-screen buffer.
void DuoChecklistPage_Draw(Gfx** gfxp);

// Touch on the page: action 0 = down, 1 = up, 2 = move, 3 = cancel; native coordinates.
void DuoChecklistPage_Touch(int action, float x, float y);

// Name of the area the player is in ("" if unknown). Works for any save.
std::string DuoChecklist_CurrentAreaName();

// Randomizer checks collected (or skipped) and total shown in the tracker. Returns false if not a rando save.
bool DuoChecklist_GetTotals(int* collected, int* total);

// Text with the game font (or the plain debug font, per the "Bottom Screen Font" option). Used by all
// bottom-screen pages so they look alike. Rows outside [clipTop, clipBottom) are not drawn.
struct DuoText {
    float x;
    float y;
    float scale;
    std::string text;
    u8 r, g, b;
    float maxX;
};
void DuoText_Flush(Gfx** gfxp, const std::vector<DuoText>& texts, float clipTop = 0.0f, float clipBottom = 240.0f);
float DuoText_Width(const std::string& text, float scale);
float DuoText_LineHeight(float scale);
