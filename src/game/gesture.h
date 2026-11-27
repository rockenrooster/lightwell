#pragma once
// Touch gestures to the rules' input (GAME_DESIGN 4.1, TECH_SPEC 4): one finger, relative. Drag sideways moves a column for
// every dragCell of a cell's width; a tap turns (right half clockwise, left half counter-clockwise); a drag down held soft
// drops; a flick down SLAMs; a flick up KEEPs. A gesture is sideways or vertical by its dominant direction over its last
// 80 ms, and a gesture that moved a column never ends in a SLAM. Pure logic: the tests drive it.

#include "core/types.h"
#include "sim/world.h"

namespace lw {

class Gesture {
public:
    // `cellPx`: a cell of the well as drawn; `width`: the frame's width (its halves for the taps); `dp`: pixels a dp (a flick's
    // speed is measured in dp a second, the finger's own scale).
    void configure(float cellPx, float width, float dp = 1.0f) {
        cell_ = cellPx > 1 ? cellPx : 1;
        width_ = width;
        dp_ = dp > 0.1f ? dp : 1.0f;
    }
    void down(i64 id, float x, float y, double t);
    void move(i64 id, float x, float y, double t);
    void up(i64 id, float x, float y, double t);
    void cancel() { active_ = false; }
    bool active() const { return active_; }
    // What the gestures asked for since the last call (presses and columns), and whether a soft drop is held.
    sim::Input take();
    // How hard the last flick down was (0.6 .. 2.5, 1 at the player's standard flick), 0 when none since the last call.
    float takeSlamForce() {
        const float f = slamForce_;
        slamForce_ = 0;
        return f;
    }

private:
    struct Sample {
        float x, y;
        double t;
    };
    void sample(float x, float y, double t);
    bool recent(double t, double ms, float& dx, float& dy, double* dt = nullptr) const;
    float slamForce_ = 0;
    float dp_ = 1;
    float typical_ = 0;  // the player's standard flick (dp a second), 0 until the first
    bool active_ = false;
    i64 id_ = 0;
    float cell_ = 96, width_ = 1080;
    float x0_ = 0, y0_ = 0, colX_ = 0;
    double t0_ = 0;
    float travel_ = 0;
    bool movedCols_ = false, slammed_ = false, kept_ = false, soft_ = false;
    int cols_ = 0;
    u8 presses_ = 0;
    Sample hist_[24];
    int histN_ = 0;
};

}  // namespace lw
