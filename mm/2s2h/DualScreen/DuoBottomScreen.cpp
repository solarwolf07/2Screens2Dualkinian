// 2Screens2Dualkinian: the bottom screen. Draws the current page into the bottom-screen framebuffer (bound by
// Play_PostWorldDraw in z_play.c) and handles touch on it. Runs on the game thread, during the play draw.
// Ported from the Dualkinian (Ocarina of Time) Duo build and adapted to Majora's Mask.
//
// Pages, swapped with the pause screen's own Z/R side buttons and page-turn sounds:
//   Map          area name, the minimap, touch C-buttons and an Ocarina button
//   Checklist    randomizer checks (DuoChecklistPage.cpp), and the same touch item buttons
//   Quest Status the pause screen's quest page (DuoQuestPage.cpp)
//   Masks        the pause screen's mask page (DuoQuestPage.cpp)
//   Run Stats    play time, checks, day and time, and collectibles
// All game graphics are resource paths loaded at runtime from the player's own archive; the tracker's own shapes
// (boxes, markers) are drawn procedurally.
#include "DualScreenHUD.h"
#include "DuoBottomMenu.h"
#include "DuoChecklistPage.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "2s2h/BenPort.h"
#include "2s2h/ShipInit.hpp"
#include "2s2h/ShipUtils.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include <libultraship/bridge/consolevariablebridge.h>

extern "C" {
#include "z64.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
extern PlayState* gPlayState;
}
#include "assets/interface/parameter_static/parameter_static.h"
#include "assets/archives/icon_item_static/icon_item_static_yar.h"

