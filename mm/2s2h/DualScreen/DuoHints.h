#pragma once

// 2Screens2Dualkinian: the hint system's text. C++ only.
//
// Every hint explains how to reach a check, never what item is in it. Two tiers:
//   approach - who (which form), when (day and time), where to look and which item, mask or song is needed
//   solution - step by step
// All text is written for this project in our own words, as full sentences. Wikis are research only; nothing is
// copied from them or from commercial guide sites.

#include "2s2h/Rando/Types.h"

struct DuoHint {
    const char* approach;
    const char* solution;
};

// The written hint for `rc`, or nullptr if there isn't one yet.
const DuoHint* DuoHints_Find(RandoCheckId rc);

// A short general tip for a kind of check (pots, owls, Stray Fairies, ...), or nullptr.
const char* DuoHints_GeneralTip(RandoCheckType type);
