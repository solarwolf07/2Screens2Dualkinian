// 2Screens2Dualkinian: hint text for the hint system. See DuoHints.h.
//
// This first Majora's Mask build ships the hint framework and the general tips by check type. Per-check hints are
// added in later builds, written in the same style as the Dualkinian (Ocarina of Time) ones: a plain hint that says
// where to look, which form to use and which day and time matter, then a tap for the step-by-step solution.
#include "DuoHints.h"

#include <unordered_map>

namespace {

struct Entry {
    RandoCheckId rc;
    DuoHint hint;
};

// clang-format off
const Entry kHints[] = {
    { RC_UNKNOWN, { nullptr, nullptr } }, // placeholder; per-check hints come in a later build
};
// clang-format on

const std::unordered_map<RandoCheckId, const DuoHint*>& HintMap() {
    static std::unordered_map<RandoCheckId, const DuoHint*> map = [] {
        std::unordered_map<RandoCheckId, const DuoHint*> m;
        for (const Entry& e : kHints) {
            if (e.rc != RC_UNKNOWN && e.hint.approach != nullptr) {
                m[e.rc] = &e.hint;
            }
        }
        return m;
    }();
    return map;
}

} // namespace

const DuoHint* DuoHints_Find(RandoCheckId rc) {
    auto it = HintMap().find(rc);
    return it == HintMap().end() ? nullptr : it->second;
}

const char* DuoHints_GeneralTip(RandoCheckType type) {
    switch (type) {
        case RCTYPE_BARREL:
            return "Break the barrel by rolling into it, hitting it, or blowing it up.";
        case RCTYPE_BUTTERFLY:
            return "Swing your sword at the butterflies or catch one in a bottle. Some only appear at certain times "
                   "of day.";
        case RCTYPE_CHEST:
            return "Open the chest. If you can't see it, look for a way up to a ledge, a hidden room, or a switch "
                   "or enemy group that makes it appear.";
        case RCTYPE_COW:
            return "Stand next to the cow and play Epona's Song.";
        case RCTYPE_CRATE:
            return "Break the crate by rolling into it, slashing it, or using a bomb.";
        case RCTYPE_ENEMY_DROP:
            return "Defeat the enemy that carries it. Some enemies only appear at night or on a certain day.";
        case RCTYPE_FREESTANDING:
            return "The item is lying out in the open in this area. The challenge is reaching the spot where it "
                   "sits.";
        case RCTYPE_FROG:
            return "Find this frog while wearing the Don Gero's Mask. Each frog is in a different part of the world, "
                   "and they all gather for the choir in Mountain Village once spring arrives.";
        case RCTYPE_GRASS:
            return "Cut the grass or lift and throw the bush.";
        case RCTYPE_HEART:
            return "This is a Piece of Heart or Heart Container. Pieces of Heart are often rewards for minigames, "
                   "side quests or hard-to-reach spots.";
        case RCTYPE_BEEHIVE:
            return "Knock the beehive down with something thrown or shot, such as arrows, a Deku bubble or a bomb, "
                   "then get away from the bees.";
        case RCTYPE_MINIGAME:
            return "Win the minigame. Many minigames give a second, better reward for a higher score or for "
                   "winning again on a later visit.";
        case RCTYPE_NPC:
            return "Someone gives this to you. Check the Bombers' Notebook for who needs help, and on which day "
                   "and at what time they can be found.";
        case RCTYPE_OWL:
            return "Strike the owl statue with your sword to activate it.";
        case RCTYPE_POT:
            return "Break the pot by lifting and throwing it, or hit it with a sword or another weapon.";
        case RCTYPE_REMAINS:
            return "Defeat the boss at the end of the temple.";
        case RCTYPE_SHOP:
            return "Buy it from the shop. Check the price: you may need a bigger wallet.";
        case RCTYPE_SKULL_TOKEN:
            return "Gold Skulltulas make a rattling noise when you are near. In the Spider Houses, check behind "
                   "pots and crates, inside holes, and up on the walls and ceilings.";
        case RCTYPE_SNOWBALL:
            return "Smash the snowball with a bomb, a Goron punch or a Goron roll.";
        case RCTYPE_SONG:
            return "Someone teaches you this song. Listen for music or look for a character who is waiting to "
                   "play for you.";
        case RCTYPE_STRAY_FAIRY:
            return "Stray Fairies float in bubbles or hide in pots, crates and enemies. Pop the bubble with an "
                   "arrow or a Deku bubble, then collect the fairy. Wearing the Great Fairy's Mask pulls nearby fairies "
                   "to you.";
        case RCTYPE_TINGLE_SHOP:
            return "Buy it from Tingle. Look for his red balloon in the sky and shoot it down.";
        case RCTYPE_TREE:
            return "Roll into the tree to shake something loose.";
        case RCTYPE_WONDER_ITEM:
            return "An invisible item hides here. Swing your sword, roll or move through the spot to make it "
                   "appear. The Mask of Truth or the Lens of Truth can help find some.";
        default:
            return nullptr;
    }
}
