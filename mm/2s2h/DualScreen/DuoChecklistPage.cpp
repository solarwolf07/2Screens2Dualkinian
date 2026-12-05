// 2Screens2Dualkinian: the bottom screen's randomizer checklist page. See DuoChecklistPage.h.
// Ported from the Dualkinian (Ocarina of Time) checklist page; the areas are the check tracker's scenes.
//
// Layout (native 320x240; the page uses x 36..284):
//   top bar  : [<]  [areas grid]   Area title   [here]  [>]
//   counts   : collected/total and how many are in logic
//   list     : the viewed area's checks (drag to scroll), or the grid of all areas
//   hints    : tapping a check opens its hint page (DuoHints.cpp)
//   buttons  : the touch item buttons (drawn by DuoBottomScreen.cpp) below the list, if enabled
//
// Check states use markers drawn from rectangles (our own art, so they work with no game assets); area icons are
// game item icons loaded from the player's own archive.
#include "DuoChecklistPage.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "DualScreenHUD.h"
#include "DuoFontText.h"
#include "DuoHints.h"
#include "2s2h/ShipInit.hpp"
#include "2s2h/ShipUtils.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/Rando/Rando.h"
#include "2s2h/Rando/Logic/Logic.h"
#include "2s2h/Rando/StaticData/StaticData.h"
#include <libultraship/bridge/consolevariablebridge.h>

extern "C" {
#include "z64.h"
#include "macros.h"
#include "variables.h"
extern PlayState* gPlayState;
s16 Play_GetOriginalSceneId(s16 sceneId);
}
#include "assets/interface/parameter_static/parameter_static.h"

// From the check tracker (Rando/CheckTracker/CheckTracker.cpp): its per-scene lists of shuffled checks, in its own
// scene order, and its scene naming. Read only.
extern std::map<SceneId, std::set<RandoCheckId>> sceneChecks;
extern std::vector<SceneId> sortedSceneIds;
void initializeSceneChecks();
const char* GetCheckTrackerSceneName(SceneId sceneId);
SceneId GetScrollTargetScene(s32 rawSceneId);

// ---------------------------------------------------------------------------------------------------------
// Text drawing shared by the bottom-screen pages.

namespace {
bool UseGameFont() {
    return CVarGetInteger(DUO_CVAR_GAME_FONT, 1) != 0;
}
} // namespace

float DuoText_Width(const std::string& text, float scale) {
    return UseGameFont() ? DuoFont_Width(text.c_str(), scale) : 8.0f * (float)text.size();
}

float DuoText_LineHeight(float scale) {
    return UseGameFont() ? 16.0f * scale : 8.0f;
}

void DuoText_Flush(Gfx** gfxp, const std::vector<DuoText>& texts, float clipTop, float clipBottom) {
    if (texts.empty()) {
        return;
    }
    if (UseGameFont()) {
        // Clipped per glyph in software; see DuoFont_Draw.
        DuoFont_Begin(gfxp);
        for (const DuoText& t : texts) {
            if (t.y + 16.0f * t.scale + 1.0f < clipTop || t.y > clipBottom) {
                continue;
            }
            DuoFont_Draw(gfxp, t.x, t.y, t.scale, t.text.c_str(), t.r, t.g, t.b, t.maxX, clipTop, clipBottom);
        }
        return;
    }
    // Plain 8x8 debug font: fixed size; rows that don't fit the clip range are skipped.
    std::vector<std::string> cut;
    std::vector<const char*> strs;
    std::vector<s32> xs;
    std::vector<s32> ys;
    std::vector<u8> rgb;
    cut.reserve(texts.size());
    for (const DuoText& t : texts) {
        if (t.y < clipTop || t.y + 8.0f > clipBottom) {
            continue;
        }
        size_t room = t.maxX > t.x ? (size_t)((t.maxX - t.x) / 8.0f) : 0;
        cut.push_back(t.text.substr(0, room));
        xs.push_back((s32)t.x);
        ys.push_back((s32)t.y);
        rgb.push_back(t.r);
        rgb.push_back(t.g);
        rgb.push_back(t.b);
    }
    for (const std::string& s : cut) {
        strs.push_back(s.c_str());
    }
    DuoPlainText_Draw(gfxp, (s32)strs.size(), strs.data(), xs.data(), ys.data(), rgb.data());
}

// ---------------------------------------------------------------------------------------------------------
// Checklist state.

