#include "game/save.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace lw {

bool loadSave(const char* path, SaveData& out) {
    out = SaveData();
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    char line[600];
    bool ok = true;
    SaveData s;
    while (std::fgets(line, sizeof line, f)) {
        char* eq = std::strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char* v = eq + 1;
        v[std::strcspn(v, "\r\n")] = 0;
        const char* k = line;
        auto num = [&](long lo, long hi, int& dst) {
            char* end = nullptr;
            const long n = std::strtol(v, &end, 10);
            if (end == v || n < lo || n > hi) ok = false;
            else dst = int(n);
        };
        auto flag = [&](bool& dst) {
            if (!std::strcmp(v, "1")) dst = true;
            else if (!std::strcmp(v, "0")) dst = false;
            else ok = false;
        };
        if (!std::strcmp(k, "version")) num(1, 1000, s.version);
        else if (!std::strcmp(k, "furthest")) num(1, 10, s.furthestTrack);
        else if (!std::strcmp(k, "start")) num(1, 10, s.startTrack);
        else if (!std::strcmp(k, "best")) {
            char* p = v;
            for (int i = 0; i < 10 && *p; ++i) {
                char* end = nullptr;
                const long long n = std::strtoll(p, &end, 10);
                if (end == p || n < 0) {
                    ok = false;
                    break;
                }
                s.best[i] = n;
                p = *end == ',' ? end + 1 : end;
            }
        } else if (!std::strcmp(k, "chain")) num(0, 255, s.longestChain);
        else if (!std::strcmp(k, "burst")) num(0, 22, s.largestBurst);
        else if (!std::strcmp(k, "sound")) flag(s.sound);
        else if (!std::strcmp(k, "music")) {  // the old switch: off stays off
            bool on = true;
            flag(on);
            if (!on) s.musicPct = 0;
        } else if (!std::strcmp(k, "music_volume")) {  // the old scale (5x louder): off stays off, else the new default
            int old = 50;
            num(0, 100, old);
            if (old == 0) s.musicPct = 0;
        } else if (!std::strcmp(k, "music_level")) num(0, 100, s.musicPct);
        else if (!std::strcmp(k, "haptics")) flag(s.haptics);
        else if (!std::strcmp(k, "reduce_flashing")) flag(s.reduceFlashing);
        else if (!std::strcmp(k, "buttons")) flag(s.buttons);
        else if (!std::strcmp(k, "drag")) num(50, 200, s.dragPct);
        else if (!std::strcmp(k, "sync")) num(-150, 150, s.syncMs);
        else if (!std::strcmp(k, "tier")) num(-1, 2, s.tier);
        else if (!std::strcmp(k, "probed")) num(-1, 2, s.probedTier);
        else if (!std::strcmp(k, "notice")) flag(s.noticeSeen);
        else if (!std::strcmp(k, "refresh60")) flag(s.refresh60);
        else if (!std::strcmp(k, "hints")) {
            char* end = nullptr;
            s.hints = u32(std::strtoul(v, &end, 10));
            if (end == v) ok = false;
        }
    }
    std::fclose(f);
    if (!ok) return false;
    if (s.startTrack > s.furthestTrack) s.startTrack = s.furthestTrack;
    out = s;
    return true;
}

bool writeSave(const char* path, const SaveData& s) {
    char tmp[600];
    std::snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE* f = std::fopen(tmp, "wb");
    if (!f) return false;
    std::fprintf(f, "version=%d\nfurthest=%d\nstart=%d\nbest=", s.version, s.furthestTrack, s.startTrack);
    for (int i = 0; i < 10; ++i) std::fprintf(f, "%s%lld", i ? "," : "", (long long)s.best[i]);
    std::fprintf(f,
                 "\nchain=%d\nburst=%d\nsound=%d\nmusic_level=%d\nhaptics=%d\nreduce_flashing=%d\nbuttons=%d\ndrag=%d\nsync=%d\ntier=%d\n"
                 "probed=%d\nnotice=%d\nrefresh60=%d\nhints=%u\n",
                 s.longestChain, s.largestBurst, s.sound, s.musicPct, s.haptics, s.reduceFlashing, s.buttons, s.dragPct, s.syncMs, s.tier,
                 s.probedTier, s.noticeSeen, s.refresh60, s.hints);
    const bool ok = std::fflush(f) == 0;
    std::fclose(f);
    if (!ok) return false;
#ifdef _WIN32
    std::remove(path);
#endif
    return std::rename(tmp, path) == 0;
}

}  // namespace lw
