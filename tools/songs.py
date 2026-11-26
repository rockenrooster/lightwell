"""The ten songs' data in RAVEFORM's style (its design/music/track*.json: per chord a bass note, a four-note pad voicing, a
stab triad and a sixteen-step arpeggio; velocity patterns of sixteen steps; bass lines of [step, semitones, velocity,
length]), written for LIGHTWELL's own keys, progressions and tempi. Voicings are voice-led by code so the pads move by the
smallest steps. Writes src/audio/songs.inc (included by src/audio/band.cpp).

    python -I -B tools/songs.py [--check]
"""
import itertools
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "src", "audio", "songs.inc")

PC = {"C": 0, "C#": 1, "Db": 1, "D": 2, "D#": 3, "Eb": 3, "E": 4, "F": 5, "F#": 6, "Gb": 6, "G": 7, "G#": 8, "Ab": 8,
      "A": 9, "A#": 10, "Bb": 10, "B": 11}
QUAL = {"": [0, 4, 7], "m": [0, 3, 7], "maj7": [0, 4, 7, 11], "m7": [0, 3, 7, 10], "m9": [0, 3, 7, 10, 14],
        "6": [0, 4, 7, 9], "7": [0, 4, 7, 10], "9": [0, 4, 7, 10, 14], "add9": [0, 4, 7, 14], "m6": [0, 3, 7, 9],
        "sus2": [0, 2, 7]}
SCALES = {"minor": [0, 2, 3, 5, 7, 8, 10], "dorian": [0, 2, 3, 5, 7, 9, 10], "phrygian": [0, 1, 3, 5, 7, 8, 10],
          "harmonic": [0, 2, 3, 5, 7, 8, 11], "lydian": [0, 2, 4, 6, 7, 9, 11], "major": [0, 2, 4, 5, 7, 9, 11]}

# Drum patterns (digits: velocity ninths).
DRUMS = {
    "house": dict(kick="9...9...9...9...", clap="....9.......9...", hat_off="..7...7...7...7.", hat_16="4363436343634363",
                  ohat="..8...8...8...8.", shaker="6343634363436343", pulse="9.......9......."),
    "dub": dict(kick="9...9...9...9...", clap="....5.......5..4", hat_off="..6...6...6...6.", hat_16="3242324232423242",
                ohat="..6.......6.....", shaker="5343534353435343", pulse="9.....7........."),
    "electro": dict(kick="9.....9...9.....", clap="....9.......9...", hat_off="..7...7...7...7.", hat_16="7353735373537353",
                    ohat="......8.......8.", shaker="5343534353435343", pulse="9..7..9........."),
    "trance": dict(kick="9...9...9...9...", clap="....9.......9...", hat_off="..8...8...8...8.", hat_16="4363436343634363",
                   ohat="..8...8...8...8.", shaker="6343634363436343", pulse="9...9...9...9..."),
    "techno": dict(kick="9...9...9...9...", clap="....7.......7...", hat_off="..8...8...8...8.", hat_16="6464646464646464",
                   ohat="..7...7...7...7.", shaker="7454745474547454", pulse="9..6..9..6..9..."),
    "halftime": dict(kick="9.......9.......", clap="........9.......", hat_off="..6...6...6...6.", hat_16="4253425342534253",
                     ohat="......7.......7.", shaker="5343534353435343", pulse="9..............."),
    "breaks": dict(kick="9.....9...9.....", clap="....9..6....9...", hat_off="..7...7...7...7.", hat_16="6363636363636363",
                   ohat="..............8.", shaker="5343534353435343", pulse="9.....9........."),
    "disco": dict(kick="9...9...9...9...", clap="....9.......9...", hat_off="..9...9...9...9.", hat_16="4363436343634363",
                  ohat="..9...9...9...9.", shaker="6454645464546454", pulse="9.......9......."),
    "twostep": dict(kick="9.........9.....", clap="....9.......9...", hat_off="..7...7...7...7.", hat_16="6464646464646464",
                    ohat="..............8.", shaker="7353735373537353", pulse="9.........9....."),
}
STABS = {"house": "...7..9....7..9.", "dub": "..7.......6.....", "electro": "..8..8....8..8..", "trance": "..7...7...7...7.",
         "techno": "...8......8.....", "halftime": "..........7.....", "breaks": "...7..8.....7...", "disco": "..8...8...8...8.",
         "twostep": "...7.......7...."}