namespace {

constexpr SceneId kNoArea = SCENE_MAX;

constexpr float kLeft = 38.0f;
constexpr float kRight = 282.0f;
constexpr float kBarTop = 4.0f;
constexpr float kBarBottom = 22.0f;
constexpr float kContentTop = 33.0f; // counts line, areas grid and hint page start here
constexpr float kListTop = 45.0f;
constexpr float kTapSlop = 6.0f; // native pixels
constexpr u32 kLogicRefreshFrames = 90; // time of day matters in MM logic, so recheck now and then

// Top-bar buttons.
constexpr float kPrevX0 = 38.0f, kPrevX1 = 56.0f;
constexpr float kGridX0 = 58.0f, kGridX1 = 78.0f;
constexpr float kHereX0 = 242.0f, kHereX1 = 262.0f;
constexpr float kNextX0 = 264.0f, kNextX1 = 282.0f;

// Areas grid.
constexpr int kGridColumns = 3;
constexpr float kTileW = 80.0f;
constexpr float kTileH = 30.0f;
constexpr float kTileGap = 2.0f;

// Bottom of the list/grid: above the touch item buttons. Matches the layouts in DuoBottomScreen.cpp
// (0 = Full diamond, 1 = Compact row, 2 = none).
float ListBottom() {
    switch (CVarGetInteger(DUO_CVAR_CHECKLIST_BUTTONS, 1)) {
        case 0:
            return 176.0f;
        case 1:
            return 206.0f;
        default:
            return 220.0f;
    }
}

// Row text scale from "Checklist Text Size" (game font only; the plain font is a fixed 8 px).
float RowScale() {
    switch (CVarGetInteger(DUO_CVAR_TEXT_SIZE, 1)) {
        case 0:
            return 0.6f;
        case 2:
            return 0.85f;
        default:
            return 0.7f;
    }
}

// `text` cut to fit `width` at `scale`, ending in "..." when cut.
std::string FitText(const std::string& text, float scale, float width) {
    if (DuoText_Width(text, scale) <= width) {
        return text;
    }
    std::string cut = text;
    while (!cut.empty() && DuoText_Width(cut + "...", scale) > width) {
        cut.pop_back();
    }
    while (!cut.empty() && cut.back() == ' ') {
        cut.pop_back();
    }
    return cut + "...";
}

// ---- Check-state markers: 8x8 pixel shapes, each state a different shape (not just a colour).
using Glyph = const char* [8];
constexpr Glyph kCheckGlyph = {
    "       #", "      ##", "     ## ", "#   ##  ", "## ##   ", " ###    ", "  #     ", "        ",
};
constexpr Glyph kDiamondGlyph = {
    "   ##   ", "  ####  ", " ###### ", "########", "########", " ###### ", "  ####  ", "   ##   ",
};
constexpr Glyph kLockGlyph = {
    "  ####  ", " #    # ", " #    # ", "########", "########", "###  ###", "########", "########",
};
constexpr Glyph kSlashGlyph = {
    "      ##", "     ## ", "    ##  ", "   ##   ", "  ##    ", " ##     ", "##      ", "        ",
};

void DrawGlyphPass(Gfx** gfxp, const Glyph& glyph, s32 x, s32 y, u8 r, u8 g, u8 b, u8 a) {
    for (s32 row = 0; row < 8; row++) {
        const char* line = glyph[row];
        for (s32 col = 0; col < 8;) {
            if (line[col] != '#') {
                col++;
                continue;
            }
            s32 end = col;
            while (end < 8 && line[end] == '#') {
                end++;
            }
            DualScreenHUD_DrawRect(gfxp, x + col, y + row, x + end, y + row + 1, r, g, b, a);
            col = end;
        }
    }
}

// The glyph with a dark drop shadow, so it reads on any background.
void DrawGlyph(Gfx** gfxp, const Glyph& glyph, s32 x, s32 y, u8 r, u8 g, u8 b) {
    DrawGlyphPass(gfxp, glyph, x + 1, y + 1, 0, 0, 0, 200);
    DrawGlyphPass(gfxp, glyph, x, y, r, g, b, 255);
}

// ---- Area icons: a representative item per area (gItemIcons, 32x32 RGBA32, from the player's archive).
u8 AreaIcon(SceneId scene) {
    switch (scene) {
        // Clock Town
        case SCENE_CLOCKTOWER: return ITEM_OCARINA_OF_TIME;
        case SCENE_TOWN: return ITEM_MASK_POSTMAN;
        case SCENE_ICHIBA: return ITEM_MASK_ALL_NIGHT;
        case SCENE_BACKTOWN: return ITEM_MASK_GREAT_FAIRY;
        case SCENE_ALLEY: return ITEM_MASK_BREMEN;
        case SCENE_YADOYA: return ITEM_ROOM_KEY;
        case SCENE_MILK_BAR: return ITEM_MASK_ROMANI;
        case SCENE_SONCHONOIE: return ITEM_MASK_COUPLE;
        case SCENE_INSIDETOWER:
        case SCENE_OKUJOU: return ITEM_MASK_DEKU;
        case SCENE_TENMON_DAI: return ITEM_MOONS_TEAR;
        // Termina Field and the ranch
        case SCENE_00KEIKOKU: return ITEM_MASK_KAMARO;
        case SCENE_ROMANYMAE: return ITEM_POWDER_KEG;
        case SCENE_F01: return ITEM_BOW;
        case SCENE_KOEPONARACE: return ITEM_MASK_GARO;
        // Southern Swamp
        case SCENE_24KEMONOMITI: return ITEM_PICTOGRAPH_BOX;
        case SCENE_20SICHITAI:
        case SCENE_20SICHITAI2: return ITEM_DEED_LAND;
        case SCENE_26SARUNOMORI: return ITEM_MAGIC_BEANS;
        case SCENE_22DEKUCITY:
        case SCENE_DEKU_KING: return ITEM_DEED_SWAMP;
        case SCENE_KINSTA1: return ITEM_MASK_TRUTH;
        case SCENE_21MITURINMAE: return ITEM_MASK_DEKU;
        case SCENE_MITURIN:
        case SCENE_MITURIN_BS: return ITEM_REMAINS_ODOLWA;
        // Snowhead
        case SCENE_13HUBUKINOMITI: return ITEM_ARROW_FIRE;
        case SCENE_10YUKIYAMANOMURA:
        case SCENE_10YUKIYAMANOMURA2: return ITEM_SWORD_RAZOR;
        case SCENE_11GORONNOSATO:
        case SCENE_11GORONNOSATO2:
        case SCENE_16GORON_HOUSE: return ITEM_DEED_MOUNTAIN;
        case SCENE_17SETUGEN:
        case SCENE_17SETUGEN2:
        case SCENE_GORONRACE: return ITEM_MASK_DON_GERO;
        case SCENE_GORON_HAKA: return ITEM_MASK_GORON;
        case SCENE_14YUKIDAMANOMITI:
        case SCENE_12HAKUGINMAE: return ITEM_MASK_GORON;
        case SCENE_HAKUGIN:
        case SCENE_HAKUGIN_BS: return ITEM_REMAINS_GOHT;
        // Great Bay
        case SCENE_30GYOSON: return ITEM_HOOKSHOT;
        case SCENE_31MISAKI:
        case SCENE_33ZORACITY:
        case SCENE_BANDROOM: return ITEM_MASK_ZORA;
        case SCENE_TORIDE:
        case SCENE_KAIZOKU:
        case SCENE_PIRATE: return ITEM_ARROW_ICE;
        case SCENE_KINDAN2: return ITEM_DEED_OCEAN;
        case SCENE_SINKAI:
        case SCENE_LABO:
        case SCENE_FISHERMAN: return ITEM_BOTTLE;
        case SCENE_SEA:
        case SCENE_SEA_BS: return ITEM_REMAINS_GYORG;
        // Ikana
        case SCENE_IKANAMAE: return ITEM_MASK_STONE;
        case SCENE_BOTI:
        case SCENE_HAKASHITA:
        case SCENE_DANPEI2TEST: return ITEM_MASK_CAPTAIN;
        case SCENE_IKANA:
        case SCENE_TOUGITES:
        case SCENE_MUSICHOUSE: return ITEM_MASK_GIBDO;
        case SCENE_REDEAD:
        case SCENE_CASTLE:
        case SCENE_IKNINSIDE: return ITEM_SHIELD_MIRROR;
        case SCENE_SECOM: return ITEM_LETTER_TO_KAFEI;
        case SCENE_F40:
        case SCENE_F41: return ITEM_ARROW_LIGHT;
        case SCENE_INISIE_N:
        case SCENE_INISIE_R:
        case SCENE_INISIE_BS: return ITEM_REMAINS_TWINMOLD;
        case SCENE_KAKUSIANA: return ITEM_LENS_OF_TRUTH;
        // The Moon
        case SCENE_SOUGEN:
        case SCENE_LAST_DEKU:
        case SCENE_LAST_GORON:
        case SCENE_LAST_ZORA:
        case SCENE_LAST_LINK:
        case SCENE_LAST_BS: return ITEM_MASK_FIERCE_DEITY;
        default: return ITEM_NONE;
    }
}

void DrawAreaIcon(Gfx** gfxp, SceneId scene, float x, float y, float size, u8 alpha = 255) {
    const u8 item = AreaIcon(scene);
    if (item == ITEM_NONE) {
        return;
    }
    DualScreenHUD_DrawTexture(gfxp, gItemIcons[item], G_IM_FMT_RGBA, G_IM_SIZ_32b, 32, 32, x, y, x + size, y + size,
                              255, 255, 255, alpha);
}

bool sListDirty = true;  // rebuild the per-area check lists
bool sLogicDirty = true; // recompute which checks are in logic
u32 sLastLogicFrame = 0;
std::map<SceneId, std::vector<RandoCheckId>> sAreaChecks;
std::vector<SceneId> sAreas; // areas with at least one tracked check, in the check tracker's order
std::set<RandoCheckId> sInLogic;

SceneId sCurrentArea = kNoArea; // where the player is
SceneId sViewArea = kNoArea;    // what the list shows
bool sGridOpen = false;
float sListScroll = 0.0f;
float sGridScroll = 0.0f;

// Hint page. Solutions revealed per check are kept until the next save is loaded.
bool sHintOpen = false;
RandoCheckId sHintCheck = RC_UNKNOWN;
float sHintScroll = 0.0f;
std::map<RandoCheckId, int> sRevealed; // 1 once the solution is shown
struct HitBox {
    float x0, y0, x1, y1;
};
HitBox sRevealButton = { 0, 0, 0, 0 }; // last drawn "Show solution" button (empty when none)
struct RowHit {
    float y0, y1;
    RandoCheckId rc;
};
std::vector<RowHit> sRowHits; // list rows as last drawn, for tapping a check

bool HintsEnabled() {
    return CVarGetInteger(DUO_CVAR_HINTS, 1) != 0;
}

// Touch.
bool sFingerDown = false;
bool sDragging = false;
float sDownX = 0.0f, sDownY = 0.0f, sLastY = 0.0f;

void RebuildCheckLists() {
    sAreaChecks.clear();
    sAreas.clear();
    initializeSceneChecks(); // the check tracker's own grouping (shuffled checks only)
    for (SceneId scene : sortedSceneIds) {
        if (scene == SCENE_MAX) {
            continue;
        }
        auto it = sceneChecks.find(scene);
        if (it == sceneChecks.end() || it->second.empty()) {
            continue;
        }
        sAreaChecks[scene] = std::vector<RandoCheckId>(it->second.begin(), it->second.end());
        sAreas.push_back(scene);
    }
}

// The same reachability search as the check tracker's RefreshChecksInLogic (CheckTracker.cpp): explore from the
// current entrance's region, applying logic events until nothing new is found, then test each reachable region's
// checks. RANDO_EVENTS is a logic-only cache that the tracker also clears and rebuilds this way.
void RecalculateInLogic() {
    sInLogic.clear();
    for (int i = 0; i < RE_MAX; i++) {
        RANDO_EVENTS[i] = 0;
    }
    std::set<RandoRegionId> reachableRegions = {
        RR_MAX,
        Rando::Logic::GetRegionIdFromEntrance(gSaveContext.save.entrance),
    };
    std::unordered_map<RandoRegionId, Rando::Logic::RegionTimeState> regionTimeStates =
        Rando::Logic::InitializeRegionTimeStates(RR_MAX);
    std::set<std::pair<RandoEvent, std::function<bool()>>*> appliedEvents;

    bool changed = true;
    while (changed) {
        changed = false;
        auto prevSize = reachableRegions.size();
        std::set<RandoRegionId> regionsToExplore = reachableRegions;
        for (RandoRegionId regionId : regionsToExplore) {
            Rando::Logic::FindReachableRegions(regionId, reachableRegions, regionTimeStates);
        }
        for (RandoRegionId regionId : reachableRegions) {
            auto& randoRegion = Rando::Logic::Regions[regionId];
            Rando::Logic::SetCurrentRegionTime(regionTimeStates, regionId);
            for (auto& event : randoRegion.events) {
                if (!appliedEvents.contains(&event) && event.second()) {
                    RANDO_EVENTS[event.first]++;
                    appliedEvents.insert(&event);
                    changed = true;
                }
            }
        }
        if (reachableRegions.size() != prevSize) {
            changed = true;
        }
    }

    for (RandoRegionId regionId : reachableRegions) {
        auto& randoRegion = Rando::Logic::Regions[regionId];
        Rando::Logic::SetCurrentRegionTime(regionTimeStates, regionId);
        for (auto& [randoCheckId, accessLogicFunc] : randoRegion.checks) {
            auto& randoSaveCheck = RANDO_SAVE_CHECKS[randoCheckId];
            if (randoSaveCheck.shuffled && !randoSaveCheck.obtained && accessLogicFunc.first()) {
                sInLogic.insert(randoCheckId);
            }
        }
    }
}

bool IsCollected(RandoCheckId rc) {
    return RANDO_SAVE_CHECKS[rc].obtained;
}

bool IsSkipped(RandoCheckId rc) {
    return RANDO_SAVE_CHECKS[rc].skipped;
}

// Display order: in logic first, then not yet in logic, then skipped, then collected.
int DisplayRank(RandoCheckId rc) {
    if (IsCollected(rc)) {
        return 3;
    }
    if (IsSkipped(rc)) {
        return 2;
    }
    return sInLogic.count(rc) ? 0 : 1;
}

struct AreaCounts {
    int collected = 0;
    int total = 0;
    int inLogic = 0;
};

AreaCounts CountArea(SceneId area) {
    AreaCounts counts;
    auto it = sAreaChecks.find(area);
    if (it == sAreaChecks.end()) {
        return counts;
    }
    for (RandoCheckId rc : it->second) {
        counts.total++;
        if (IsCollected(rc) || IsSkipped(rc)) {
            counts.collected++;
        } else if (sInLogic.count(rc)) {
            counts.inLogic++;
        }
    }
    return counts;
}

std::string AreaName(SceneId area) {
    if (area == kNoArea) {
        return "Unknown area";
    }
    const char* name = GetCheckTrackerSceneName(area);
    return name != nullptr ? std::string(name) : std::string("Unknown area");
}

std::string Lower(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return out;
}

// The check's readable name (e.g. "Ancient Castle Of Ikana Piece Of Heart").
std::string CheckName(RandoCheckId rc) {
    return Rando::StaticData::CheckNames[rc];
}

// The check's name without its area at the front ("Piece Of Heart" in Ancient Castle of Ikana), for list rows.
std::string ShortCheckName(RandoCheckId rc, SceneId area) {
    std::string name = CheckName(rc);
    std::string lname = Lower(name);
    std::string areaName = AreaName(area);
    // Scene names may carry a note in brackets ("Southern Swamp (poison)") or start with "The ".
    size_t paren = areaName.find(" (");
    if (paren != std::string::npos) {
        areaName = areaName.substr(0, paren);
    }
    std::vector<std::string> prefixes = { Lower(areaName) };
    if (Lower(areaName).rfind("the ", 0) == 0) {
        prefixes.push_back(Lower(areaName.substr(4)));
    }
    for (const std::string& prefix : prefixes) {
        if (!prefix.empty() && lname.rfind(prefix, 0) == 0 && name.size() > prefix.size() + 1 &&
            name[prefix.size()] == ' ') {
            return name.substr(prefix.size() + 1);
        }
    }
    return name;
}

SceneId PlayerArea() {
    if (gPlayState == nullptr) {
        return kNoArea;
    }
    return GetScrollTargetScene(gPlayState->sceneId);
}

void UpdateState() {
    if (sListDirty) {
        sListDirty = false;
        RebuildCheckLists();
        sLogicDirty = true;
    }
    if (gPlayState != nullptr) {
        SceneId area = PlayerArea();
        if (area != kNoArea && area != sCurrentArea && sAreaChecks.count(area)) {
            // Follow the player into each new area automatically.
            sCurrentArea = area;
            sViewArea = area;
            sListScroll = 0.0f;
            sLogicDirty = true;
        }
    }
    if (sViewArea == kNoArea && !sAreas.empty()) {
        sViewArea = sAreas.front();
    }
    const u32 frame = gGameState != nullptr ? gGameState->frames : 0;
    if (frame - sLastLogicFrame >= kLogicRefreshFrames) {
        sLogicDirty = true;
    }
    if (sLogicDirty) {
        sLogicDirty = false;
        sLastLogicFrame = frame;
        RecalculateInLogic();
    }
}

void StepArea(int step) {
    if (sAreas.empty()) {
        return;
    }
    auto it = std::find(sAreas.begin(), sAreas.end(), sViewArea);
    int index = it == sAreas.end() ? 0 : (int)(it - sAreas.begin());
    const int count = (int)sAreas.size();
    index = ((index + step) % count + count) % count;
    sViewArea = sAreas[index];
    sListScroll = 0.0f;
}

void DrawButtonBox(Gfx** gfxp, float x0, float x1, bool active) {
    DualScreenHUD_DrawRect(gfxp, (s32)x0, (s32)kBarTop, (s32)x1, (s32)kBarBottom, active ? 90 : 40, active ? 110 : 50,
                           active ? 170 : 80, 230);
}

void DrawTopBar(Gfx** gfxp, std::vector<DuoText>& texts, const std::string& title) {
    // Background strip.
    DualScreenHUD_DrawRect(gfxp, (s32)kLeft - 2, 0, (s32)kRight + 2, (s32)kBarBottom + 2, 0, 0, 0, 150);

    if (!sGridOpen) {
        // Previous / next area: the game's C-button arrow shapes, turned into page arrows.
        DrawButtonBox(gfxp, kPrevX0, kPrevX1, false);
        DualScreenHUD_DrawTexture(gfxp, gEmptyCLeftArrowTex, G_IM_FMT_IA, G_IM_SIZ_8b, 32, 32, kPrevX0 - 1,
                                  kBarTop - 1, kPrevX1 + 1, kBarBottom + 1, 255, 255, 255, 255);
        DrawButtonBox(gfxp, kNextX0, kNextX1, false);
        DualScreenHUD_DrawTexture(gfxp, gEmptyCRightArrowTex, G_IM_FMT_IA, G_IM_SIZ_8b, 32, 32, kNextX0 - 1,
                                  kBarTop - 1, kNextX1 + 1, kBarBottom + 1, 255, 255, 255, 255);
    }

    // Areas grid button: a procedural 3x3 grid of squares.
    DrawButtonBox(gfxp, kGridX0, kGridX1, sGridOpen);
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            s32 x = (s32)kGridX0 + 4 + col * 4;
            s32 y = (s32)kBarTop + 3 + row * 4;
            DualScreenHUD_DrawRect(gfxp, x, y, x + 2, y + 2, 230, 230, 230, 255);
        }
    }

    // "Here" button: a procedural position marker (cross with a red centre).
    bool atHere = !sGridOpen && sViewArea == sCurrentArea;
    DrawButtonBox(gfxp, kHereX0, kHereX1, atHere);
    {
        s32 cx = (s32)((kHereX0 + kHereX1) / 2);
        s32 cy = (s32)((kBarTop + kBarBottom) / 2);
        DualScreenHUD_DrawRect(gfxp, cx - 5, cy - 1, cx + 5, cy + 1, 230, 230, 230, 255);
        DualScreenHUD_DrawRect(gfxp, cx - 1, cy - 5, cx + 1, cy + 5, 230, 230, 230, 255);
        DualScreenHUD_DrawRect(gfxp, cx - 3, cy - 3, cx + 3, cy + 3, 230, 60, 60, 255);
    }

    // Title (with the area's icon in the list view), centred between the buttons.
    const float titleScale = 0.75f;
    const float iconSize = 16.0f;
    const bool withIcon = !sGridOpen && AreaIcon(sViewArea) != ITEM_NONE;
    const float iconRoom = withIcon ? iconSize + 3.0f : 0.0f;
    const float left = kGridX1 + 4.0f;
    const float right = kHereX0 - 4.0f;
    std::string shown = FitText(title, titleScale, right - left - iconRoom);
    float width = DuoText_Width(shown, titleScale) + iconRoom;
    float x = left + (right - left - width) / 2.0f;
    if (withIcon) {
        DrawAreaIcon(gfxp, sViewArea, x, kBarTop + 1.0f, iconSize);
    }
    texts.push_back({ x + iconRoom, kBarTop + 1.0f, titleScale, shown, 255, 255, 255, right });
}

