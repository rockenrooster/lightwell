#include "game/gesture.h"

#include <cmath>

#include "core/tuning.h"

namespace lw {

void Gesture::sample(float x, float y, double t) {
    if (histN_ == 24) {
        for (int i = 1; i < 24; ++i) hist_[i - 1] = hist_[i];
        histN_ = 23;
    }
    hist_[histN_++] = {x, y, t};
}

bool Gesture::recent(double t, double ms, float& dx, float& dy) const {
    // The motion over the last `ms`: from the oldest sample inside the window to the newest.
    dx = dy = 0;
    if (histN_ < 2) return false;
    int i = histN_ - 1;
    while (i > 0 && (t - hist_[i - 1].t) * 1000.0 <= ms) --i;
    if (i == histN_ - 1) i = histN_ - 2;
    dx = hist_[histN_ - 1].x - hist_[i].x;
    dy = hist_[histN_ - 1].y - hist_[i].y;
    return true;
}

void Gesture::down(i64 id, float x, float y, double t) {
    if (active_) return;  // the first finger owns the gesture
    active_ = true;
    id_ = id;
    x0_ = colX_ = x;
    y0_ = y;
    t0_ = t;
    travel_ = 0;
    movedCols_ = slammed_ = kept_ = soft_ = false;
    histN_ = 0;
    sample(x, y, t);
}

void Gesture::move(i64 id, float x, float y, double t) {
    if (!active_ || id != id_) return;
    sample(x, y, t);
    travel_ = maxv(travel_, std::sqrt((x - x0_) * (x - x0_) + (y - y0_) * (y - y0_)));
    float dx, dy;
    recent(t, 80.0, dx, dy);
    const bool sideways = std::fabs(dx) >= std::fabs(dy);
    // Sideways: a column for every dragCell of a cell's width the finger travels.
    const float step = tune.dragCell * cell_;
    if (sideways && !slammed_) {
        while (x - colX_ >= step) {
            ++cols_;
            colX_ += step;
            movedCols_ = true;
        }
        while (colX_ - x >= step) {
            --cols_;
            colX_ -= step;
            movedCols_ = true;
        }
    } else {
        colX_ = x;  // vertical motion does not bank columns
    }
    // A flick down: flickCells of travel inside flickMs, vertical, and no column moved in this gesture.
    float fdx, fdy;
    recent(t, double(tune.flickMs), fdx, fdy);
    if (!slammed_ && !movedCols_ && fdy >= tune.flickCells * cell_ && fdy > 2.0f * std::fabs(fdx)) {
        slammed_ = true;
        soft_ = false;
        presses_ |= sim::kPressSlam;
    }
    if (!kept_ && !slammed_ && -fdy >= tune.flickCells * cell_ && -fdy > 2.0f * std::fabs(fdx)) {
        kept_ = true;
        presses_ |= sim::kPressKeep;
    }
    // Soft drop while the finger is a cell or more below where it went down (and not moving sideways).
    soft_ = !slammed_ && (y - y0_) >= tune.softCells * cell_ && !sideways;
    if (soft_ && sideways) soft_ = false;
}

void Gesture::up(i64 id, float x, float y, double t) {
    if (!active_ || id != id_) return;
    sample(x, y, t);
    const double ms = (t - t0_) * 1000.0;
    if (!slammed_ && !kept_ && !movedCols_ && ms < double(tune.tapMs) && travel_ < tune.tapCells * cell_)
        presses_ |= x >= width_ * 0.5f ? sim::kPressCW : sim::kPressCCW;
    active_ = false;
    soft_ = false;
}

sim::Input Gesture::take() {
    sim::Input in;
    in.presses = presses_;
    in.dragCols = i8(clampv(cols_, -9, 9));
    in.soft = soft_;
    presses_ = 0;
    cols_ = 0;
    return in;
}

}  // namespace lw
