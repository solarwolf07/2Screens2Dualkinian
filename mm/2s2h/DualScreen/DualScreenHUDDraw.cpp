// 2Screens2Dualkinian: small drawing helpers for the bottom screen (native 320x240 coordinates of the buffer
// currently bound), and the pause screen's page panels. Game textures are resource paths, loaded at runtime from
// the player's own extracted archive.
#include "DualScreenHUD.h"

extern "C" {
#include "z64.h"
#include "macros.h"
#include "variables.h"
}
#include "assets/archives/icon_item_static/icon_item_static_yar.h"
#include "assets/interface/icon_item_jpn_static/icon_item_jpn_static.h"

// Pause-screen pages: 15 IA8 80x32 tiles each, 3 columns x 5 rows, listed column by column (the *PageBgTextures
// lists in z_kaleido_scope_NES.c). Indexed by DuoPausePanel.
static const char* sDuoPanelTiles[DUO_PANEL_COUNT][15] = {
    {
        gPauseSelectItem00ENGTex, gPauseSelectItem01Tex,    gPauseSelectItem02Tex,    gPauseSelectItem03Tex,
        gPauseSelectItem04Tex,    gPauseSelectItem10ENGTex, gPauseSelectItem11Tex,    gPauseSelectItem12Tex,
        gPauseSelectItem13Tex,    gPauseSelectItem14Tex,    gPauseSelectItem20ENGTex, gPauseSelectItem21Tex,
        gPauseSelectItem22Tex,    gPauseSelectItem23Tex,    gPauseSelectItem24Tex,
    },
    {
        gPauseMap00Tex, gPauseMap01Tex, gPauseMap02Tex, gPauseMap03Tex, gPauseMap04Tex,
        gPauseMap10ENGTex, gPauseMap11Tex, gPauseMap12Tex, gPauseMap13Tex, gPauseMap14Tex,
        gPauseMap20Tex, gPauseMap21Tex, gPauseMap22Tex, gPauseMap23Tex, gPauseMap24Tex,
    },
    {
        gPauseQuestStatus00ENGTex, gPauseQuestStatus01Tex,    gPauseQuestStatus02Tex,    gPauseQuestStatus03Tex,
        gPauseQuestStatus04Tex,    gPauseQuestStatus10ENGTex, gPauseQuestStatus11Tex,    gPauseQuestStatus12Tex,
        gPauseQuestStatus13Tex,    gPauseQuestStatus14Tex,    gPauseQuestStatus20ENGTex, gPauseQuestStatus21Tex,
        gPauseQuestStatus22Tex,    gPauseQuestStatus23Tex,    gPauseQuestStatus24Tex,
    },
    {
        gPauseMasks00Tex, gPauseMasks01Tex, gPauseMasks02Tex, gPauseMasks03Tex, gPauseMasks04Tex,
        gPauseMasks10ENGTex, gPauseMasks11Tex, gPauseMasks12Tex, gPauseMasks13Tex, gPauseMasks14Tex,
        gPauseMasks20Tex, gPauseMasks21Tex, gPauseMasks22Tex, gPauseMasks23Tex, gPauseMasks24Tex,
    },
};

// Majora's Mask tints every pause page with one primitive colour (KaleidoScope_Draw in z_kaleido_scope_NES.c).
static const uint8_t kPanelTint[3] = { 180, 180, 120 };