void DrawList(Gfx** gfxp) {
    std::vector<DuoText> texts;
    DrawTopBar(gfxp, texts, AreaName(sViewArea));

    AreaCounts counts = CountArea(sViewArea);
    char buf[64];
    snprintf(buf, sizeof(buf), "%d/%d collected", counts.collected, counts.total);
    std::string left = buf;
    snprintf(buf, sizeof(buf), "%d in logic", counts.inLogic);
    std::string right = buf;
    const float countScale = 0.6f;
    DualScreenHUD_DrawRect(gfxp, (s32)kLeft - 2, (s32)kContentTop - 2, (s32)kRight + 2, (s32)kListTop - 3, 0, 0, 0,
                           150);
    texts.push_back({ kLeft + 4.0f, kContentTop, countScale, left, 200, 200, 200, kRight });
    texts.push_back({ kRight - 4.0f - DuoText_Width(right, countScale), kContentTop, countScale, right, 255, 230, 0,
                      kRight });
    DuoText_Flush(gfxp, texts);
    texts.clear();

    // List backing.
    const float listBottom = ListBottom();
    DualScreenHUD_DrawRect(gfxp, (s32)kLeft - 2, (s32)kListTop - 2, (s32)kRight + 2, (s32)listBottom + 2, 0, 0, 0,
                           170);

    std::vector<RandoCheckId> ordered;
    auto it = sAreaChecks.find(sViewArea);
    if (it != sAreaChecks.end()) {
        ordered = it->second;
    }
    std::stable_sort(ordered.begin(), ordered.end(),
                     [](RandoCheckId a, RandoCheckId b) { return DisplayRank(a) < DisplayRank(b); });
    const bool logicOnly = CVarGetInteger(DUO_CVAR_LOGIC_ONLY, 0) != 0;

    const float rowScale = RowScale();
    const float scroll = std::round(sListScroll); // whole pixels, so text and stripes move together
    const float rowHeight = std::max(DuoText_LineHeight(rowScale), 9.0f) + 2.0f;
    const float markColumn = kLeft + 3.0f;
    const float nameColumn = markColumn + 12.0f;
    const bool hints = HintsEnabled();
    const float hintMarkW = hints ? 10.0f : 0.0f; // room for the "?" on rows that have a written hint
    sRowHits.clear();
    int rows = 0;
    for (RandoCheckId rc : ordered) {
        const Glyph* glyph;
        u8 mr, mg, mb; // marker colour
        u8 r, g, b;    // text colour
        bool inLogic = false;
        if (IsCollected(rc)) {
            glyph = &kCheckGlyph;
            mr = 90, mg = 230, mb = 90;
            r = 130, g = 170, b = 130;
        } else if (IsSkipped(rc)) {
            glyph = &kSlashGlyph;
            mr = mg = mb = 140;
            r = g = b = 130;
        } else if (sInLogic.count(rc)) {
            glyph = &kDiamondGlyph;
            mr = 255, mg = 220, mb = 0;
            r = 255, g = 245, b = 200;
            inLogic = true;
        } else {
            glyph = &kLockGlyph;
            mr = mg = mb = 150;
            r = g = b = 165;
        }
        if (logicOnly && !inLogic) {
            continue;
        }
        float y = std::round(kListTop + rows * rowHeight - scroll);
        if (y + rowHeight > kListTop && y < listBottom) {
            if (rows % 2 == 1) {
                s32 y0 = (s32)std::max(y - 1.0f, kListTop);
                s32 y1 = (s32)std::min(y + rowHeight - 1.0f, listBottom);
                if (y1 > y0) {
                    DualScreenHUD_DrawRect(gfxp, (s32)kLeft, y0, (s32)kRight, y1, 60, 55, 30, 120);
                }
            }
            s32 gy = (s32)(y + (rowHeight - 2.0f - 8.0f) / 2.0f);
            if (gy >= (s32)kListTop && gy + 9 <= (s32)listBottom) {
                DrawGlyph(gfxp, *glyph, (s32)markColumn, gy, mr, mg, mb);
            }
            std::string name =
                FitText(ShortCheckName(rc, sViewArea), rowScale, kRight - 2.0f - nameColumn - hintMarkW);
            float ty = y + (rowHeight - 2.0f - DuoText_LineHeight(rowScale)) / 2.0f;
            texts.push_back({ nameColumn, ty, rowScale, name, r, g, b, kRight - hintMarkW });
            if (hints && DuoHints_Find(rc) != nullptr) {
                texts.push_back({ kRight - 2.0f - DuoText_Width("?", rowScale), ty, rowScale, "?", 120, 200, 255,
                                  kRight });
            }
            sRowHits.push_back({ std::max(y, kListTop), std::min(y + rowHeight, listBottom), rc });
        }
        rows++;
    }
    if (rows == 0) {
        texts.push_back({ markColumn, kListTop + 2.0f, rowScale,
                          logicOnly ? "Nothing in logic here" : "No checks in this area", 150, 150, 150, kRight });
    }
    float maxScroll = std::max(0.0f, rows * rowHeight - (listBottom - kListTop));
    sListScroll = std::clamp(sListScroll, 0.0f, maxScroll);
    DuoText_Flush(gfxp, texts, kListTop, listBottom);
}

