// 2Screens2Dualkinian: contents of the bottom screen's Quest Status and Masks pages, drawn over the stretched pause
// panels (DualScreenHUD_DrawPausePanel).
//
// Positions follow the game's own pause screen (sQuestVtxRect* and the mask grid in KaleidoScope_SetVertices,
// z_kaleido_scope_NES.c; the drawing in z_kaleido_collect.c and z_kaleido_mask.c), mapped from the pause page's
// coordinates (x -120..120, y 80..-80, y up) onto the 320x240 buffer. Display only: no cursor, no song playback,
// no equipping. Textures are resource paths, loaded at runtime from the player's own archive.
#include "DualScreenHUD.h"

extern "C" {
#include "z64.h"
#include "macros.h"
#include "variables.h"
}
#include "assets/archives/icon_item_static/icon_item_static_yar.h"

namespace {

// Quest slots, indexed like QuestItem: 0-3 remains, 4 shield, 5 sword, 6-17 songs, 18 Bombers' Notebook,
// 19 quiver, 20 bomb bag, 21 (unused), 22 heart pieces.
const s16 kSlotLeft[] = { 45,  78,  10,  45,  80,  11,  -109, -87,  -65, -41, -19, -18,
                          -109, -87, -65, -41, -19, -18, -103, 7,   82,  -110, -54 };
const s16 kSlotTop[] = { 62, 42, 42, 20, -9, -9, -20, -20, -20, -20, -20, -20,
                         2,  2,  2,  2,  2,  2,  54,  -44, -44, 34,  58 };
const s16 kSlotW[] = { 32, 32, 32, 32, 32, 32, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 32, 32, 32, 24, 48 };
const s16 kSlotH[] = { 32, 32, 32, 32, 32, 32, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 32, 32, 32, 24, 48 };

// Song note colours, Sonata .. Song of Soaring etc. (sQuestSongsPrim* in z_kaleido_collect.c).
const u8 kSongColors[12][3] = {
    { 150, 255, 100 }, { 255, 80, 40 },   { 100, 150, 255 }, { 255, 160, 0 },   { 255, 100, 255 }, { 255, 240, 100 },
    { 255, 255, 255 }, { 255, 255, 255 }, { 255, 255, 255 }, { 255, 255, 255 }, { 255, 255, 255 }, { 255, 255, 255 },
};

constexpr float PageToScreenX(float px) {
    return (px + 120.0f) * (SCREEN_WIDTH / 240.0f);
}
constexpr float PageToScreenY(float py) {
    return (80.0f - py) * (SCREEN_HEIGHT / 160.0f);
}

// Draws texture `tex` into the page-space rectangle with top-left (px, py) (y up) and size w x h.
void DrawPageTex(Gfx** gfxp, const void* tex, s32 fmt, s32 siz, s32 texW, s32 texH, float px, float py, float w,
                 float h, u8 r = 255, u8 g = 255, u8 b = 255, u8 a = 255) {
    DualScreenHUD_DrawTexture(gfxp, tex, fmt, siz, texW, texH, PageToScreenX(px), PageToScreenY(py),
                              PageToScreenX(px + w), PageToScreenY(py - h), r, g, b, a);
}

void DrawSlotIcon(Gfx** gfxp, s32 slot, const void* tex) {
    DrawPageTex(gfxp, tex, G_IM_FMT_RGBA, G_IM_SIZ_32b, 32, 32, kSlotLeft[slot], kSlotTop[slot], kSlotW[slot],
                kSlotH[slot]);
}

} // namespace

