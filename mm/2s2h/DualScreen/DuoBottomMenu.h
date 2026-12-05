#pragma once

// 2Screens2Dualkinian: shows the 2Ship settings menu on the secondary (bottom) screen instead of over the game.
// The menu is drawn in its own ImGui context sized to the bottom screen, rendered into a GL texture, and
// presented by DualScreenHUD_PresentFrame. Touch on the bottom screen and controller buttons drive it.

#include <functional>
#include <vector>

struct DuoBottomMenuHooks {
    std::function<void()> draw;                // draws the menu (inside the bottom-screen ImGui context)
    std::function<void()> close;               // hides the menu
    std::function<void(int, int)> step;        // (top tab step, sidebar section step), each -1/0/+1
};

// Draws the menu on the bottom screen using `hooks`. Returns false (and draws nothing) when no secondary
// display is attached or the feature is turned off, in which case the caller should draw the menu normally.
bool DuoBottomMenu_Draw(const DuoBottomMenuHooks& hooks);

// Call every frame. Blocks controller input from reaching the game while the menu is visible.
void DuoBottomMenu_UpdateGameInputBlock(bool menuVisible);

// Bottom-screen touch event, in the secondary display surface's pixels.
struct DuoTouchEvent {
    int action; // MotionEvent.ACTION_DOWN = 0, UP = 1, MOVE = 2, CANCEL = 3
    float x;
    float y;
};

// For the bottom-screen pages: takes the pending touch events, or none while the menu is shown on the bottom
// screen (it owns touch then). Call once per frame.
std::vector<DuoTouchEvent> DuoTouch_TakeEventsForPages();

// True while the settings menu is shown on the bottom screen.
bool DuoBottomMenu_IsOnBottom();

// Menu.cpp: whether to mark the first option of the settings column as ImGui's default nav focus.
bool DuoBottomMenu_WantsDefaultFocus();