// Splits a tile label into up to two lines that fit `width`.
std::vector<std::string> WrapTwoLines(const std::string& text, float scale, float width) {
    if (DuoText_Width(text, scale) <= width) {
        return { text };
    }
    size_t best = std::string::npos;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == ' ' && DuoText_Width(text.substr(0, i), scale) <= width) {
            best = i;
        }
    }
    if (best == std::string::npos) {
        return { text };
    }
    return { text.substr(0, best), text.substr(best + 1) };
}

void DrawGrid(Gfx** gfxp) {
    std::vector<DuoText> texts;
    DrawTopBar(gfxp, texts, "All areas");
    DuoText_Flush(gfxp, texts);
    texts.clear();

    const float gridTop = kContentTop;
    const float gridBottom = ListBottom();
    const int count = (int)sAreas.size();
    const int gridRows = (count + kGridColumns - 1) / kGridColumns;
    float maxScroll = std::max(0.0f, gridRows * (kTileH + kTileGap) - (gridBottom - gridTop));
    sGridScroll = std::clamp(sGridScroll, 0.0f, maxScroll);
    DualScreenHUD_DrawRect(gfxp, (s32)kLeft - 2, (s32)gridTop - 2, (s32)kRight + 2, (s32)gridBottom + 2, 0, 0, 0,
                           120);

    const float nameScale = 0.5f;
    for (int i = 0; i < count; i++) {
        SceneId area = sAreas[i];
        float x0 = kLeft + (i % kGridColumns) * (kTileW + kTileGap);
        float y0 = gridTop + (i / kGridColumns) * (kTileH + kTileGap) - std::round(sGridScroll);
        if (y0 + kTileH < gridTop || y0 > gridBottom) {
            continue;
        }
        AreaCounts counts = CountArea(area);
        bool done = counts.total > 0 && counts.collected == counts.total;
        u8 bgR = 45, bgG = 40, bgB = 25;
        if (area == sCurrentArea) {
            bgR = 110, bgG = 90, bgB = 40;
        } else if (done) {
            bgR = 25, bgG = 60, bgB = 35;
        }
        s32 ty0 = (s32)std::max(y0, gridTop);
        s32 ty1 = (s32)std::min(y0 + kTileH, gridBottom);
        if (ty1 > ty0) {
            DualScreenHUD_DrawRect(gfxp, (s32)x0, ty0, (s32)(x0 + kTileW), ty1, bgR, bgG, bgB, 230);
        }
        const float iconSize = 18.0f;
        const float iconY = y0 + (kTileH - iconSize) / 2.0f;
        if (iconY >= gridTop && iconY + iconSize <= gridBottom) {
            DrawAreaIcon(gfxp, area, x0 + 2.0f, iconY, iconSize, done ? 150 : 255);
        }
        const float textX = x0 + iconSize + 4.0f;
        const float textW = x0 + kTileW - 2.0f - textX;

        std::vector<std::string> lines = WrapTwoLines(AreaName(area), nameScale, textW);
        float ty = y0 + 1.0f;
        for (const std::string& line : lines) {
            texts.push_back(
                { textX, ty, nameScale, FitText(line, nameScale, textW), 255, 255, 255, x0 + kTileW - 2.0f });
            ty += DuoText_LineHeight(nameScale);
        }
        char buf[32];
        snprintf(buf, sizeof(buf), "%d/%d", counts.collected, counts.total);
        std::string countText = buf;
        float cy = y0 + kTileH - DuoText_LineHeight(nameScale) - 1.0f;
        texts.push_back({ textX, cy, nameScale, countText, done ? (u8)120 : (u8)200, done ? (u8)255 : (u8)200,
                          done ? (u8)120 : (u8)200, x0 + kTileW - 2.0f });
        if (counts.inLogic > 0) {
            snprintf(buf, sizeof(buf), "%d", counts.inLogic);
            std::string logicText = buf;
            texts.push_back({ x0 + kTileW - 3.0f - DuoText_Width(logicText, nameScale), cy, nameScale, logicText,
                              255, 230, 0, x0 + kTileW });
        }
    }
    DuoText_Flush(gfxp, texts, gridTop, gridBottom);
}