namespace {

enum DuoPage { PAGE_MAP, PAGE_CHECKLIST, PAGE_QUEST, PAGE_MASKS, PAGE_STATS, PAGE_COUNT };

// Page-swap buttons (gZButtonTex / gRButtonTex, IA8 24x32: the pause screen's own) at the left and right edges.
constexpr float kSideW = 30.0f, kSideH = 40.0f;
constexpr float kSideY0 = 100.0f;
constexpr float kLeftSideX0 = 3.0f;
constexpr float kRightSideX0 = 320.0f - 3.0f - kSideW;
constexpr float kSideHitPad = 10.0f;

// Map page: the area name across the title bar, and a dark window below it where the minimap is centred and zoomed
// to fit, above the touch item buttons.
constexpr float kTitleBarH = 30.0f;
constexpr float kMapBoxX0 = 38.0f, kMapBoxX1 = 282.0f;
constexpr float kMapBoxY0 = 33.0f;
constexpr float kMapBoxY1Full = 178.0f;    // above the Full layout's buttons
constexpr float kMapBoxY1Compact = 208.0f; // above the Compact layout's row
constexpr float kMapBoxY1None = 220.0f;
constexpr float kMapMaxZoom = 2.5f;
constexpr float kMapPad = 4.0f;

// Touch item buttons (C-buttons, Ocarina), shown on the Map and Checklist pages in one of two layouts chosen per
// page in Settings > Dual Screen. DuoChecklistPage.cpp ends its list above them.
struct RoundButton {
    float x, y;
};
struct ButtonLayout {
    RoundButton cLeft, cDown, cRight, ocarina;
    float radius;
};
// Full: the C-buttons as a diamond on the right, the Ocarina on the left.
constexpr ButtonLayout kFullLayout = { { 214.0f, 194.0f }, { 240.0f, 214.0f }, { 266.0f, 194.0f }, { 72.0f, 204.0f },
                                       13.0f };
// Compact: one row along the bottom edge.
constexpr ButtonLayout kCompactLayout = {
    { 214.0f, 222.0f }, { 240.0f, 222.0f }, { 266.0f, 222.0f }, { 58.0f, 222.0f }, 11.0f
};
enum ButtonStyle { BUTTONS_FULL, BUTTONS_COMPACT, BUTTONS_NONE };

constexpr float kTapSlop = 6.0f;
constexpr int kOcarinaPressFrames = 3;
constexpr int kOcarinaTimeoutDraws = 10; // give up if the player never reads the press (e.g. a cutscene starts)

enum Target { T_NONE, T_SIDE_LEFT, T_SIDE_RIGHT, T_PAGE, T_C_LEFT, T_C_DOWN, T_C_RIGHT, T_OCARINA };

// Touch state, in native coordinates.
bool sFingerDown = false;
Target sTarget = T_NONE;
float sDownX = 0.0f, sDownY = 0.0f, sCurX = 0.0f, sCurY = 0.0f;
float sStatsScroll = 0.0f;
float sStatsLastY = 0.0f;
bool sStatsDragging = false;

// Buttons the touch screen holds down this frame, merged into the player's input (OnPassPlayerInputs).
u16 sTouchButtons = 0;
u16 sPrevTouchButtons = 0;
int sOcarinaPendingFrames = 0; // while > 0, C-left plays the ocarina (VB_GET_ITEM_ON_BUTTON)
int sOcarinaTimeout = 0;       // bottom-screen draws left before a pending ocarina press is dropped

int CurrentPage() {
    int page = CVarGetInteger(DUO_CVAR_PAGE, PAGE_MAP);
    return (page >= 0 && page < PAGE_COUNT) ? page : PAGE_MAP;
}

// The item-button layout on `page`, or nullptr when that page shows none.
const ButtonLayout* PageLayout(int page) {
    int style = BUTTONS_NONE;
    if (page == PAGE_MAP) {
        style = CVarGetInteger(DUO_CVAR_MAP_BUTTONS, BUTTONS_FULL);
    } else if (page == PAGE_CHECKLIST) {
        style = CVarGetInteger(DUO_CVAR_CHECKLIST_BUTTONS, BUTTONS_COMPACT);
    }
    switch (style) {
        case BUTTONS_FULL:
            return &kFullLayout;
        case BUTTONS_COMPACT:
            return &kCompactLayout;
        default:
            return nullptr;
    }
}

void SwapPage(int step) {
    int page = ((CurrentPage() + step) % PAGE_COUNT + PAGE_COUNT) % PAGE_COUNT;
    CVarSetInteger(DUO_CVAR_PAGE, page);
    CVarSave();
    Audio_PlaySfx(step < 0 ? NA_SE_SY_WIN_SCROLL_LEFT : NA_SE_SY_WIN_SCROLL_RIGHT);
}

// Maps a bottom-screen surface pixel to the 320x240 layout (the buffer is shown letterboxed at 4:3).
bool SurfaceToNative(float sx, float sy, float* nx, float* ny) {
    int32_t width = 0;
    int32_t height = 0;
    if (!DualScreenHUD_GetSecondarySize(&width, &height) || width <= 0 || height <= 0) {
        return false;
    }
    float vpX = 0.0f, vpY = 0.0f, vpW = (float)width, vpH = (float)height;
    const float aspect = 320.0f / 240.0f;
    if ((float)width / (float)height > aspect) {
        vpW = height * aspect;
        vpX = (width - vpW) / 2.0f;
    } else {
        vpH = width / aspect;
        vpY = (height - vpH) / 2.0f;
    }
    *nx = (sx - vpX) * 320.0f / vpW;
    *ny = (sy - vpY) * 240.0f / vpH;
    return true;
}

bool InCircle(const RoundButton& b, float radius, float x, float y) {
    float dx = x - b.x;
    float dy = y - b.y;
    return dx * dx + dy * dy <= (radius + 4.0f) * (radius + 4.0f);
}

bool OwnsOcarina() {
    return INV_CONTENT(ITEM_OCARINA_OF_TIME) == ITEM_OCARINA_OF_TIME;
}

// Whether a touch item press can do anything now: in gameplay, unpaused, no cutscene or message, and (for the
// ocarina) not where the game itself blocks it.
bool CanUseTouchItemsNow(PlayState* play) {
    if (play == nullptr || play->pauseCtx.state != PAUSE_STATE_OFF || Play_InCsMode(play) ||
        play->msgCtx.msgMode != MSGMODE_NONE) {
        return false;
    }
    Player* player = GET_PLAYER(play);
    return player != nullptr && gSaveContext.save.saveInfo.playerData.health != 0;
}

bool CanUseOcarinaNow(PlayState* play) {
    return OwnsOcarina() && CanUseTouchItemsNow(play) && play->interfaceCtx.restrictions.tradeItems == 0;
}

Color_RGB8 CButtonColor() {
    return Color_RGB8{ 255, 240, 0 };
}

void DrawRoundButton(Gfx** gfxp, const RoundButton& b, float radius, Color_RGB8 color, u8 alpha, bool pressed) {
    float r = pressed ? radius - 1.5f : radius;
    DualScreenHUD_DrawTexture(gfxp, gButtonBackgroundTex, G_IM_FMT_IA, G_IM_SIZ_8b, 32, 32, b.x - r, b.y - r, b.x + r,
                              b.y + r, color.r, color.g, color.b, alpha);
}

void DrawItemIcon(Gfx** gfxp, const RoundButton& b, float radius, u8 item, u8 alpha, bool pressed) {
    if (item >= ARRAY_COUNT(gItemIcons)) {
        return;
    }
    float r = (pressed ? radius - 1.5f : radius) - 2.0f;
    DualScreenHUD_DrawTexture(gfxp, gItemIcons[item], G_IM_FMT_RGBA, G_IM_SIZ_32b, 32, 32, b.x - r, b.y - r, b.x + r,
                              b.y + r, 255, 255, 255, alpha);
}

// Ammo shown under an item, like the HUD's counters.
int AmmoFor(u8 item) {
    switch (item) {
        case ITEM_DEKU_STICK:
        case ITEM_DEKU_NUT:
        case ITEM_BOMB:
        case ITEM_BOMBCHU:
        case ITEM_MAGIC_BEANS:
        case ITEM_POWDER_KEG:
            return AMMO(item);
        case ITEM_BOW:
        case ITEM_BOW_FIRE:
        case ITEM_BOW_ICE:
        case ITEM_BOW_LIGHT:
            return AMMO(ITEM_BOW);
        default:
            return -1;
    }
}

void DrawCButton(Gfx** gfxp, std::vector<DuoText>& texts, const RoundButton& b, float radius, int cIndex,
                 bool pressed) {
    static const char* const kEmptyArrows[3] = { gEmptyCLeftArrowTex, gEmptyCDownArrowTex, gEmptyCRightArrowTex };
    const EquipSlot slot = (EquipSlot)(EQUIP_SLOT_C_LEFT + cIndex);
    const bool disabled = gSaveContext.buttonStatus[slot] == BTN_DISABLED;
    const u8 item = GET_CUR_FORM_BTN_ITEM(slot);
    const u8 alpha = disabled ? 90 : 255;
    Color_RGB8 color = CButtonColor();
    DrawRoundButton(gfxp, b, radius, color, (u8)(alpha * 0.85f), pressed);
    if (item < ITEM_FD) {
        DrawItemIcon(gfxp, b, radius, item, alpha, pressed);
        int ammo = AmmoFor(item);
        if (ammo >= 0) {
            std::string text = std::to_string(ammo);
            texts.push_back({ b.x - DuoText_Width(text, 0.5f) / 2.0f, b.y + radius - 8.0f, 0.5f, text, 255, 255, 255,
                              b.x + 20.0f });
        }
    } else {
        float r = radius;
        DualScreenHUD_DrawTexture(gfxp, kEmptyArrows[cIndex], G_IM_FMT_IA, G_IM_SIZ_8b, 32, 32, b.x - r, b.y - r,
                                  b.x + r, b.y + r, color.r, color.g, color.b, alpha);
    }
}

// The C-buttons and Ocarina button in `layout` (nothing if null).
void DrawItemButtons(Gfx** gfxp, const ButtonLayout* layout) {
    if (layout == nullptr) {
        return;
    }
    const float r = layout->radius;
    std::vector<DuoText> texts;
    DrawCButton(gfxp, texts, layout->cLeft, r, 0, sFingerDown && sTarget == T_C_LEFT);
    DrawCButton(gfxp, texts, layout->cDown, r, 1, sFingerDown && sTarget == T_C_DOWN);
    DrawCButton(gfxp, texts, layout->cRight, r, 2, sFingerDown && sTarget == T_C_RIGHT);

    if (OwnsOcarina()) {
        bool pressed = sFingerDown && sTarget == T_OCARINA;
        const u8 alpha = (gPlayState != nullptr && CanUseOcarinaNow(gPlayState)) ? 255 : 110;
        DrawRoundButton(gfxp, layout->ocarina, r, Color_RGB8{ 110, 160, 255 }, (u8)(alpha * 0.85f), pressed);
        DrawItemIcon(gfxp, layout->ocarina, r, ITEM_OCARINA_OF_TIME, alpha, pressed);
    }
    DuoText_Flush(gfxp, texts);
}

void DrawMapPage(PlayState* play, Gfx** gfxp) {
    std::vector<DuoText> texts;

    // Title bar: the area name over a dark band (the pause panel's own "MAP" lettering sits under it).
    DualScreenHUD_DrawRect(gfxp, 40, 3, 280, (s32)kTitleBarH - 3, 0, 0, 0, 190);
    std::string area = DuoChecklist_CurrentAreaName();
    if (!area.empty()) {
        const float scale = 0.85f;
        float width = std::min(DuoText_Width(area, scale), 236.0f);
        const float y = (kTitleBarH - 16.0f * scale) / 2.0f + 1.0f;
        texts.push_back({ 160.0f - width / 2.0f, y, scale, area, 255, 255, 255, 160.0f + width / 2.0f + 1.0f });
    }
    DuoText_Flush(gfxp, texts);
    texts.clear();

    float boxY1 = kMapBoxY1None;
    if (const ButtonLayout* layout = PageLayout(PAGE_MAP)) {
        boxY1 = (layout == &kFullLayout) ? kMapBoxY1Full : kMapBoxY1Compact;
    }
    DualScreenHUD_DrawRect(gfxp, (s32)kMapBoxX0, (s32)kMapBoxY0, (s32)kMapBoxX1, (s32)boxY1, 0, 0, 0, 170);
    if (DualScreenHUD_MinimapOnBottom()) {
        // MapDisp_DuoDrawMinimapInBox writes to OVERLAY_DISP, which is *gfxp (the bottom list, see z_play.c).
        MapDisp_DuoDrawMinimapInBox(play, (s32)(kMapBoxX0 + kMapPad), (s32)(kMapBoxY0 + kMapPad),
                                    (s32)(kMapBoxX1 - kMapPad), (s32)(boxY1 - kMapPad), kMapMaxZoom);
    }

    DrawItemButtons(gfxp, PageLayout(PAGE_MAP));
}

struct StatRow {
    std::string label;
    std::string value;
    const void* icon; // 32x32 RGBA32 icon or nullptr
};

std::string Number(s32 value) {
    return std::to_string(value);
}

std::string DayAndTime() {
    const s32 minutes = (s32)TIME_TO_MINUTES_F(CURRENT_TIME);
    const s32 hour = (minutes / 60) % 24;
    const s32 minute = minutes % 60;
    char buf[48];
    snprintf(buf, sizeof(buf), "Day %d, %d:%02d %s", (int)CURRENT_DAY, (hour % 12 == 0) ? 12 : hour % 12, minute,
             hour < 12 ? "AM" : "PM");
    return buf;
}

void DrawStatsPage(Gfx** gfxp) {
    std::vector<StatRow> rows;
    uint64_t playtime = gSaveContext.save.shipSaveInfo.filePlaytime;
    if (gSaveContext.save.shipSaveInfo.fileCompletedAt == 0 && gSaveContext.shipSaveContext.lastTimeLog != 0) {
        uint64_t now = GetUnixTimestamp();
        if (now > gSaveContext.shipSaveContext.lastTimeLog) {
            playtime += now - gSaveContext.shipSaveContext.lastTimeLog;
        }
    }
    rows.push_back({ "Play time", Ship_FormatTimeDisplay((uint32_t)(playtime / 100)), nullptr });
    int collected = 0;
    int total = 0;
    if (DuoChecklist_GetTotals(&collected, &total)) {
        rows.push_back({ "Checks found", std::to_string(collected) + " / " + std::to_string(total), nullptr });
    }
    rows.push_back({ "Time", DayAndTime(), gItemIcons[ITEM_OCARINA_OF_TIME] });
    int remains = 0;
    for (int i = 0; i < 4; i++) {
        remains += CHECK_QUEST_ITEM(QUEST_REMAINS_ODOLWA + i) ? 1 : 0;
    }
    rows.push_back({ "Boss remains", Number(remains) + " / 4", gItemIcons[ITEM_REMAINS_ODOLWA] });
    int masks = 0;
    for (int slot = SLOT_MASK_POSTMAN; slot < SLOT_MASK_POSTMAN + 24; slot++) {
        u8 item = gSaveContext.save.saveInfo.inventory.items[slot];
        masks += (item != ITEM_NONE && item < ITEM_FD) ? 1 : 0;
    }
    rows.push_back({ "Masks", Number(masks) + " / 24", gItemIcons[ITEM_MASK_DEKU] });
    int songs = 0;
    for (int i = 0; i < 12; i++) {
        songs += CHECK_QUEST_ITEM(QUEST_SONG_SONATA + i) ? 1 : 0;
    }
    rows.push_back({ "Songs", Number(songs), nullptr });
    const s32 hearts = gSaveContext.save.saveInfo.playerData.healthCapacity / 0x10;
    rows.push_back({ "Heart containers", Number(hearts) + " + " + Number(GET_QUEST_HEART_PIECE_COUNT) + "/4", nullptr });
    static const char* const kTemples[4] = { "Woodfall fairies", "Snowhead fairies", "Great Bay fairies",
                                             "Stone Tower fairies" };
    for (int i = 0; i < 4; i++) {
        rows.push_back({ kTemples[i], Number(gSaveContext.save.saveInfo.inventory.strayFairies[i]) + " / 15",
                         nullptr });
    }
    const u32 tokens = gSaveContext.save.saveInfo.skullTokenCount;
    rows.push_back({ "Swamp Skulltulas", Number((s32)((tokens >> 16) & 0xFFFF)) + " / 30", nullptr });
    rows.push_back({ "Ocean Skulltulas", Number((s32)(tokens & 0xFFFF)) + " / 30", nullptr });
    rows.push_back({ "Rupees", Number(gSaveContext.save.saveInfo.playerData.rupees), nullptr });
    rows.push_back({ "Bank", Number(HS_GET_BANK_RUPEES()), nullptr });

    std::vector<DuoText> texts;
    DualScreenHUD_DrawRect(gfxp, 40, 3, 280, (s32)kTitleBarH - 3, 0, 0, 0, 190);
    const std::string title = "Run Stats";
    texts.push_back({ 160.0f - DuoText_Width(title, 0.85f) / 2.0f, 6.0f, 0.85f, title, 255, 255, 255, 284.0f });
    DuoText_Flush(gfxp, texts);
    texts.clear();

    const float top = 36.0f;
    const float bottom = 220.0f;
    const float scale = 0.7f;
    const float rowH = std::max(DuoText_LineHeight(scale), 8.0f) + 2.0f;
    DualScreenHUD_DrawRect(gfxp, 36, (s32)top - 2, 284, (s32)bottom + 2, 0, 0, 0, 170);
    float maxScroll = std::max(0.0f, rows.size() * rowH - (bottom - top));
    sStatsScroll = std::clamp(sStatsScroll, 0.0f, maxScroll);

    for (size_t i = 0; i < rows.size(); i++) {
        float y = top + i * rowH - sStatsScroll;
        if (y < top - 1.0f || y + rowH > bottom + 1.0f) {
            continue;
        }
        if (i % 2 == 1) {
            DualScreenHUD_DrawRect(gfxp, 38, (s32)y - 1, 282, (s32)(y + rowH - 1), 60, 55, 30, 120);
        }
        if (rows[i].icon != nullptr) {
            DualScreenHUD_DrawTexture(gfxp, rows[i].icon, G_IM_FMT_RGBA, G_IM_SIZ_32b, 32, 32, 40.0f, y,
                                      40.0f + rowH - 2.0f, y + rowH - 2.0f, 255, 255, 255, 255);
        }
        texts.push_back({ 54.0f, y, scale, rows[i].label, 220, 220, 220, 180.0f });
        float valueWidth = DuoText_Width(rows[i].value, scale);
        texts.push_back({ 278.0f - valueWidth, y, scale, rows[i].value, 255, 230, 120, 282.0f });
    }
    DuoText_Flush(gfxp, texts, top - 1.0f, bottom + 1.0f);
}

void DrawSideButtons(Gfx** gfxp) {
    const bool leftPressed = sFingerDown && sTarget == T_SIDE_LEFT;
    const bool rightPressed = sFingerDown && sTarget == T_SIDE_RIGHT;
    DualScreenHUD_DrawTexture(gfxp, gZButtonTex, G_IM_FMT_IA, G_IM_SIZ_8b, 24, 32, kLeftSideX0, kSideY0,
                              kLeftSideX0 + kSideW, kSideY0 + kSideH, leftPressed ? 255 : 180, leftPressed ? 255 : 210,
                              255, 255);
    DualScreenHUD_DrawTexture(gfxp, gRButtonTex, G_IM_FMT_IA, G_IM_SIZ_8b, 24, 32, kRightSideX0, kSideY0,
                              kRightSideX0 + kSideW, kSideY0 + kSideH, rightPressed ? 255 : 180,
                              rightPressed ? 255 : 210, 255, 255);
}

Target HitTest(int page, float x, float y) {
    if (y >= kSideY0 - kSideHitPad && y <= kSideY0 + kSideH + kSideHitPad) {
        if (x <= kLeftSideX0 + kSideW + kSideHitPad / 2.0f) {
            return T_SIDE_LEFT;
        }
        if (x >= kRightSideX0 - kSideHitPad / 2.0f) {
            return T_SIDE_RIGHT;
        }
    }
    if (const ButtonLayout* layout = PageLayout(page)) {
        const float r = layout->radius;
        if (InCircle(layout->cLeft, r, x, y)) {
            return T_C_LEFT;
        }
        if (InCircle(layout->cDown, r, x, y)) {
            return T_C_DOWN;
        }
        if (InCircle(layout->cRight, r, x, y)) {
            return T_C_RIGHT;
        }
        if (OwnsOcarina() && InCircle(layout->ocarina, r, x, y)) {
            return T_OCARINA;
        }
    }
    return (page == PAGE_CHECKLIST || page == PAGE_STATS) ? T_PAGE : T_NONE;
}

bool StillOnTarget(Target target) {
    return HitTest(CurrentPage(), sCurX, sCurY) == target;
}

void HandleTouch(PlayState* play) {
    for (const DuoTouchEvent& ev : DuoTouch_TakeEventsForPages()) {
        float x = 0.0f;
        float y = 0.0f;
        if (!SurfaceToNative(ev.x, ev.y, &x, &y)) {
            continue;
        }
        const int page = CurrentPage();
        switch (ev.action) {
            case 0: // down
                sFingerDown = true;
                sDownX = sCurX = x;
                sDownY = sCurY = y;
                sTarget = HitTest(page, x, y);
                sStatsLastY = y;
                sStatsDragging = false;
                if (sTarget == T_PAGE && page == PAGE_CHECKLIST) {
                    DuoChecklistPage_Touch(0, x, y);
                }
                break;
            case 2: // move
                if (!sFingerDown) {
                    break;
                }
                sCurX = x;
                sCurY = y;
                if (sTarget == T_PAGE && page == PAGE_CHECKLIST) {
                    DuoChecklistPage_Touch(2, x, y);
                } else if (sTarget == T_PAGE && page == PAGE_STATS) {
                    if (!sStatsDragging && std::fabs(y - sDownY) > kTapSlop) {
                        sStatsDragging = true;
                    }
                    if (sStatsDragging) {
                        sStatsScroll -= y - sStatsLastY;
                    }
                    sStatsLastY = y;
                }
                break;
            case 1: // up
                sCurX = x;
                sCurY = y;
                if (sTarget == T_PAGE && page == PAGE_CHECKLIST) {
                    DuoChecklistPage_Touch(1, x, y);
                } else if (sTarget == T_SIDE_LEFT && StillOnTarget(T_SIDE_LEFT)) {
                    SwapPage(-1);
                } else if (sTarget == T_SIDE_RIGHT && StillOnTarget(T_SIDE_RIGHT)) {
                    SwapPage(1);
                } else if (sTarget == T_OCARINA && StillOnTarget(T_OCARINA)) {
                    if (CanUseOcarinaNow(play)) {
                        // A short C-left press goes through the game's normal item-button code; our
                        // VB_GET_ITEM_ON_BUTTON handler makes that press use the ocarina.
                        sOcarinaPendingFrames = kOcarinaPressFrames;
                        sOcarinaTimeout = kOcarinaTimeoutDraws;
                    } else {
                        Audio_PlaySfx(NA_SE_SY_ERROR);
                    }
                }
                sFingerDown = false;
                sTarget = T_NONE;
                break;
            default: // cancel
                if (sTarget == T_PAGE && page == PAGE_CHECKLIST) {
                    DuoChecklistPage_Touch(3, x, y);
                }
                sFingerDown = false;
                sTarget = T_NONE;
                break;
        }
    }

    // Touch C-buttons act as the real buttons for as long as the finger stays on them.
    if (DuoBottomMenu_IsOnBottom()) {
        sFingerDown = false;
        sTarget = T_NONE;
    }
    u16 buttons = 0;
    if (sFingerDown) {
        if (sTarget == T_C_LEFT && StillOnTarget(T_C_LEFT)) {
            buttons = BTN_CLEFT;
        } else if (sTarget == T_C_DOWN && StillOnTarget(T_C_DOWN)) {
            buttons = BTN_CDOWN;
        } else if (sTarget == T_C_RIGHT && StillOnTarget(T_C_RIGHT)) {
            buttons = BTN_CRIGHT;
        }
    }
    if (sOcarinaPendingFrames > 0) {
        buttons |= BTN_CLEFT;
    }
    sTouchButtons = buttons;
}

void RegisterDuoBottomScreen() {
    // Touch buttons join the controller's buttons in the input the player reads this frame.
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPassPlayerInputs>([](Input* input) {
        if (!DualScreenHUD_IsActive()) {
            sTouchButtons = 0;
            sPrevTouchButtons = 0;
            sOcarinaPendingFrames = 0;
            return;
        }
        const u16 pressed = sTouchButtons & ~sPrevTouchButtons;
        input->cur.button |= sTouchButtons;
        input->press.button |= pressed;
        sPrevTouchButtons = sTouchButtons;
        if (sOcarinaPendingFrames > 0) {
            sOcarinaPendingFrames--;
        }
    });
    // Ocarina touch button: while its C-left press is pending, C-left holds the ocarina.
    REGISTER_VB_SHOULD(VB_GET_ITEM_ON_BUTTON, {
        s32 slot = va_arg(args, int); // the item itself is the "result" argument, not a vararg
        ItemId* item = va_arg(args, ItemId*);
        if (sOcarinaPendingFrames > 0 && slot == EQUIP_SLOT_C_LEFT && OwnsOcarina()) {
            *item = ITEM_OCARINA_OF_TIME;
        }
    });
}

} // namespace