# Bass lines: [step, semitones from the chord's bass note, velocity, length in steps].
BASS = {
    "offbeat": ([[2, 0, .9, 1.5], [6, 0, .9, 1.5], [10, 0, .9, 1.5], [14, 0, .9, 1.2]],
                [[2, 0, .9, .9], [3, 0, .75, .9], [6, 0, .9, .9], [7, 0, .75, .9], [10, 0, .9, .9], [11, 0, .75, .9],
                 [14, 0, .9, .9], [15, 12, .8, .9]]),
    "dub": ([[0, 0, .9, 3], [6, 0, .8, 2], [10, 0, .85, 3]],
            [[0, 0, .9, 2], [3, 0, .75, 1], [6, 0, .85, 2], [10, 0, .85, 2], [14, 12, .7, 1]]),
    "octave": ([[0, 0, .9, 1], [2, 12, .75, 1], [4, 0, .9, 1], [6, 12, .75, 1], [8, 0, .9, 1], [10, 12, .75, 1],
                [12, 0, .9, 1], [14, 12, .75, 1]],
               [[0, 0, .9, .9], [2, 12, .8, .9], [3, 0, .7, .9], [4, 0, .9, .9], [6, 12, .8, .9], [8, 0, .9, .9],
                [10, 12, .8, .9], [11, 0, .7, .9], [12, 0, .9, .9], [14, 12, .8, .9]]),
    "gallop": ([[2, 0, .9, .9], [3, 0, .7, .9], [6, 0, .9, .9], [7, 0, .7, .9], [10, 0, .9, .9], [11, 0, .7, .9],
                [14, 0, .9, .9], [15, 0, .7, .9]],
               [[1, 0, .7, .9], [2, 0, .9, .9], [3, 0, .7, .9], [5, 0, .7, .9], [6, 0, .9, .9], [7, 0, .7, .9],
                [9, 0, .7, .9], [10, 0, .9, .9], [11, 0, .7, .9], [14, 0, .9, .9]]),
    "rolling": ([[2, 0, .9, 1], [3, 0, .7, .9], [6, 0, .9, 1], [7, 0, .7, .9], [10, 0, .9, 1], [11, 0, .7, .9], [14, 0, .9, 1.2]],
                [[1, 0, .7, .9], [2, 0, .9, .9], [3, 0, .8, .9], [5, 0, .7, .9], [6, 0, .9, .9], [7, 0, .8, .9],
                 [9, 0, .7, .9], [10, 0, .9, .9], [11, 0, .8, .9], [14, 0, .9, .9]]),
    "long": ([[0, 0, .9, 7], [8, 0, .85, 7]], [[0, 0, .9, 5], [6, 0, .8, 2], [8, 0, .9, 5], [14, 12, .7, 2]]),
    "square8": ([[0, 0, .9, 1.6], [2, 12, .8, 1.6], [4, 0, .9, 1.6], [6, 12, .8, 1.6], [8, 0, .9, 1.6], [10, 12, .8, 1.6],
                 [12, 0, .9, 1.6], [14, 12, .8, 1.6]],
                [[0, 0, .9, .9], [1, 12, .7, .9], [2, 0, .9, .9], [4, 0, .9, .9], [5, 12, .7, .9], [6, 0, .9, .9],
                 [8, 0, .9, .9], [9, 12, .7, .9], [10, 0, .9, .9], [12, 0, .9, .9], [14, 12, .8, .9]]),
    "twostep": ([[0, 0, .9, 6], [10, 0, .85, 5]], [[0, 0, .9, 5], [6, 0, .7, 2], [10, 0, .9, 4], [14, 12, .7, 2]]),
}
# Arpeggio shapes: indices into the ladder of chord tones from the start note ('p' = the scale step under ladder[3]).
ARPS = {
    "updown": [0, 1, 2, 3, 2, 1, 2, 1, 0, 1, 2, 3, "p", 2, 1, 2],
    "fall": [3, 2, 1, 0, 2, 1, 0, 1, 3, 2, 1, 0, 1, 0, 1, 2],
    "cell3": [0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 3],
    "pedal": [4, 0, 4, 1, 4, 2, 4, 1, 4, 0, 4, 1, 4, 2, 4, 3],
    "broken": [0, 2, 1, 3, 2, 4, 3, 5, 4, 3, 2, 4, 1, 3, 0, 2],
    "harp": [0, 1, 2, 3, 4, 3, 2, 1, 1, 2, 3, 4, 5, 4, 3, 2],
}