// Splits `text` into lines that fit `width` at `scale`, breaking at spaces.
std::vector<std::string> WrapText(const std::string& text, float scale, float width) {
    std::vector<std::string> lines;
    std::string line;
    size_t i = 0;
    while (i < text.size()) {
        size_t end = text.find(' ', i);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string word = text.substr(i, end - i);
        std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && DuoText_Width(candidate, scale) > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
        i = end + 1;
    }
    if (!line.empty()) {
        lines.push_back(line);
    }
    return lines;
}

constexpr float kHintTop = kContentTop;

void OpenHint(RandoCheckId rc) {
    sHintOpen = true;
    sHintCheck = rc;
    sHintScroll = 0.0f;
}

void DrawHint(Gfx** gfxp) {
    std::vector<DuoText> texts;
    const float bottom = ListBottom();

    // Top bar: back arrow and title.
    DualScreenHUD_DrawRect(gfxp, (s32)kLeft - 2, 0, (s32)kRight + 2, (s32)kBarBottom + 2, 0, 0, 0, 150);
    DrawButtonBox(gfxp, kPrevX0, kPrevX1, false);
    DualScreenHUD_DrawTexture(gfxp, gEmptyCLeftArrowTex, G_IM_FMT_IA, G_IM_SIZ_8b, 32, 32, kPrevX0 - 1, kBarTop - 1,
                              kPrevX1 + 1, kBarBottom + 1, 255, 255, 255, 255);
    const std::string title = "Hint";
    texts.push_back({ 160.0f - DuoText_Width(title, 0.75f) / 2.0f, kBarTop + 1.0f, 0.75f, title, 255, 255, 255,
                      kRight });
    DuoText_Flush(gfxp, texts);
    texts.clear();

    DualScreenHUD_DrawRect(gfxp, (s32)kLeft - 2, (s32)kHintTop - 2, (s32)kRight + 2, (s32)bottom + 2, 0, 0, 0, 190);

    const DuoHint* hint = DuoHints_Find(sHintCheck);
    const RandoCheckType type = Rando::StaticData::Checks[sHintCheck].randoCheckType;

    const float x0 = kLeft + 4.0f;
    const float width = kRight - 4.0f - x0;
    const float bodyScale = 0.6f;
    const float headScale = 0.65f;
    const float lineH = DuoText_LineHeight(bodyScale) + 1.0f;
    const float scroll = std::round(sHintScroll);
    float y = kHintTop + 2.0f - scroll;

    // Check name, area and state.
    for (const std::string& line : WrapText(CheckName(sHintCheck), 0.7f, width)) {
        texts.push_back({ x0, y, 0.7f, line, 255, 245, 200, kRight });
        y += DuoText_LineHeight(0.7f) + 1.0f;
    }
    std::string state = "Not in logic yet";
    u8 sr = 170, sg = 170, sb = 170;
    if (IsCollected(sHintCheck)) {
        state = "Collected";
        sr = 120, sg = 230, sb = 120;
    } else if (IsSkipped(sHintCheck)) {
        state = "Skipped";
    } else if (sInLogic.count(sHintCheck)) {
        state = "In logic";
        sr = 255, sg = 220, sb = 0;
    }
    texts.push_back({ x0, y, 0.5f, AreaName(sViewArea) + "  -  " + state, sr, sg, sb, kRight });
    y += DuoText_LineHeight(0.5f) + 5.0f;

    sRevealButton = { 0, 0, 0, 0 };
    auto addSection = [&](const char* heading, u8 hr, u8 hg, u8 hb, const char* body, u8 c) {
        texts.push_back({ x0, y, headScale, heading, hr, hg, hb, kRight });
        y += DuoText_LineHeight(headScale) + 1.0f;
        for (const std::string& line : WrapText(body, bodyScale, width)) {
            texts.push_back({ x0, y, bodyScale, line, c, c, c, kRight });
            y += lineH;
        }
        y += 5.0f;
    };
    const char* tip = DuoHints_GeneralTip(type);
    if (hint != nullptr) {
        addSection("Hint", 255, 210, 120, hint->approach, 235);
        if (sRevealed[sHintCheck] > 0) {
            addSection("Solution", 255, 140, 140, hint->solution, 235);
        } else {
            const std::string label = "Show solution";
            const float bh = 18.0f;
            const float bw = std::min(width, DuoText_Width(label, headScale) + 20.0f);
            const float bx = 160.0f - bw / 2.0f;
            if (y >= kHintTop && y + bh <= bottom) {
                DualScreenHUD_DrawRect(gfxp, (s32)bx, (s32)y, (s32)(bx + bw), (s32)(y + bh), 60, 80, 150, 230);
            }
            texts.push_back({ bx + 10.0f, y + (bh - DuoText_LineHeight(headScale)) / 2.0f, headScale, label, 255,
                              255, 255, bx + bw });
            sRevealButton = { bx, std::max(y, kHintTop), bx + bw, std::min(y + bh, bottom) };
            y += bh + 6.0f;
        }
        if (tip != nullptr) {
            addSection("General tip", 170, 170, 255, tip, 215);
        }
    } else {
        for (const std::string& line :
             WrapText("There is no written hint for this check yet.", bodyScale, width)) {
            texts.push_back({ x0, y, bodyScale, line, 200, 200, 200, kRight });
            y += lineH;
        }
        y += 5.0f;
        if (tip != nullptr) {
            addSection("General tip", 170, 170, 255, tip, 215);
        }
    }

    const float contentH = y + scroll - kHintTop + 4.0f;
    sHintScroll = std::clamp(sHintScroll, 0.0f, std::max(0.0f, contentH - (bottom - kHintTop)));
    DuoText_Flush(gfxp, texts, kHintTop, bottom);
}