extern "C" void DuoQuestPage_Draw(Gfx** gfxp) {
    // Boss remains.
    for (s32 i = 0; i < 4; i++) {
        if (CHECK_QUEST_ITEM(QUEST_REMAINS_ODOLWA + i)) {
            DrawSlotIcon(gfxp, QUEST_REMAINS_ODOLWA + i, gItemIcons[ITEM_REMAINS_ODOLWA + i]);
        }
    }
    // Equipped shield and sword.
    if (GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD) != EQUIP_VALUE_SHIELD_NONE) {
        DrawSlotIcon(gfxp, QUEST_SHIELD,
                     gItemIcons[(ITEM_SHIELD_HERO - 1) + GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD)]);
    }
    if (GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) != EQUIP_VALUE_SWORD_NONE) {
        DrawSlotIcon(gfxp, QUEST_SWORD, gItemIcons[(ITEM_SWORD_KOKIRI - 1) + GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD)]);
    }
    // Songs: one coloured note each (the Lullaby's intro shows the Lullaby's note too, as on the pause screen).
    for (s32 i = 0; i < 12; i++) {
        const bool owned =
            CHECK_QUEST_ITEM(QUEST_SONG_SONATA + i) ||
            ((QUEST_SONG_SONATA + i) == QUEST_SONG_LULLABY && CHECK_QUEST_ITEM(QUEST_SONG_LULLABY_INTRO));
        if (owned) {
            const s32 slot = QUEST_SONG_SONATA + i;
            DrawPageTex(gfxp, gItemIconSongNoteTex, G_IM_FMT_IA, G_IM_SIZ_8b, 16, 24, kSlotLeft[slot],
                        kSlotTop[slot], kSlotW[slot], kSlotH[slot], kSongColors[i][0], kSongColors[i][1],
                        kSongColors[i][2], 255);
        }
    }
    // Bombers' Notebook.
    if (CHECK_QUEST_ITEM(QUEST_BOMBERS_NOTEBOOK)) {
        DrawSlotIcon(gfxp, QUEST_BOMBERS_NOTEBOOK, gItemIconBombersNotebookTex);
    }
    // Quiver and bomb bag upgrades.
    static const char* const kQuiver[3] = { gItemIconQuiver30Tex, gItemIconQuiver40Tex, gItemIconQuiver50Tex };
    static const char* const kBombBag[3] = { gItemIconBombBag20Tex, gItemIconBombBag30Tex, gItemIconBombBag40Tex };
    const s32 quiver = GET_CUR_UPG_VALUE(UPG_QUIVER);
    if (quiver >= 1 && quiver <= 3) {
        DrawSlotIcon(gfxp, QUEST_QUIVER, kQuiver[quiver - 1]);
    }
    const s32 bombBag = GET_CUR_UPG_VALUE(UPG_BOMB_BAG);
    if (bombBag >= 1 && bombBag <= 3) {
        DrawSlotIcon(gfxp, QUEST_BOMB_BAG, kBombBag[bombBag - 1]);
    }
    // Pieces of Heart towards the next container (1-3), in red like the pause screen.
    const s32 pieces = GET_QUEST_HEART_PIECE_COUNT;
    if (pieces >= 1 && pieces <= 3) {
        DrawPageTex(gfxp, gItemIcons[0x7A + pieces], G_IM_FMT_IA, G_IM_SIZ_8b, 48, 48, kSlotLeft[QUEST_HEART_PIECE],
                    kSlotTop[QUEST_HEART_PIECE], kSlotW[QUEST_HEART_PIECE], kSlotH[QUEST_HEART_PIECE], 255, 70, 50,
                    255);
    }
}

extern "C" void DuoMasksPage_Draw(Gfx** gfxp) {
    // 6x4 grid, row by row from the top-left (KaleidoScope_SetVertices): cells of 32, icons of 28 inset by 2.
    for (s32 row = 0; row < MASK_GRID_ROWS; row++) {
        for (s32 col = 0; col < MASK_GRID_COLS; col++) {
            const s32 slot = SLOT_MASK_POSTMAN + row * MASK_GRID_COLS + col;
            const u8 item = gSaveContext.save.saveInfo.inventory.items[slot];
            if (item == ITEM_NONE || item >= ITEM_FD) {
                continue;
            }
            const float x = -96.0f + col * 32.0f + 2.0f;
            const float y = 58.0f - row * 32.0f - 2.0f;
            DrawPageTex(gfxp, gItemIcons[item], G_IM_FMT_RGBA, G_IM_SIZ_32b, 32, 32, x, y, 28.0f, 28.0f);
        }
    }
}