# The ten (GAME_DESIGN 7; the tempi are the rules', sim/world.cpp kBpm).
SONGS = [
    dict(name="OCULUS", key="D", scale="minor", swing=54, chords=["Dm9", "Bbmaj7", "Fmaj7", "C6"], drums="house",
         bass="offbeat", arp="updown", lead=0),
    dict(name="UNDERTOW", key="F", scale="minor", swing=52, chords=["Fm9", "Fm7", "Dbmaj7", "Eb6"], drums="dub", bass="dub",
         arp="cell3", lead=0),
    dict(name="HALOGEN", key="A", scale="harmonic", swing=50, chords=["Am", "G", "F", "E"], drums="electro", bass="square8",
         arp="broken", lead=1),
    dict(name="BOREALIS", key="E", scale="minor", swing=50, chords=["Em", "C", "G", "D"], drums="trance", bass="gallop",
         arp="pedal", lead=0),
    dict(name="KILN", key="G", scale="minor", swing=50, chords=["Gm", "Gm7", "Ebmaj7", "F"], drums="techno", bass="rolling",
         arp="fall", lead=0),
    dict(name="NOON", key="C", scale="lydian", swing=54, chords=["Cmaj7", "D", "Em7", "D"], drums="house", bass="octave",
         arp="updown", lead=0),
    dict(name="AFTERIMAGE", key="B", scale="minor", swing=50, chords=["Bm", "G", "D", "A"], drums="halftime", bass="long",
         arp="harp", lead=0),
    dict(name="ARCADE", key="D", scale="minor", swing=50, chords=["Dm", "C", "Bb", "A"], drums="breaks", bass="square8",
         arp="broken", lead=1),
    dict(name="MIRROR ROOM", key="F#", scale="dorian", swing=56, chords=["F#m9", "B9", "Emaj7", "C#m7"], drums="disco",
         bass="octave", arp="harp", lead=0),
    # The finale: Track 1's chords and arpeggio come home, at the top tempo, over a two-step break.
    dict(name="LIGHTS OUT", key="D", scale="minor", swing=50, chords=["Dm9", "Bbmaj7", "Fmaj7", "C6"], drums="twostep",
         bass="twostep", arp="updown", lead=0),
]


def parse(sym):
    root = sym[:2] if len(sym) > 1 and sym[1] in "#b" else sym[:1]
    return PC[root], QUAL[sym[len(root):]]


def key_root_midi(key):
    """The key's root in octave 3 (C3 = 48 .. B3 = 59), as band.cpp's rootMidi."""
    return 48 + PC[key]


def voice(pcs, lo, hi, prev, centre, n, span=15):
    """n notes, one of each chosen pitch class, in [lo, hi], spanning at most `span` semitones; nearest the previous voicing
    (or the centre), seconds between neighbours avoided (they muddy a pad in this register)."""
    best, bestCost = None, 1e9
    options = [[p + 12 * o for o in range(0, 11) if lo <= p + 12 * o <= hi] for p in pcs]
    for combo in itertools.product(*options):
        notes = sorted(combo)
        if len(set(notes)) < n or notes[-1] - notes[0] > span:
            continue
        cost = sum(abs(a - b) for a, b in zip(notes, prev)) if prev else abs(sum(notes) / n - centre) * n
        cost += 3 * sum(1 for a, b in zip(notes, notes[1:]) if b - a <= 2)
        if cost < bestCost:
            best, bestCost = notes, cost
    return best