void HandleTap(float x, float y) {
    if (sHintOpen) {
        if (y >= kBarTop - 2.0f && y <= kBarBottom + 2.0f && x >= kPrevX0 - 4.0f && x <= kPrevX1 + 4.0f) {
            sHintOpen = false;
        } else if (sRevealButton.x1 > sRevealButton.x0 && x >= sRevealButton.x0 && x <= sRevealButton.x1 &&
                   y >= sRevealButton.y0 && y <= sRevealButton.y1) {
            sRevealed[sHintCheck] = 1;
        }
        return;
    }
    if (y >= kBarTop - 2.0f && y <= kBarBottom + 2.0f) {
        if (x >= kGridX0 && x <= kGridX1) {
            sGridOpen = !sGridOpen;
        } else if (x >= kHereX0 && x <= kHereX1) {
            if (sCurrentArea != kNoArea) {
                sViewArea = sCurrentArea;
            }
            sGridOpen = false;
            sListScroll = 0.0f;
        } else if (!sGridOpen && x >= kPrevX0 && x <= kPrevX1) {
            StepArea(-1);
        } else if (!sGridOpen && x >= kNextX0 && x <= kNextX1) {
            StepArea(1);
        }
        return;
    }
    if (!sGridOpen && HintsEnabled() && y >= kListTop && y < ListBottom()) {
        for (const RowHit& row : sRowHits) {
            if (y >= row.y0 && y < row.y1) {
                OpenHint(row.rc);
                return;
            }
        }
    }
    if (sGridOpen && y >= kContentTop && y < ListBottom()) {
        float localY = y - kContentTop + sGridScroll;
        int col = (int)((x - kLeft) / (kTileW + kTileGap));
        int row = (int)(localY / (kTileH + kTileGap));
        if (x >= kLeft && col >= 0 && col < kGridColumns && row >= 0) {
            int index = row * kGridColumns + col;
            if (index < (int)sAreas.size()) {
                sViewArea = sAreas[index];
                sGridOpen = false;
                sListScroll = 0.0f;
            }
        }
    }
}

