// The HUD (GAME_DESIGN 8.5), the screens (GAME_DESIGN 10) and the flow test (TECH_SPEC 8.2).
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "build_stamp.h"
#include "core/log.h"
#include "core/tuning.h"
#include "game/design_data.h"
#include "game/game.h"
#include "game/tracks.h"
#include "platform/platform.h"

namespace lw {

namespace {

Rect centered(const Layout& L, float cy, float wDp, float hDp) {
    const float w = L.px(wDp), h = L.px(hDp);
    return {float(L.w) * 0.5f - w * 0.5f, cy - h * 0.5f, w, h};
}

V3 lin(u32 hex) {
    const V3 c = hexColor(hex);
    auto f = [](float v) { return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
    return {f(c.x), f(c.y), f(c.z)};
}

const char* kHints[3] = {"DRAG TO MOVE", "TAP TO TURN", "FLICK DOWN TO SLAM"};

}  // namespace

// ---- The HUD ------------------------------------------------------------------------------------------------------------

void Game::drawHud() {
    const Layout& L = layout_;
    const float W = float(L.w), H = float(L.h);
    const bool wide = view_.wide;
    const float u = wide ? H / 1500.0f : W / 1080.0f;
    const design::Palette& pal = design::kPalettes[trackDef(world_.track).palette];
    VectorFont& font = renderer_.font();
    view_.miniCount = 0;
    const bool playing = screen_ == Screen::Play || screen_ == Screen::Pause || mode_ == Mode::Bench;
    if (!playing) return;
    const float hudFade = screen_ == Screen::Pause ? 0.5f : 1.0f;
    // Where the well is on screen: the HUD's columns sit beside it in a wide window.
    float wl = 0, wr = 0, wt = 0, wb = 0;
    view_.cam.project(V3(-kWellHalfW - 0.7f, kWellH + 1.2f, 0.6f), wl, wt);
    view_.cam.project(V3(kWellHalfW + 0.7f, kFloorY, 0.6f), wr, wb);
    const float top = L.top();
    const float colL = wide ? wl * 0.5f : W * 0.5f, colR = wide ? (wr + W) * 0.5f : W * 0.5f;

    // The score, the level and rows, the Track and its tempo (GAME_DESIGN 8.5): white running to the accent.
    char buf[64];
    formatThousands(world_.score, buf, sizeof buf);
    TextStyle big;
    big.cap = 44.0f * u;
    big.top = V3(1, 1, 1) * hudFade;
    big.bottom = lin(0xE89DF9) * hudFade;
    big.skirt = 6.0f * u;
    big.weight = 0.62f;
    const bool goldScore = newBestShown_;
    if (goldScore) big.top = big.bottom = design::kGold * 1.2f;
    const float scoreY = wide ? top + 150.0f * u : top + 64.0f * u;
    font.draw(hud_, colL, scoreY, big, buf, TextAlign::Center);
    TextStyle small;
    small.cap = 16.0f * u;
    small.top = small.bottom = pal.accent * 0.9f * hudFade;
    small.skirt = 3.0f * u;
    std::snprintf(buf, sizeof buf, "LEVEL %d   ROWS %d", world_.level, world_.rows - world_.startRows);
    font.draw(hud_, colL, scoreY + 36.0f * u, small, buf, TextAlign::Center);
    // (The track's line: big enough to read on a phone, a thinner glow so the letters stay apart.)
    TextStyle tiny = small;
    tiny.cap = 14.0f * u;
    tiny.skirt = 2.0f * u;
    tiny.top = tiny.bottom = pal.accent * 0.85f * hudFade;
    std::snprintf(buf, sizeof buf, "TRACK %d  %s  %d BPM", world_.track, trackDef(world_.track).name, sim::trackBpm(world_.track));
    font.draw(hud_, colL, scoreY + 64.0f * u, tiny, buf, TextAlign::Center);
    // The phrase bar: Groove, Build, Drop, Break, the current one lit, in Drop Time the bars left.
    {
        const float pw = 300.0f * u, px0 = colL - pw * 0.5f, py = scoreY + 86.0f * u;
        const float fr[4] = {0.42f, 0.25f, 0.21f, 0.12f};
        float x = px0;
        for (int k = 0; k < 4; ++k) {
            const float sw = pw * fr[k];
            const bool on = int(world_.section) == k;
            const V3 c = on ? (k == 2 ? design::kGold * 2.2f : pal.accent * 1.6f) : pal.accent * 0.18f;
            hud_.line({x + 3 * u, py}, {x + sw - 3 * u, py}, 2.0f * u, c * hudFade, c * hudFade, 0, on ? 3.0f * u : 0.0f);
            x += sw;
        }
        if (world_.section == sim::DropTime) {
            std::snprintf(buf, sizeof buf, "X2  %d", (world_.sectionBeats + 3) / 4);
            TextStyle g = tiny;
            g.top = g.bottom = design::kGold * 1.5f;
            font.draw(hud_, colL + pw * 0.5f + 10.0f * u, py + 5.0f * u, g, buf, TextAlign::Left);
        }
    }
    // KEEP (top left) and NEXT (top right): frames here, the shards are glass in the scene (View::minis).
    {
        const float kx = wide ? colL - 76.0f * u : L.safe.left + 48.0f * u, ky = wide ? top + 320.0f * u : top + 20.0f * u;
        const Rect keep{kx, ky, 152.0f * u, 112.0f * u};
        const V3 fc = pal.accent * (world_.keepLocked ? 0.25f : 0.6f) * hudFade;
        auto frame = [&](const Rect& r, V3 c) {
            const float rr = 12.0f * u;
            hud_.line({r.x + rr, r.y}, {r.x + r.w - rr, r.y}, 1.0f * u, c, c);
            hud_.line({r.x + rr, r.y + r.h}, {r.x + r.w - rr, r.y + r.h}, 1.0f * u, c, c);
            hud_.line({r.x, r.y + rr}, {r.x, r.y + r.h - rr}, 1.0f * u, c, c);
            hud_.line({r.x + r.w, r.y + rr}, {r.x + r.w, r.y + r.h - rr}, 1.0f * u, c, c);
        };
        frame(keep, fc);
        TextStyle lab = tiny;  // (KEEP and NEXT: at the size of the level's line, they were the smallest text in the game)
        lab.cap = 16.0f * u;
        lab.top = lab.bottom = pal.accent * 0.8f * hudFade;
        font.draw(hud_, keep.x + 4.0f * u, keep.y - 8.0f * u, lab, "KEEP", TextAlign::Left);
        if (world_.hasKeep && view_.miniCount < 4) {
            View::Mini& m = view_.minis[view_.miniCount++];
            m = {keep.cx(), keep.cy(), 30.0f * u, world_.keepShape, world_.keepHue, world_.keepLocked ? 0.45f : 1.0f};
        }
        if (screen_ == Screen::Play && mode_ == Mode::Play && !attract_ && ui_.area("#KEEP", keep)) keyPresses_ |= sim::kPressKeep;
        const Rect pr = hudPauseRect(L);
        const float nx = wide ? colR : pr.x - 12.0f * u - 48.0f * u, ny = wide ? top + 90.0f * u : top + 60.0f * u;
        font.draw(hud_, nx, (wide ? ny - 46.0f * u : top + 16.0f * u), lab, "NEXT", TextAlign::Center);
        if (view_.miniCount < 4) view_.minis[view_.miniCount++] = {nx, ny, 34.0f * u, world_.next[0], (world_.shardsDealt) % 3, 1.0f};
        if (view_.miniCount < 4) view_.minis[view_.miniCount++] = {nx - 38.0f * u, ny + 74.0f * u, 18.0f * u, world_.next[1], (world_.shardsDealt + 1) % 3, 0.8f};
        if (view_.miniCount < 4) view_.minis[view_.miniCount++] = {nx + 38.0f * u, ny + 74.0f * u, 18.0f * u, world_.next[2], (world_.shardsDealt + 2) % 3, 0.8f};
    }
    // The pause ring, top right.
    {
        const Rect pr = hudPauseRect(L);
        const V3 c = V3(0.8f, 0.8f, 0.85f) * hudFade;
        V2 prev;
        for (int k = 0; k <= 32; ++k) {
            const float a = float(k) / 32.0f * 6.2832f;
            const V2 p{pr.cx() + std::cos(a) * pr.w * 0.32f, pr.cy() + std::sin(a) * pr.w * 0.32f};
            if (k) hud_.line(prev, p, 1.0f * u + 0.5f, c, c, kCapFlatStart | kCapFlatEnd);
            prev = p;
        }
        hud_.line({pr.cx() - pr.w * 0.09f, pr.cy() - pr.w * 0.13f}, {pr.cx() - pr.w * 0.09f, pr.cy() + pr.w * 0.13f}, 1.6f * u, c, c);
        hud_.line({pr.cx() + pr.w * 0.09f, pr.cy() - pr.w * 0.13f}, {pr.cx() + pr.w * 0.09f, pr.cy() + pr.w * 0.13f}, 1.6f * u, c, c);
        if (screen_ == Screen::Play && mode_ == Mode::Play && !attract_ && ui_.area("#PAUSE", pr)) {
            feedback_.uiTap();
            setScreen(Screen::Pause);
        }
    }
    // The DROP button on the floor (GAME_DESIGN 8.5): a dashed ring, gold and pulsing when armed, filled when pressed.
    {
        const float r = maxv(L.px(30), 92.0f * u * (wide ? 0.8f : 1.0f));
        const float cx = wide ? colR : W * 0.5f;
        const float cy = wide ? H - L.safe.bottom - r - L.px(24) : H - L.safe.bottom - maxv(r + L.px(10), (view_.hudBottomPx - L.safe.bottom) * 0.5f);
        const Rect dr{cx - r, cy - r, 2 * r, 2 * r};
        const bool pressed = ui_.held("#DROP");
        const float pulse = world_.armed ? 0.75f + 0.25f * std::sin(time_ * 6.2832f * float(sim::trackBpm(world_.track)) / 60.0f) : 0.0f;
        const V3 gold = design::kGold;
        const V3 c = world_.armed ? gold * (1.6f + 1.4f * pulse) : gold * 0.32f;
        const int segs = 40;
        V2 prev;
        for (int k = 0; k <= segs; ++k) {
            const float a = float(k) / float(segs) * 6.2832f;
            const V2 p{cx + std::cos(a) * r, cy + std::sin(a) * r};
            if (k && (world_.armed || k % 2 == 0)) hud_.line(prev, p, (world_.armed ? 2.4f : 1.4f) * u, c * hudFade, c * hudFade, 0, world_.armed ? 6.0f * u : 0.0f);
            prev = p;
        }
        if (pressed) uiBatch_.rect(cx, cy, 2 * r, 2 * r, r, rgba(kGoldHex, 115));
        TextStyle ds;
        ds.cap = 26.0f * u;
        ds.top = ds.bottom = (world_.armed ? gold * 1.8f : gold * 0.45f) * hudFade;
        ds.skirt = world_.armed ? 4.0f * u : 0.0f;
        font.draw(hud_, cx, cy + 13.0f * u, ds, "DROP", TextAlign::Center);
        if (screen_ == Screen::Play && mode_ == Mode::Play && !attract_ && ui_.area("#DROP", dr)) keyPresses_ |= sim::kPressDrop;
    }
    // On-screen buttons (SETTINGS, CONTROLS, BUTTONS): left and right bottom left, the turns bottom right, SLAM above them.
    if (save_.buttons && screen_ == Screen::Play && mode_ == Mode::Play && !attract_) {
        const float s = L.px(64), g = L.px(10), by = H - L.safe.bottom - s - L.px(12);
        struct B {
            const char* label;
            const char* glyph;
            Rect r;
        } bs[5] = {{"#LEFT", "<", {L.safe.left + g, by, s, s}},
                   {"#RIGHT", ">", {L.safe.left + 2 * g + s, by, s, s}},
                   {"#CCW", "Z", {W - L.safe.right - 2 * s - 2 * g, by, s, s}},
                   {"#CW", "X", {W - L.safe.right - s - g, by, s, s}},
                   {"#SLAM", "V", {W - L.safe.right - s - g, by - s - g, s, s}}};
        for (B& b : bs) {
            const bool down = ui_.held(b.label);
            uiBatch_.rect(b.r.cx(), b.r.cy(), b.r.w, b.r.h, L.px(14), rgba(down ? kAccent : kInk, down ? 230 : 150), rgba(kAccent, 200),
                          L.px(1.5f));
            uiBatch_.text(b.glyph, b.r.cx(), b.r.cy(), L.px(26), rgba(down ? kInk : kWhite), rgba(kInk, 0), 0, Align::Center);
            if (ui_.area(b.label, b.r)) {
                if (!std::strcmp(b.label, "#CW")) keyPresses_ |= sim::kPressCW;
                if (!std::strcmp(b.label, "#CCW")) keyPresses_ |= sim::kPressCCW;
                if (!std::strcmp(b.label, "#SLAM")) keyPresses_ |= sim::kPressSlam;
            }
        }
        keyLeft_ = ui_.held("#LEFT");
        keyRight_ = ui_.held("#RIGHT");
    }
    // Callouts over the well, never over the falling shard: high in the well.
    for (int i = 0; i < calloutN_; ++i) {
        const Callout& c = callout_[i];
        const float a = minv(1.0f, c.t / 0.08f) * minv(1.0f, (c.life - c.t) / 0.25f);
        const float pop = 1.0f + 0.15f * maxv(0.0f, 1.0f - c.t / 0.12f);
        TextStyle cs;
        cs.cap = 46.0f * u * pop;
        cs.top = lerp(V3(1, 1, 1), c.colour, 0.2f) * (1.3f * a);
        cs.bottom = c.colour * (1.4f * a);
        cs.skirt = 8.0f * u;
        cs.weight = 0.7f;
        float sx, sy;
        view_.cam.project(V3(0, kWellH * 0.72f - float(i) * 1.2f, 0.6f), sx, sy);
        font.draw(hud_, sx, sy, cs, c.text, TextAlign::Center);
    }
    // The run's end: the frame's edge in danger on each beat in last call is GAME_DESIGN 9's; here, the lights out.
    if (world_.danger == 2 && !view_.reduceFlashing && screen_ == Screen::Play) {
        const float b = std::exp(-std::fmod(float(double(world_.beatPhase) / 4294967296.0), 1.0f) * 4.0f);
        const V3 dc = design::kDanger * (0.6f * b);
        const float e = L.px(3);
        hud_.line({0, e}, {W, e}, e, dc, dc, 0, 10.0f * u);
        hud_.line({0, H - e}, {W, H - e}, e, dc, dc, 0, 10.0f * u);
        hud_.line({e, 0}, {e, H}, e, dc, dc, 0, 10.0f * u);
        hud_.line({W - e, 0}, {W - e, H}, e, dc, dc, 0, 10.0f * u);
    }
    drawHints();
}

void Game::drawHints() {
    if (hint_ < 0 || screen_ != Screen::Play || attract_) return;
    const Layout& L = layout_;
    const float a = minv(1.0f, hintTime_ / 0.3f);
    const char* s = kHints[hint_];
    const float size = L.px(18);
    const float w = UiBatch::textWidth(s, size) + L.px(36);
    float sx, sy;
    view_.cam.project(V3(0, kWellH * 0.45f, 0.6f), sx, sy);
    uiTop_.rect(float(L.w) * 0.5f, sy, w, L.px(44), L.px(22), rgba(kInk, u8(200 * a)), rgba(kAccent, u8(160 * a)), L.px(1.5f));
    uiTop_.text(s, float(L.w) * 0.5f, sy, size, rgba(kWhite, u8(255 * a)), rgba(kInk, 0), 0, Align::Center);
}

// ---- The screens --------------------------------------------------------------------------------------------------------

void Game::drawScreens(float dt) {
    ui_.batch = &uiTop_;
    if (probeTier_ >= 0) {
        // The probe runs behind a card.
        const Layout& L = layout_;
        uiTop_.rect(float(L.w) * 0.5f, float(L.h) * 0.5f, float(L.w), float(L.h), 0, rgba(0x030111, 255));
        TextStyle t;
        t.cap = minv(L.px(40), float(L.w) * 0.08f);
        t.top = V3(1, 1, 1) * 1.2f;
        t.bottom = hexColor(kAccent) * 1.2f;
        t.skirt = L.px(4);
        renderer_.font().draw(hud_, float(L.w) * 0.5f, float(L.h) * 0.46f, t, "LIGHTWELL", TextAlign::Center);
        uiTop_.text("TUNING THE LIGHT TO THIS DEVICE", float(L.w) * 0.5f, float(L.h) * 0.53f, L.px(14), rgba(kMuted), rgba(kInk, 0), 0,
                    Align::Center);
        return;
    }
    switch (screen_) {
        case Screen::Notice: drawNotice(); break;
        case Screen::Title: drawTitle(dt); break;
        case Screen::Pause: drawPause(); break;
        case Screen::Results: drawResults(); break;
        case Screen::Settings: drawSettings(dt); break;
        default: break;
    }
}

void Game::drawNotice() {
    const Layout& L = layout_;
    uiBatch_.rect(float(L.w) * 0.5f, float(L.h) * 0.5f, float(L.w), float(L.h), 0, rgba(kInk, 225));
    TextStyle t;
    t.cap = L.px(30);
    t.top = V3(1, 1, 1) * 1.2f;
    t.bottom = lin(kAccent) * 1.2f;
    t.skirt = L.px(3);
    renderer_.font().draw(hud_, float(L.w) * 0.5f, float(L.h) * 0.28f, t, "LIGHTWELL", TextAlign::Center);
    const char* lines[] = {"THIS GAME HAS FLASHING LIGHTS", "AND MOVING PATTERNS.", "", "SETTINGS, LOOK, REDUCE FLASHING", "HALVES THEM."};
    float y = float(L.h) * 0.40f;
    for (const char* s : lines) {
        ui_.text(s, float(L.w) * 0.5f, y, 17, kWhite);
        y += L.px(30);
    }
    if (ui_.button("OK", centered(L, float(L.h) * 0.70f, 220, 64), Ui::kPrimary)) {
        feedback_.uiTap();
        save_.noticeSeen = true;
        saveNow();
        setScreen(Screen::Title);
    }
}

void Game::drawTitle(float dt) {
    (void)dt;
    const Layout& L = layout_;
    const float W = float(L.w), H = float(L.h);
    // The game's name over the attract run, lit, and a glass panel under the menu.
    TextStyle t;
    t.cap = minv(L.px(52), W * 0.095f);
    t.weight = 0.5f;
    t.top = V3(1, 1, 1) * 1.4f;
    t.bottom = lin(kAccent) * 1.5f;
    t.skirt = L.px(5);
    const float a = minv(1.0f, screenTime_ / 0.6f);
    t.top = t.top * a;
    t.bottom = t.bottom * a;
    renderer_.font().draw(hud_, W * 0.5f, L.top() + H * 0.20f, t, "LIGHTWELL", TextAlign::Center);
    const float py = H * 0.64f;
    uiBatch_.rect(W * 0.5f, py, minv(W - L.px(24), L.px(360)), L.px(330), L.px(26), rgba(kInk, 205), rgba(kAccent, 70), L.px(1));
    if (ui_.button("PLAY", centered(L, py - L.px(110), 240, 68), Ui::kPrimary, 1.1f)) {
        feedback_.uiTap();
        attract_ = false;
        useBot_ = false;
        newRun(startTrack_, true);
        setScreen(Screen::Play);
        return;
    }
    // The Track strip: every Track reached; PLAY starts on the one picked.
    {
        const int n = clampv(save_.furthestTrack, 1, 10);
        const float cw = L.px(48), gap = L.px(8);
        const int perRow = minv(n, 5);
        const float rowW = float(perRow) * cw + float(perRow - 1) * gap;
        for (int k = 1; k <= n; ++k) {
            const int i = k - 1;
            const float x = W * 0.5f - rowW * 0.5f + float(i % 5) * (cw + gap);
            const float y = py - L.px(40) + float(i / 5) * (cw + gap);
            char b[8];
            std::snprintf(b, sizeof b, "%d", k);
            if (ui_.button(b, {x, y, cw, cw}, k == startTrack_ ? Ui::kPrimary : Ui::kSecondary, 0.8f)) {
                feedback_.uiTap();
                startTrack_ = k;
                save_.startTrack = k;
                saveNow();
            }
        }
        char nm[40];
        std::snprintf(nm, sizeof nm, "TRACK %d  %s", startTrack_, trackDef(startTrack_).name);
        ui_.text(nm, W * 0.5f, py - L.px(56), 14, kAccent);
    }
    char best[48], num[24];
    formatThousands(save_.best[startTrack_ - 1], num, sizeof num);
    std::snprintf(best, sizeof best, "BEST %s", num);
    ui_.text(best, W * 0.5f, py + L.px(80), 15, kMuted);
    if (platform::hasKeyboard() && !args_.picture[0]) {
        ui_.text("ARROWS MOVE  -  UP TURN  -  SPACE SLAM", W * 0.5f, H - L.safe.bottom - L.px(44), 13, kMuted);
        ui_.text("C KEEP  -  ENTER DROP  -  P PAUSE", W * 0.5f, H - L.safe.bottom - L.px(24), 13, kMuted);
    }
    if (ui_.button("SETTINGS", centered(L, py + L.px(126), 220, 56))) {
        feedback_.uiTap();
        settingsReturn_ = Screen::Title;
        setScreen(Screen::Settings);
        return;
    }
    // The updater (RAVEFORM's, docs/RELEASE_PIPELINE.md): a GitHub build asks once a launch; while the latest release is
    // newer, a gold pill downloads it in the game, checks it and opens Android's installer.
    if (!updateAsked_ && LW_BUILD_NUMBER > 0) {
        updateAsked_ = true;
        platform::checkForUpdate();
    }
    const int latest = updateOverride_ > 0 ? updateOverride_ : platform::latestBuild();
    if (latest > LW_BUILD_NUMBER && (LW_BUILD_NUMBER > 0 || updateOverride_ > 0)) {
        char buf[48];
        const float progress = platform::updateProgress();
        if (progress >= 0) std::snprintf(buf, sizeof buf, "DOWNLOADING %d%%", int(progress * 100.0f + 0.5f));
        else std::snprintf(buf, sizeof buf, "UPDATE: BUILD %d", latest);
        const float w = UiBatch::textWidth(buf, L.px(17)) + L.px(48);
        const Rect r{W * 0.5f - w * 0.5f, L.top() + H * 0.27f, w, L.px(48)};
        uiTop_.rect(r.cx(), r.cy(), r.w + L.px(6), r.h + L.px(6), L.px(27), rgba(kGoldHex, 90));
        if (ui_.button(buf, r, Ui::kPrimary, 0.75f) && progress < 0) {
            feedback_.uiTap();
            platform::startUpdate();
        }
    }
    char ver[64];
    if (LW_BUILD_NUMBER > 0) std::snprintf(ver, sizeof ver, "V%s  BUILD %d", LW_VERSION, LW_BUILD_NUMBER);
    else std::snprintf(ver, sizeof ver, "V%s  BUILD %d  %s", LW_VERSION, LW_COMMIT_COUNT, LW_COMMIT);
    for (char* c = ver; *c; ++c) *c = char(std::toupper(static_cast<unsigned char>(*c)));
    uiTop_.text(ver, W - L.safe.right - L.px(10), L.bottom() - L.px(12), L.px(11), rgba(kMuted), rgba(kInk, 0), 0, Align::Right);
}

void Game::drawPause() {
    const Layout& L = layout_;
    uiBatch_.rect(float(L.w) * 0.5f, float(L.h) * 0.5f, float(L.w), float(L.h), 0, rgba(0x000000, 120));
    TextStyle t;
    t.cap = L.px(34);
    t.top = V3(1, 1, 1) * 1.2f;
    t.bottom = lin(kAccent) * 1.2f;
    t.skirt = L.px(3);
    renderer_.font().draw(hud_, float(L.w) * 0.5f, float(L.h) * 0.32f, t, "PAUSED", TextAlign::Center);
    float y = float(L.h) * 0.44f;
    if (ui_.button("RESUME", centered(L, y, 260, 66), Ui::kPrimary)) {
        feedback_.uiTap();
        setScreen(Screen::Play);
        return;
    }
    y += L.px(80);
    if (ui_.button("RESTART", centered(L, y, 240, 56))) {
        feedback_.uiTap();
        newRun(world_.startTrack, true);
        setScreen(Screen::Play);
        return;
    }
    y += L.px(68);
    if (ui_.button("SETTINGS", centered(L, y, 240, 56))) {
        feedback_.uiTap();
        settingsReturn_ = Screen::Pause;
        setScreen(Screen::Settings);
        return;
    }
    y += L.px(68);
    if (ui_.button("QUIT RUN", centered(L, y, 240, 56))) {
        feedback_.uiBack();
        finishRun();
        setScreen(Screen::Title);
        return;
    }
}

void Game::drawResults() {
    const Layout& L = layout_;
    const float W = float(L.w), H = float(L.h);
    const float in = minv(1.0f, screenTime_ / 0.3f);
    ui_.opacity = in;
    uiBatch_.rect(W * 0.5f, H * 0.5f, minv(W - L.px(20), L.px(380)), H * 0.62f, L.px(26), rgba(kInk, u8(215 * in)), rgba(kAccent, u8(70 * in)), L.px(1));
    char buf[64], num[24];
    formatThousands(world_.score, num, sizeof num);
    TextStyle t;
    t.cap = L.px(40);
    t.weight = 0.6f;
    const bool best = newBestShown_ || (world_.score > 0 && world_.score >= save_.best[clampv(world_.startTrack, 1, 10) - 1] && bestAtStart_ < world_.score);
    t.top = (best ? design::kGold : V3(1, 1, 1)) * (1.4f * in);
    t.bottom = (best ? design::kGold : lin(kAccent)) * (1.4f * in);
    t.skirt = L.px(4);
    renderer_.font().draw(hud_, W * 0.5f, H * 0.30f, t, num, TextAlign::Center);
    if (best) ui_.text("NEW BEST", W * 0.5f, H * 0.33f, 16, kGoldHex);
    const int secs = int(world_.tick / 60);
    struct Row {
        const char* k;
        char v[24];
    } rows[6];
    std::snprintf(rows[0].v, sizeof rows[0].v, "%d", world_.rows - world_.startRows);
    rows[0].k = "ROWS";
    std::snprintf(rows[1].v, sizeof rows[1].v, "%d  %s", world_.track, trackDef(world_.track).name);
    rows[1].k = "TRACK";
    std::snprintf(rows[2].v, sizeof rows[2].v, "\xC3\x97%d", world_.longestChain);
    rows[2].k = "LONGEST CHAIN";
    std::snprintf(rows[3].v, sizeof rows[3].v, "%d ROWS", world_.largestBurst);
    rows[3].k = "LARGEST BURST";
    std::snprintf(rows[4].v, sizeof rows[4].v, "%d", world_.drops);
    rows[4].k = "DROPS";
    std::snprintf(rows[5].v, sizeof rows[5].v, "%d:%02d", secs / 60, secs % 60);
    rows[5].k = "TIME";
    float y = H * 0.39f;
    for (const Row& r : rows) {
        uiTop_.text(r.k, W * 0.5f - L.px(150), y, L.px(14), rgba(kMuted, u8(255 * in)), rgba(kInk, 0), 0, Align::Left);
        uiTop_.text(r.v, W * 0.5f + L.px(150), y, L.px(16), rgba(kWhite, u8(255 * in)), rgba(kInk, 0), 0, Align::Right);
        y += L.px(30);
    }
    (void)buf;
    if (ui_.button("RETRY", centered(L, H * 0.68f, 260, 66), Ui::kPrimary)) {
        feedback_.uiTap();
        newRun(world_.startTrack, true);
        setScreen(Screen::Play);
    } else if (ui_.button("HOME", centered(L, H * 0.68f + L.px(80), 200, 56))) {
        feedback_.uiBack();
        setScreen(Screen::Title);
    }
    ui_.opacity = 1;
}

void Game::drawSettings(float dt) {
    const Layout& L = layout_;
    const float W = float(L.w);
    const float usable = L.bottom() - L.top();
    uiTop_.rect(W * 0.5f, (L.top() + L.bottom()) * 0.5f, W - L.safe.left - L.safe.right - L.px(16), usable - L.px(16), L.px(24),
                rgba(kInk, 238), rgba(kAccent, 60), L.px(1));
    // Roomy: headings and a row each. Short (a landscape window, a 4:3 frame): no headings, two toggles a row, one credit
    // line, so it fits in about 490 dp.
    const bool roomy = usable / L.dp > 760;
    const float rowH = roomy ? 50.0f : 48.0f, gap = roomy ? 10.0f : 8.0f;  // 48 dp targets, 8 dp apart at the least
    float y = L.top() + L.px(roomy ? 40 : 30);
    ui_.text("SETTINGS", W * 0.5f, y, roomy ? 26 : 22, kWhite);
    y += L.px(roomy ? 46 : 40);
    bool changed = false;
    auto heading = [&](const char* s) {
        if (!roomy) return;
        y += L.px(6);
        ui_.text(s, W * 0.5f - L.px(160), y, 13, kAccent, Align::Left);
        y += L.px(34);
    };
    // Two toggles: one under the other, or side by side when short.
    auto pair = [&](const char* a, bool& va, const char* b, bool& vb) {
        if (roomy) {
            if (ui_.toggle(a, centered(L, y, 330, rowH), va)) changed = true;
            y += L.px(rowH + gap);
            if (ui_.toggle(b, centered(L, y, 330, rowH), vb)) changed = true;
        } else {
            const Rect r = centered(L, y, 386, rowH);
            const float half = (r.w - L.px(gap)) * 0.5f;
            if (ui_.toggle(a, {r.x, r.y, half, r.h}, va)) changed = true;
            if (ui_.toggle(b, {r.x + r.w - half, r.y, half, r.h}, vb)) changed = true;
        }
        y += L.px(rowH + gap);
    };
    heading("SOUND");
    {
        // MUSIC: a slider for the music's volume (0 off), heard as it moves, saved when let go; EFFECTS: a switch. One under
        // the other, or side by side when short.
        char mt[24];
        if (save_.musicPct > 0) std::snprintf(mt, sizeof mt, "MUSIC %d%%", save_.musicPct);
        else std::snprintf(mt, sizeof mt, "MUSIC OFF");
        Rect ms, es;
        if (roomy) {
            ms = centered(L, y, 330, rowH);
            y += L.px(rowH + gap);
            es = centered(L, y, 330, rowH);
        } else {
            const Rect r = centered(L, y, 386, rowH);
            const float half = (r.w - L.px(gap)) * 0.5f;
            ms = {r.x, r.y, half, r.h};
            es = {r.x + r.w - half, r.y, half, r.h};
        }
        float v = float(save_.musicPct) / 100.0f;
        if (ui_.slider("MUSIC", mt, ms, v)) {
            save_.musicPct = int(std::lround(v * 100.0f));
            applySettings();
            feedback_.uiTap();
            musicUnsaved_ = true;
        }
        if (musicUnsaved_ && !ui_.held("MUSIC")) {
            musicUnsaved_ = false;
            saveNow();
        }
        if (ui_.toggle("EFFECTS", es, save_.sound)) changed = true;
        y += L.px(rowH + gap);
    }
    {
        char b[32];
        std::snprintf(b, sizeof b, "SYNC %+d MS", save_.syncMs);
        ui_.text(b, W * 0.5f, y, 16, kWhite);
        if (ui_.button("SYNC -", {W * 0.5f - L.px(165), y - L.px(24), L.px(64), L.px(48)}, Ui::kSecondary, 0.7f)) save_.syncMs = maxv(-150, save_.syncMs - 10), changed = true;
        if (ui_.button("SYNC +", {W * 0.5f + L.px(101), y - L.px(24), L.px(64), L.px(48)}, Ui::kSecondary, 0.7f)) save_.syncMs = minv(150, save_.syncMs + 10), changed = true;
        y += L.px(rowH + gap);
    }
    heading("CONTROLS");
    pair("BUTTONS", save_.buttons, "HAPTICS", save_.haptics);
    {
        char b[32];
        std::snprintf(b, sizeof b, "DRAG %d%%", save_.dragPct);
        ui_.text(b, W * 0.5f, y, 16, kWhite);
        if (ui_.button("DRAG -", {W * 0.5f - L.px(165), y - L.px(24), L.px(64), L.px(48)}, Ui::kSecondary, 0.7f)) save_.dragPct = maxv(50, save_.dragPct - 10), changed = true;
        if (ui_.button("DRAG +", {W * 0.5f + L.px(101), y - L.px(24), L.px(64), L.px(48)}, Ui::kSecondary, 0.7f)) save_.dragPct = minv(200, save_.dragPct + 10), changed = true;
        y += L.px(rowH + gap);
    }
    heading("LOOK");
    {
        static const char* names[4] = {"EFFECTS: AUTO", "EFFECTS: LOW", "EFFECTS: MEDIUM", "EFFECTS: HIGH"};
        if (ui_.button(names[save_.tier + 1], centered(L, y, 330, rowH))) {
            save_.tier = save_.tier >= 2 ? -1 : save_.tier + 1;
            const int t = save_.tier >= 0 ? save_.tier : save_.probedTier >= 0 ? save_.probedTier : (env_.android ? 1 : 2);
            view_.setTier(t);
            changed = true;
        }
        y += L.px(rowH + gap);
    }
    if (ui_.toggle("REDUCE FLASHING", centered(L, y, 330, rowH), save_.reduceFlashing)) changed = true;
    y += L.px(rowH + gap);
    if (changed) {
        feedback_.uiTap();
        applySettings();
        saveNow();
    }
    (void)dt;
    if (roomy) {
        ui_.text("FONT: ROBOTO, APACHE 2.0.  SDL 3: ZLIB.", W * 0.5f, y + L.px(2), 11, kMuted);
        ui_.text("SOUND, MUSIC AND ART MADE IN CODE.", W * 0.5f, y + L.px(20), 11, kMuted);
    } else {
        ui_.text("ROBOTO: APACHE 2.0. SDL 3: ZLIB.", W * 0.5f, y - L.px(6), 10, kMuted);
    }
    const float backY = minv(L.bottom() - L.px(44), y + L.px(roomy ? 76 : 36));
    if (ui_.button("BACK", centered(L, backY, 220, 56), Ui::kPrimary)) {
        feedback_.uiBack();
        setScreen(settingsReturn_);
    }
}

// ---- The flow test: synthetic touches, found by label --------------------------------------------------------------------

void Game::tap(float x, float y) {
    PointerEvent d{PtrType::Down, 77, x, y, 0, 0};
    pointer(d);
    flowTapPending_ = true;
    flowX_ = x;
    flowY_ = y;
}

void Game::flowStep() {
    if (flowTapPending_) {
        PointerEvent u{PtrType::Up, 77, flowX_, flowY_, 0, 0};
        pointer(u);
        flowTapPending_ = false;
        return;
    }
    ++flowWait_;
    auto check = [&](bool ok, const char* name) {
        ++flowChecks_;
        if (!ok) ++flowFailures_;
        LW_TAG("FLOW", "%s %s", ok ? "ok" : "FAIL", name);
    };
    auto tapLabel = [&](const char* label) {
        const UiControl* c = ui_.find(label);
        if (!c) return false;
        tap(c->r.cx(), c->r.cy());
        return true;
    };
    auto next = [&]() {
        ++flowStep_;
        flowWait_ = 0;
    };
    switch (flowStep_) {
        case 1:
            if (savePath_[0]) {
                std::snprintf(savePath_ + std::strlen(savePath_) - std::strlen("save.txt"), 32, "flow_save.txt");
                std::remove(savePath_);
                saveEnabled_ = true;
                save_ = SaveData();
                save_.noticeSeen = true;
            }
            check(screen_ == Screen::Title, "starts on the title");
            next();
            break;
        case 2:
            if (flowWait_ > 3) {
                check(tapLabel("PLAY"), "the title has PLAY");
                next();
            }
            break;
        case 3:
            if (flowWait_ > 3) {
                check(screen_ == Screen::Play && !attract_, "PLAY starts a run");
                // A tap on the right half turns, a drag moves, a flick down slams (GAME_DESIGN 4.1).
                next();
            }
            break;
        case 4:
            if (world_.hasActive) {
                const int rot = world_.rot;
                tap(float(layout_.w) * 0.75f, float(layout_.h) * 0.5f);
                flowY_ = float(rot);
                next();
            } else if (flowWait_ > 120) {
                check(false, "a shard arrives");
                next();
            }
            break;
        case 5:
            if (flowWait_ > 4) {
                check(world_.hasActive, "the shard is still falling");
                next();
            }
            break;
        case 6: {
            const int x0 = world_.ax;
            const float cell = view_.cam.pixelsPerUnit(length(view_.cam.eye - view_.cam.target));
            gesture_.configure(cell, float(layout_.w));
            const double t = 1000.0;
            gesture_.down(88, 300, 900, t);
            for (int k = 1; k <= 10; ++k) gesture_.move(88, 300 + cell * 0.2f * float(k), 900, t + 0.02 * k);
            gesture_.up(88, 300 + cell * 2.0f, 900, t + 0.25);
            flowX_ = float(x0);
            next();
            break;
        }
        case 7:
            if (flowWait_ > 3) {
                check(world_.ax > int(flowX_) || !world_.hasActive, "a drag to the right moves the shard right");
                check(tapLabel("#PAUSE"), "the HUD has a pause ring");
                next();
            }
            break;
        case 8:
            if (flowWait_ > 3) {
                check(screen_ == Screen::Pause, "the ring opens PAUSE");
                check(tapLabel("SETTINGS"), "PAUSE has SETTINGS");
                next();
            }
            break;
        case 9: {
            // The MUSIC slider: a tap near its right end turns the music up to 90%; a tap where it was puts it back.
            static int before = 0;
            const UiControl* c = ui_.find("MUSIC");
            if (flowWait_ == 3) {
                check(screen_ == Screen::Settings, "SETTINGS is open");
                check(c != nullptr, "SETTINGS has the MUSIC slider");
                before = save_.musicPct;
                if (c) tap(Ui::sliderX(c->r, 0.9f, layout_), c->r.cy());
            } else if (flowWait_ == 8) {
                check(save_.musicPct == 90, "the MUSIC slider sets the music's volume");
                if (c) tap(Ui::sliderX(c->r, float(before) / 100.0f, layout_), c->r.cy());
            } else if (flowWait_ == 13) {
                check(save_.musicPct == before, "and sets it back");
                next();
            }
            break;
        }
        case 10:
        case 11:
        case 12: {
            static const char* names[3] = {"EFFECTS", "HAPTICS", "REDUCE FLASHING"};
            bool* vals[3] = {&save_.sound, &save_.haptics, &save_.reduceFlashing};
            const int k = flowStep_ - 10;
            static bool before = false;
            if (flowWait_ == 3) {
                check(screen_ == Screen::Settings, "SETTINGS is open");
                before = *vals[k];
                check(tapLabel(names[k]), names[k]);
            } else if (flowWait_ == 8) {
                check(*vals[k] != before, "a switch changes its setting");
                tapLabel(names[k]);
            } else if (flowWait_ == 13) {
                check(*vals[k] == before, "and changes it back");
                next();
            }
            break;
        }
        case 13:
            if (flowWait_ > 3) {
                check(tapLabel("BACK"), "SETTINGS has BACK");
                next();
            }
            break;
        case 14:
            if (flowWait_ > 3) {
                check(screen_ == Screen::Pause, "BACK returns to PAUSE");
                check(tapLabel("RESUME"), "PAUSE has RESUME");
                next();
            }
            break;
        case 15:
            if (flowWait_ > 3) {
                check(screen_ == Screen::Play, "RESUME returns to play");
                // The run is played to its end by the sloppy bot, fast.
                bot_.init(sim::BotPolicy::Sloppy, 3);
                useBot_ = true;
                next();
            }
            break;
        case 16:
            if (screen_ == Screen::Results) {
                check(true, "the top leads to RESULTS");
                SaveData again;
                check(loadSave(savePath_, again) && again.best[world_.startTrack - 1] == world_.score, "the save keeps the best score");
                useBot_ = false;
                check(tapLabel("RETRY"), "RESULTS has RETRY");
                next();
            } else if (flowWait_ > 60 * 120 && screenTime_ > 120.0f) {  // the rules run on the song clock, not frames
                check(false, "the sloppy bot tops out");
                next();
            } else if (screenTime_ > 30.0f) {
                // Some seeds outlast the sloppy bot: slam every shard where it arrives, a tower tops out in seconds.
                useBot_ = false;
                keyPresses_ |= sim::kPressSlam;
            }
            break;
        case 17:
            if (flowWait_ > 3) {
                check(screen_ == Screen::Play && world_.score == 0, "RETRY starts a new run");
                setScreen(Screen::Pause);
                next();
            }
            break;
        case 18:
            if (flowWait_ > 3) {
                check(tapLabel("QUIT RUN"), "PAUSE has QUIT RUN");
                next();
            }
            break;
        case 19:
            if (flowWait_ > 3) {
                check(screen_ == Screen::Title, "QUIT RUN goes to the title");
                LW_TAG("FLOW", "done: %d checks, %d failed", flowChecks_, flowFailures_);
                std::remove(savePath_);
                quit_ = true;
                exitCode_ = flowFailures_ ? 6 : 0;
                next();
            }
            break;
        default: break;
    }
}

}  // namespace lw