extern "C" void DualScreenHUD_DrawRect(Gfx** gfxp, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t r,
                                       uint8_t g, uint8_t b, uint8_t a) {
    Gfx* gfx = *gfxp;
    if (x1 <= x0 || y1 <= y0 || !DualScreenHUD_GfxHasRoom(gfx)) {
        return;
    }
    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPSetScissor(gfx++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(gfx++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor(gfx++, 0, 0, r, g, b, a);
    gDPFillRectangle(gfx++, x0, y0, x1, y1);
    gDPPipeSync(gfx++);
    *gfxp = gfx;
}

extern "C" void DualScreenHUD_DrawTexture(Gfx** gfxp, const void* tex, int32_t fmt, int32_t siz, int32_t texW,
                                          int32_t texH, float x0, float y0, float x1, float y1, uint8_t r, uint8_t g,
                                          uint8_t b, uint8_t a) {
    Gfx* gfx = *gfxp;
    s32 dsdx;
    s32 dtdy;
    if (x1 <= x0 || y1 <= y0 || tex == nullptr || !DualScreenHUD_GfxHasRoom(gfx)) {
        return;
    }
    dsdx = (s32)((texW * 1024.0f) / (x1 - x0));
    dtdy = (s32)((texH * 1024.0f) / (y1 - y0));

    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPSetScissor(gfx++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetTextureFilter(gfx++, G_TF_BILERP);
    gDPSetTexturePersp(gfx++, G_TP_NONE);
    gDPSetCombineMode(gfx++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(gfx++, 0, 0, r, g, b, a);
    if (siz == G_IM_SIZ_32b) {
        gDPLoadTextureBlock(gfx++, tex, G_IM_FMT_RGBA, G_IM_SIZ_32b, texW, texH, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    } else if (siz == G_IM_SIZ_16b) {
        gDPLoadTextureBlock(gfx++, tex, fmt, G_IM_SIZ_16b, texW, texH, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    } else if (siz == G_IM_SIZ_4b) {
        gDPLoadTextureBlock_4b(gfx++, tex, fmt, texW, texH, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                               G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    } else {
        gDPLoadTextureBlock(gfx++, tex, fmt, G_IM_SIZ_8b, texW, texH, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    }
    gSPTextureRectangle(gfx++, (s32)(x0 * 4.0f), (s32)(y0 * 4.0f), (s32)(x1 * 4.0f), (s32)(y1 * 4.0f),
                        G_TX_RENDERTILE, 0, 0, dsdx, dtdy);
    gDPPipeSync(gfx++);
    *gfxp = gfx;
}

// Draws pause page `panel` (its own 240x160 texels: 3x5 tiles of 80x32) stretched over the 320x240 buffer.
extern "C" void DualScreenHUD_DrawPausePanel(Gfx** gfxp, int32_t panel) {
    if (panel < 0 || panel >= DUO_PANEL_COUNT) {
        return;
    }
    Gfx* gfx = *gfxp;
    const float kx = SCREEN_WIDTH / 240.0f; // screen pixels per texel
    const float ky = SCREEN_HEIGHT / 160.0f;
    const s32 dsdx = (s32)(1024.0f / kx + 0.5f);
    const s32 dtdy = (s32)(1024.0f / ky + 0.5f);

    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPSetScissor(gfx++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    gDPSetRenderMode(gfx++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetTextureFilter(gfx++, G_TF_BILERP);
    gDPSetTexturePersp(gfx++, G_TP_NONE);
    gDPSetCombineMode(gfx++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(gfx++, 0, 0, kPanelTint[0], kPanelTint[1], kPanelTint[2], 255);
    for (s32 col = 0; col < 3; col++) {
        for (s32 row = 0; row < 5; row++) {
            const s32 xl = (s32)(4.0f * col * 80 * kx + 0.5f);
            const s32 xh = (s32)(4.0f * (col + 1) * 80 * kx + 0.5f);
            const s32 yl = (s32)(4.0f * row * 32 * ky + 0.5f);
            const s32 yh = (s32)(4.0f * (row + 1) * 32 * ky + 0.5f);
            gDPPipeSync(gfx++);
            gDPLoadTextureBlock(gfx++, sDuoPanelTiles[panel][col * 5 + row], G_IM_FMT_IA, G_IM_SIZ_8b, 80, 32, 0,
                                G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK,
                                G_TX_NOLOD, G_TX_NOLOD);
            gSPTextureRectangle(gfx++, xl, yl, xh, yh, G_TX_RENDERTILE, 0, 0, dsdx, dtdy);
        }
    }
    gDPPipeSync(gfx++);
    *gfxp = gfx;
}