void RegisterDuoChecklist() {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSaveLoad>([](s16) {
        sListDirty = true;
        sCurrentArea = kNoArea;
        sViewArea = kNoArea;
        sGridOpen = false;
        sHintOpen = false;
        sRevealed.clear();
    });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSceneInit>([](s8, s8) { sLogicDirty = true; });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnItemGive>([](u8) { sLogicDirty = true; });
}

} // namespace

static RegisterShipInitFunc initFunc(RegisterDuoChecklist);

void DuoChecklistPage_Draw(Gfx** gfxp) {
    if (!IS_RANDO) {
        std::vector<DuoText> texts;
        std::string text = "Not a randomizer save";
        float scale = 0.8f;
        DualScreenHUD_DrawRect(gfxp, 60, 100, 260, 134, 0, 0, 0, 170);
        texts.push_back({ 160.0f - DuoText_Width(text, scale) / 2.0f, 110.0f, scale, text, 200, 200, 200, kRight });
        DuoText_Flush(gfxp, texts);
        return;
    }
    UpdateState();
    if (sHintOpen && sHintCheck != RC_UNKNOWN && HintsEnabled()) {
        DrawHint(gfxp);
    } else if (sGridOpen) {
        DrawGrid(gfxp);
    } else {
        DrawList(gfxp);
    }
}