def chord_data(song):
    kr = key_root_midi(song["key"])
    scale = [(PC[song["key"]] + s) % 12 for s in SCALES[song["scale"]]]
    out, prevPad, prevStab = [], None, None
    for sym in song["chords"]:
        r, ivs = parse(sym)
        pcs = [(r + i) % 12 for i in ivs]
        bass = next(m for m in range(40, 52) if m % 12 == r)
        padPcs = pcs if len(pcs) <= 4 else pcs[1:5]  # a ninth chord rootless (third, fifth, seventh, ninth): the bass has the root
        if len(padPcs) == 3:
            padPcs = padPcs + [padPcs[0]]
        pad = voice(padPcs[:3] if len(set(padPcs)) == 3 else padPcs, 53, 74, prevPad, 62, 3 if len(set(padPcs)) == 3 else 4)
        if len(pad) == 3:
            pad = sorted(pad + [pad[0] + 12])
        stabPcs = [pcs[0], pcs[1], pcs[2]]
        stab = voice(stabPcs, 64, 80, prevStab, 72, 3, span=9)
        prevPad, prevStab = pad, stab
        # The arpeggio's ladder (as RAVEFORM's): the triad up through the octaves, from the root nearest F#4 (66), or C4 for
        # the shapes that climb past the octave.
        ladder = sorted({p + 12 * o for p in pcs[:3] for o in range(3, 9)})
        reach = max(i for i in ARPS[song["arp"]] if i != "p")
        target = 66 if reach <= 3 else 60
        start = min((i for i in range(len(ladder)) if ladder[i] % 12 == r), key=lambda i: abs(ladder[i] - target))
        arp = []
        for idx in ARPS[song["arp"]]:
            if idx == "p":
                top = ladder[start + 3]
                arp.append(max(m for m in range(top - 3, top) if m % 12 in scale))
            else:
                arp.append(ladder[start + idx])
        # The chord's tones for the effects (semitones from the key's root): its root under or at the key, then up.
        rootOff = (r - PC[song["key"]]) % 12
        if rootOff > 6:
            rootOff -= 12
        tones = [rootOff + i for i in (ivs + [12])[:4]]
        out.append(dict(bass=bass, pad=pad, stab=stab, arp=arp, tones=tones))
    return kr, out


def kick_hz(song):
    """The kick's body tuned to the key: of the root and fifth, the frequency nearest 55 Hz."""
    cands = [440.0 * 2 ** ((pc + 12 * octave - 69) / 12) for pc in (PC[song["key"]], (PC[song["key"]] + 7) % 12)
             for octave in range(1, 4)]
    cands = [f for f in cands if 46.0 <= f <= 66.0] or [55.0]
    return round(min(cands, key=lambda f: abs(f - 55.0)), 2)


def emit():
    lines = ["// Generated by tools/songs.py: do not edit by hand.", "const Song kSongs[10] = {"]
    for s in SONGS:
        kr, chords = chord_data(s)
        d = DRUMS[s["drums"]]
        g, dr = BASS[s["bass"]]
        def notes(lst):
            return "{" + ", ".join("{%d, %d, %.2ff, %.2ff}" % (a, b, c, e) for a, b, c, e in lst) + "}"
        ch = ", ".join(
            "{%d, {%s}, {%s}, {%s}, {%s}}" % (c["bass"], ", ".join(map(str, c["pad"])), ", ".join(map(str, c["stab"])),
                                             ", ".join(map(str, c["arp"])), ", ".join(map(str, c["tones"])))
            for c in chords)
        lines.append('    // %s: %s %s, %s, %s drums, %s bass, %s arpeggio.' % (
            s["name"], s["key"], s["scale"], " | ".join(s["chords"]), s["drums"], s["bass"], s["arp"]))
        lines.append('    {"%s", %d, %d, %.2ff, %d,\n     {%s},\n     "%s", "%s", "%s", "%s", "%s", "%s", "%s", "%s",\n'
                     '     %s, %d,\n     %s, %d},' % (
                         s["name"], kr, s["swing"], kick_hz(s), s["lead"], ch, d["kick"], d["clap"], d["hat_off"],
                         d["hat_16"], d["ohat"], d["shaker"], STABS[s["drums"]], d["pulse"], notes(g), len(g), notes(dr),
                         len(dr)))
    lines.append("};")
    return "\n".join(lines) + "\n"


def main():
    text = emit()
    if "--check" in sys.argv:
        cur = open(OUT, encoding="utf-8").read() if os.path.exists(OUT) else ""
        print("songs.inc is current" if cur == text else "songs.inc is stale: run tools/songs.py")
        return 0 if cur == text else 1
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    for s in SONGS:
        kr, chords = chord_data(s)
        print("%-12s kick %.1f Hz  " % (s["name"], kick_hz(s)) + "  ".join(
            "%s pad %s stab %s" % (sym, c["pad"], c["stab"]) for sym, c in zip(s["chords"], chords)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
