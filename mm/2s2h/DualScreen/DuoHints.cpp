// 2Screens2Dualkinian: hint text for the hint system. See DuoHints.h.
//
// Written from general knowledge of Majora's Mask and checked against 2Ship's own randomizer logic
// (Rando/Logic/Regions/*.cpp) for form, day/time and item requirements. Same style as the Dualkinian (Ocarina of
// Time) hints: a plain hint that says where to look, which form to use and which day and time matter, then a tap
// for the step-by-step solution. More checks are added in later builds.
#include "DuoHints.h"

#include <unordered_map>

namespace {

struct Entry {
    RandoCheckId rc;
    DuoHint hint;
};

// clang-format off
const Entry kHints[] = {
    // ---------------------------------------------------------------------------------------------------------
    // Clock Town
    { RC_CLOCK_TOWN_POSTBOX, {
        "You need the Postman's Hat. Look around Clock Town for one of the red postboxes.",
        "Put on the Postman's Hat and walk up to any red postbox in Clock Town. Check the postbox while wearing "
        "the hat and it hands over what it was holding." } },
    { RC_CLOCK_TOWN_SCRUB_DEED, {
        "Bring the Moon's Tear to the Business Scrub who sells his spot in South Clock Town.",
        "Get the Moon's Tear from the Astral Observatory first. Then find the Business Scrub by the Deku Flower in "
        "South Clock Town, talk to him and offer the Moon's Tear in trade." } },
    { RC_ASTRAL_OBSERVATORY_MOON_TEAR, {
        "Visit the Astral Observatory and use its telescope to look at the moon.",
        "Get into the Astral Observatory, either through the Bombers' hideout in East Clock Town or from Termina "
        "Field. Climb to the telescope and look at the moon until something falls from it. Go outside into "
        "Termina Field and pick up the glowing stone that landed near the observatory." } },
    { RC_MAYORS_OFFICE_KAFEIS_MASK, {
        "Visit Madame Aroma in the Mayor's Residence during the day on the first or second day.",
        "On the first or second day, between 10:00 AM and 8:00 PM, go into the Mayor's Residence in East Clock "
        "Town and open the door on the right to Madame Aroma's room. Talk to her and agree to look for her son." } },
    { RC_STOCK_POT_INN_LETTER_TO_KAFEI, {
        "Wear Kafei's Mask and talk to Anju at the Stock Pot Inn, then keep the meeting she asks for.",
        "Put on Kafei's Mask and talk to Anju at the front desk of the Stock Pot Inn on the first day. She asks "
        "you to meet her in the inn's kitchen late that night. Be in the kitchen at that time and she gives you a "
        "letter for Kafei." } },
    { RC_KAFEIS_HIDEOUT_PENDANT_OF_MEMORIES, {
        "After the Letter to Kafei has been mailed, visit Kafei's hideout on the second day in the evening.",
        "Put the Letter to Kafei in a postbox. On the second day, between 4:00 PM and 10:00 PM, go to the Laundry "
        "Pool and ring the bell by the door of the Curiosity Shop's back room. Kafei lets you in and gives you "
        "something to take to Anju." } },
    { RC_KAFEIS_HIDEOUT_KEATON_MASK, {
        "On the final day, visit the back room of the Curiosity Shop in the afternoon or evening.",
        "On the final day, between 1:00 PM and 10:00 PM, go to the Laundry Pool and enter the back room of the "
        "Curiosity Shop. Talk to the shop owner there; Kafei has left something with him for you." } },
    { RC_CLOCK_TOWN_EAST_POSTMAN_HAT, {
        "On the final night, help the postman after you have given him the special delivery for Mama.",
        "Take Kafei's Express Mail to Mama and give it to the postman. On the final night, between 6:00 PM and "
        "5:00 AM, find the postman as he tries to leave town in East Clock Town and talk to him." } },
    { RC_CLOCK_TOWN_WEST_POSTMAN_MINIGAME, {
        "Play the postman's timing game in the Post Office in West Clock Town, wearing the Bunny Hood.",
        "Visit the postman in the Post Office in the afternoon or evening while he is practising. Wear the Bunny "
        "Hood so the timer stays visible, and stop it at exactly 10.00 seconds." } },
    { RC_CLOCK_TOWN_LAUNDRY_FROG, {
        "Wear the Don Gero's Mask and look for a frog in the Laundry Pool.",
        "Put on the Don Gero's Mask, go to the Laundry Pool and talk to the frog there." } },
    { RC_KEATON_QUIZ, {
        "Wear the Keaton Mask and look for a ring of bushes that move on their own, then answer the quiz.",
        "Put on the Keaton Mask and find a circle of bushes, for example in North Clock Town. Cut the bush that "
        "is moving and the Keaton appears. Answer his five questions correctly in a row. The questions are "
        "about Clock Town and its people." } },
    // ---------------------------------------------------------------------------------------------------------
    // Title Deed trades
    { RC_SOUTHERN_SWAMP_SCRUB_DEED, {
        "Bring the Land Title Deed to the Business Scrub at the Swamp Tourist Center.",
        "Trade the Moon's Tear for the Land Title Deed in South Clock Town first. Then talk to the Business "
        "Scrub on the Deku Flower outside the Swamp Tourist Center in the Southern Swamp and offer the deed." } },
    { RC_SOUTHERN_SWAMP_PIECE_OF_HEART, {
        "After trading the Land Title Deed, use the Deku Flower at the Swamp Tourist Center as Deku Link.",
        "Give the Land Title Deed to the Business Scrub at the Swamp Tourist Center. He leaves his Deku Flower "
        "free. As Deku Link, launch from that flower and glide onto the roof of the Tourist Center, where the "
        "Piece of Heart sits." } },
    { RC_GORON_VILLAGE_PIECE_OF_HEART, {
        "Bring the Swamp Title Deed to the Business Scrub in Goron Village, then fly from his flower as Deku "
        "Link.",
        "As Deku Link, talk to the Business Scrub in Goron Village and trade him the Swamp Title Deed. Then launch "
        "from his Deku Flower and glide up to the high ledge with the Piece of Heart." } },
    { RC_ZORA_HALL_SCRUB_PIECE_OF_HEART, {
        "Bring the Mountain Title Deed to the Business Scrub in Zora Hall as Goron Link, then fly from his flower "
        "as Deku Link.",
        "As Goron Link, talk to the Business Scrub in Zora Hall and trade him the Mountain Title Deed. Then switch "
        "to Deku Link, launch from his Deku Flower and glide up to the ledge with the Piece of Heart." } },
    { RC_IKANA_CANYON_SCRUB_PIECE_OF_HEART, {
        "Bring the Ocean Title Deed to the Business Scrub in Ikana Canyon as Zora Link, then fly from his flower "
        "as Deku Link.",
        "As Zora Link, talk to the Business Scrub in Ikana Canyon and trade him the Ocean Title Deed. Then switch "
        "to Deku Link, launch from his Deku Flower and glide over to the Piece of Heart." } },
    // ---------------------------------------------------------------------------------------------------------
    // Termina Field, Romani Ranch, Great Bay
    { RC_TERMINA_FIELD_GOSSIP_STONE_GROTTO, {
        "Find the grotto in Termina Field with four Gossip Stones and play a transformation song to each of them "
        "in the matching form.",
        "Enter the grotto with four Gossip Stones. In one form, play that form's song to every stone: the Sonata "
        "of Awakening as Deku Link, the Goron Lullaby as Goron Link, or the New Wave Bossa Nova as Zora Link. "
        "When all four glow the same colour, the reward appears." } },
    { RC_GORMAN_TRACK_GARO_MASK, {
        "Race the Gorman brothers on Epona at Gorman Track during the day.",
        "Ride Epona to Gorman Track during the day (play Epona's Song to call her). Talk to the brothers, pay "
        "for the race and beat them to the finish line." } },
    { RC_ROMANI_RANCH_GROG, {
        "Wear the Bremen Mask in the Cucco Shack at Romani Ranch.",
        "Go to the Cucco Shack at Romani Ranch and talk to Grog. Put on the Bremen Mask and hold the button to "
        "march; gather all the chicks behind you until they grow into roosters." } },
    { RC_ZORA_HALL_EVANS_PIECE_OF_HEART, {
        "Visit Evan's room in Zora Hall as Zora Link and play him the song he is trying to write.",
        "Go to Evan's room in Zora Hall as Zora Link and play the New Wave Bossa Nova there, the song he has "
        "been stuck on." } },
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
