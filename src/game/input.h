#pragma once
// Input as the game sees it: pointers in frame pixels (top-left origin) and logical keys (GAME_DESIGN 4.2, TECH_SPEC 4).

#include "core/types.h"

namespace lw {

enum class PtrType { Down, Move, Up };

struct PointerEvent {
    PtrType type;
    i64 id;          // finger id; -1 for the desktop mouse
    float x, y;      // frame pixels
    float dx, dy;    // frame pixels since the previous event of this pointer
    double t = -1;   // when it happened (seconds, the event's own timestamp); -1: when it is handled
};

// Left/Right move, Down soft drop, Up or X turn clockwise, Z counter-clockwise, Space SLAM, C or Shift KEEP, Enter or D the
// Drop, Esc / Back back, P pause, F1 the debug line.
enum class Key { Back, Pause, Left, Right, Down, TurnCW, TurnCCW, Slam, Keep, Drop, Debug };

struct SafeArea {
    float top = 0, bottom = 0, left = 0, right = 0;  // pixels
};

}  // namespace lw