static RegisterShipInitFunc initFunc(RegisterDuoBottomScreen);

extern "C" void DuoBottomScreen_Draw(PlayState* play, Gfx** gfxp) {
    if (sOcarinaTimeout > 0 && --sOcarinaTimeout == 0) {
        sOcarinaPendingFrames = 0;
    }
    HandleTouch(play);

    // Backdrop: black first (the panel art is translucent), then the page's pause panel stretched over the buffer.
    static const int32_t kPagePanel[PAGE_COUNT] = { DUO_PANEL_MAP, DUO_PANEL_SELECT_ITEM, DUO_PANEL_QUEST,
                                                    DUO_PANEL_MASKS, DUO_PANEL_SELECT_ITEM };
    const int page = CurrentPage();
    DualScreenHUD_DrawRect(gfxp, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, 255);
    DualScreenHUD_DrawPausePanel(gfxp, kPagePanel[page]);

    switch (page) {
        case PAGE_MAP:
            DrawMapPage(play, gfxp);
            break;
        case PAGE_CHECKLIST:
            DuoChecklistPage_Draw(gfxp);
            DrawItemButtons(gfxp, PageLayout(PAGE_CHECKLIST));
            break;
        case PAGE_QUEST:
            DuoQuestPage_Draw(gfxp);
            break;
        case PAGE_MASKS:
            DuoMasksPage_Draw(gfxp);
            break;
        case PAGE_STATS:
            DrawStatsPage(gfxp);
            break;
    }
    DrawSideButtons(gfxp);
}
