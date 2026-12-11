// The game window's messages and CPad's mouse, for input.cpp (Windows).
#pragma once

#include <cstdint>

namespace input_win {

// A message of the game's window (through the loader's window hook). True
// when the game must not see it.
bool on_message(unsigned msg, uintptr_t wparam, intptr_t lparam);

// Right after CPad::UpdateMouse: while the overlay has the input, the mouse
// moves its cursor and the game gets none of it.
void on_mouse();

// Testing without hands: keys.txt in the mod's folder lists keys ("down
// enter wait f7 c"), pressed one after another for the mod (not the game).
// The file is deleted when it is read. Once per game tick.
void scripted_keys();

}  // namespace input_win