void DuoChecklistPage_Touch(int action, float x, float y) {
    switch (action) {
        case 0: // down
            sFingerDown = true;
            sDragging = false;
            sDownX = x;
            sDownY = y;
            sLastY = y;
            break;
        case 2: // move: drag scrolls the list, the grid or the hint
            if (!sFingerDown) {
                break;
            }
            if (!sDragging && (std::abs(x - sDownX) > kTapSlop || std::abs(y - sDownY) > kTapSlop)) {
                sDragging = sDownY > kBarBottom + 2.0f; // the top bar doesn't scroll
            }
            if (sDragging) {
                float dy = y - sLastY;
                if (sHintOpen) {
                    sHintScroll -= dy;
                } else if (sGridOpen) {
                    sGridScroll -= dy;
                } else {
                    sListScroll -= dy;
                }
            }
            sLastY = y;
            break;
        case 1: // up: a tap if the finger didn't travel
            if (sFingerDown && !sDragging && std::abs(x - sDownX) <= kTapSlop && std::abs(y - sDownY) <= kTapSlop) {
                HandleTap(x, y);
            }
            sFingerDown = false;
            sDragging = false;
            break;
        default:
            sFingerDown = false;
            sDragging = false;
            break;
    }
}

std::string DuoChecklist_CurrentAreaName() {
    if (gPlayState == nullptr) {
        return "";
    }
    SceneId scene = IS_RANDO ? PlayerArea() : (SceneId)Play_GetOriginalSceneId(gPlayState->sceneId);
    if (scene == kNoArea) {
        return "";
    }
    const char* name = GetCheckTrackerSceneName(scene);
    return name != nullptr ? std::string(name) : std::string();
}

bool DuoChecklist_GetTotals(int* collected, int* total) {
    if (!IS_RANDO) {
        return false;
    }
    if (sListDirty) {
        sListDirty = false;
        RebuildCheckLists();
        sLogicDirty = true;
    }
    *collected = 0;
    *total = 0;
    for (SceneId area : sAreas) {
        AreaCounts counts = CountArea(area);
        *collected += counts.collected;
        *total += counts.total;
    }
    return true;
}
