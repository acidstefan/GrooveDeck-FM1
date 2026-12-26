#!/usr/bin/env python3
"""Erzeugt core/gd_presets_data.c: 110 Song-Presets (preset_songs.py) und die Kanal-Presets (preset_sounds.py).
Danach tools/gen_presets_pack.py aufrufen (Kanal-Presets fuer die Firmware).

  python3 tools/gen_songs.py            erzeugen
  python3 tools/gen_songs.py --levels   Pegel messen (tools/preset_levels.c, braucht cc) und einarbeiten

Kanalpegel stehen in tools/song_levels.json; sie sind gemessen (Einzelkanal, lautester Teil ueber 64 Takte)."""
import json
import math
import random
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_presets_c as G0
import preset_songs as S
import preset_sounds as K

ROOT = Path(__file__).resolve().parents[1]
LEVELS = ROOT / "tools" / "song_levels.json"
PN = ["BD", "SD", "TM", "PC", "CP", "CH", "OH", "CY", "C2"]
PART = {n: i for i, n in enumerate(PN)}
PART.update(AC=13, BS=14, LD=15)
F = {n: i for i, n in enumerate(
    "lfoon mono pitch ftype cut res egint level pan egt ampeg roll fxs fxsel mtype mdep mspd mdest msync duck "
    "glmode lowb mnoise o1 o2 o2p omod obal dist pmt pmd pms adec fmodel ftrk ffm accd accs swsp od muf msine pmbar pmloop "
    "mbar mloop src tube arp hold style grid oct agate shuf aacc chord form voic clen".split())}
SLOT0 = F["clen"] + 1
SCALES = {"min": (0, 2, 3, 5, 7, 8, 10), "maj": (0, 2, 4, 5, 7, 9, 11), "dor": (0, 2, 3, 5, 7, 9, 10),
          "phr": (0, 1, 3, 5, 7, 8, 10), "phrd": (0, 1, 4, 5, 7, 8, 10), "mix": (0, 2, 4, 5, 7, 9, 10), "lyd": (0, 2, 4, 6, 7, 9, 11)}
KEYS = {"C": 36, "Db": 37, "D": 38, "Eb": 39, "E": 28, "F": 29, "F#": 30, "G": 31, "Ab": 32, "A": 33, "Bb": 34, "B": 35}
FORMS = ["Dur", "Moll", "Dom7", "Min7", "Sus4", "Sus2", "Maj7", "Dim", "Aug", "Power", "Add9", "Min9", "Dom9", "Maj9", "6",
         "Min6", "Dim7", "m7b5", "7sus4", "7#9", "13", "Quartal", "Cluster", "Oktaven", "TranceStack", "TechnoStab",
         "DeepHouse", "RaveStack"]
SHAPE = {"Dur": (0, 4, 7), "Moll": (0, 3, 7), "Dom7": (0, 4, 7, 10), "Min7": (0, 3, 7, 10), "Sus4": (0, 5, 7), "Sus2": (0, 2, 7),
         "Maj7": (0, 4, 7, 11), "Power": (0, 7), "Add9": (0, 4, 7, 2), "Min9": (0, 3, 7, 10, 2), "Dom9": (0, 4, 7, 10, 2),
         "Maj9": (0, 4, 7, 11, 2), "Dim": (0, 3, 6)}
STYLE = {"Up": 0, "Down": 1, "UpDown": 2, "DownUp": 3, "Random": 4, "TranceGate": 9}
GRID = {"8": 1, "8T": 2, "16": 3, "16T": 4, "32": 5, "4T": 6, "32T": 7}
FX = ["rev", "sync", "short", "mod", "grain", "cho", "pha", "ring", "talk", "pit", "comp", "dist", "deci", "eq", "lpf", "hpf"]
DELAY = {"sync", "short", "mod", "grain", "cho", "pit"}
DEST = {"cut": 1, "amp": 2, "pan": 3, "f1a": 4, "f1b": 5, "f2a": 6, "f2b": 7, "f3a": 8, "f3b": 9}
TAKT = {"1/32T": 0, "1/32": 1, "1/16T": 2, "1/16": 3, "1/8T": 4, "1/8": 5, "1/4T": 6, "1/4": 7, "1/2T": 8, "1/2": 9}
GATECUT = {"SD": .6, "TM": .45, "PC": .62, "CP": .62, "CH": .8, "OH": .8, "CY": .8, "C2": .8}   # Tiefpass-Mitte zum Ein-/Ausblenden
ROLE = {"BD": .8, "SD": .6, "TM": .5, "PC": .4, "CP": .5, "CH": .35, "OH": .4, "CY": .35, "C2": .35, "BS": .6, "LD": .5}
# Zielpegel je Kanal gegen die Bassdrum in dB (gemessen wie in preset_levels.c)
TARGET = {"BD": 0, "SD": -3, "TM": -6, "PC": -10, "CP": -4.5, "CH": -13, "OH": -10.5, "CY": -13, "C2": -14, "BS": -2.5, "LD": -5}
REF = -17.5   # Bassdrum allein
MIX = -20.0   # Effektivwert der Mischung; leisere Songs bekommen mehr LEVEL MAX (Headroom)


def takt(t):
    return (TAKT[t] if t in TAKT else 11 + int(t) - 1) / 74


def kv(txt):
    out = {}
    for e in txt.split():
        k, v = e.split("=")
        out[k] = int(v[:-1]) / 74 if v.endswith("s") else float(v)
    return out


def sound(cat, name):
    t = dict(K.CATS)[cat]
    m = [x for x in t if x[0] == name] or [x for x in t if x[0].startswith(name)]
    if not m:
        raise SystemExit("Klang unbekannt: %s (%d)" % (name, cat))
    d = kv(K.BASE.get(cat, ""))
    d.update(kv(m[0][1]))
    return d


def tile(s, n=64):
    if n % len(s):
        raise SystemExit("Patternlaenge %d: %s" % (len(s), s))
    return (s * (n // len(s)))[:n]


def in_scale(notes, sc):
    return all(n % 12 in sc for n in notes)


def chord_for(form, deg, sc):
    """Akkordform und Grundton (Halbtoene) fuer einen Takt auf Stufe deg: bleibt in der Tonleiter; passt die feste Form
    dort nicht, wird auf eine andere Stufe umgedeutet (z. B. Dm7 ueber F), auf der sie die meisten Toene teilt"""
    root = sc[deg % 7]
    if form not in SHAPE or in_scale([root + i for i in SHAPE[form]], sc):
        return root, 9
    tri = {sc[(deg + k) % 7] for k in (0, 2, 4)}
    best = (None, -1)
    for d in range(7):
        n = {(sc[d] + i) % 12 for i in SHAPE[form]}
        if in_scale(n, sc) and len(n & tri) > best[1]:
            best = (sc[d], len(n & tri))
    return best


def notes(line, root, sc, prog, chordform=None):
    """-> Liste (Step, MIDI-Note, Laenge)"""
    out = []
    t = tile(line)
    for i, c in enumerate(t):
        if c == ".":
            continue
        if c == "-":
            if out and out[-1][0] + out[-1][2] == i and out[-1][2] < 16:
                out[-1][2] += 1
            continue
        d = int(c) if c.isdigit() else ord(c) - 104 + (0 if c != "h" else 8)
        bar = i // 16
        if chordform:
            r, _ = chord_for(chordform, prog[bar] + d, sc)
            if r > 7:
                r -= 12
            n = root + r
        else:
            p = prog[bar] + d
            n = root + sc[p % 7] + 12 * (p // 7) - (12 if prog[bar] > 4 else 0)
        while n < 24:
            n += 12
        out.append([i, n, 1])
    return out


class Song:
    def __init__(self, genre, sub, line, levels):
        c = [x.strip() for x in line.split("|")]
        assert len(c) == 10, line
        self.genre, self.sub, self.name = genre, sub, c[0]
        rnd = random.Random(self.name)
        g = {}
        off = {}
        for e in S.G[genre].split():
            k, v = e.split("=")
            (off if k.isupper() or k == "C2" else g)[k] = float(v)
        self.off = off
        bpm, key, scn = c[1].split()
        self.bpm = float(bpm)
        self.sc = SCALES[scn]
        root = KEYS[key]
        bp, lp = ([int(x) for x in w] for w in c[2].split())
        self.p = {n: {} for n in PART if n != "AC"}
        self.steps = {}
        warn = []
        # ---- Klaenge
        kit = [x.strip() for x in c[3].split(",")]
        assert len(kit) == 9, self.name
        for i, n in enumerate(PN):
            q = self.p[n]
            nm = {"Big": "Big Room", "Low": "Low"}.get(kit[i], kit[i])
            q.update(sound(7 if i == 8 else i, nm))
            if i < 4:
                q.update(mdep=.5, mtype=2, mnoise=0)
            for k, a in (("adec", .04), ("cut", .03), ("pitch", .012 if i in (1, 3) else (.05 if i > 4 else 0))):
                if k in q and not (k == "cut" and i == 0):
                    q[k] = min(1, max(0, q[k] + rnd.uniform(-a, a)))
                elif k == "pitch" and i > 4:
                    q[k] = .5 + rnd.uniform(-a, a)
        # Bassdrum und Tom auf Grundton bzw. Quinte stimmen
        for n, st in (("BD", 0), ("TM", 7)):
            hz = 20 * 600 ** self.p[n]["pitch"]
            f = 440 * 2 ** ((root + st - 69) / 12)
            f *= 2 ** round(math.log2(hz / f))
            self.p[n]["pitch"] = math.log(f / 20) / math.log(600)
        # ---- Pattern
        kick, sn, hat, perc, acc, fill = c[4].split()
        self.steps["BD"] = S.KICK[kick]
        for d in (S.SNARE[sn], S.HAT[hat], S.PERC[perc]):
            self.steps.update(d)
        self.steps["AC"] = S.ACC[acc]
        self.steps = {k: tile(v) for k, v in self.steps.items()}
        for k, v in S.FILL[fill].items():
            assert len(v) == 16
            self.steps[k] = self.steps.get(k, "." * 64)[:48] + v
        if "CY" not in self.steps:
            self.steps["CY"] = "x" + "." * 63
        # ---- Bass
        snd, ln, o = c[5].split(",")
        self.p["BS"].update(sound(14, snd))
        self.notes = {"BS": notes(S.LINE[ln], root + 12 * int(o), self.sc, bp)}
        # ---- Lead
        w = c[6].split(",")
        self.p["LD"].update(sound(15, w[0]))
        mode = w[3].split(":")
        q, form = self.p["LD"], None
        lroot = root + 24 + 12 * int(w[2])
        if mode[0] in ("ch", "arp"):
            if mode[0] == "arp":
                q.update(arp=1, hold=2, style=STYLE[mode[1]], grid=GRID[mode[2]], oct=int(mode[3]) - 1, agate=.55, aacc=.4)
                mode = mode[2:]
            form, n = mode[-2], int(mode[-1])
            if form.startswith("auto"):
                cand = ["Moll", "Dur"] if form == "auto3" else ["Min7", "Maj7"]
                form = max(cand, key=lambda f: sum(chord_for(f, d, self.sc)[1] for d in lp))
                if n == 5:
                    form = {"Min7": "Min9", "Maj7": "Maj9"}[form]
                    if sum(chord_for(form, d, self.sc)[1] or 0 for d in lp) < 8:
                        form = "Maj7"
            q.update(chord=1, form=FORMS.index(form), clen=n - 1)
            if any(chord_for(form, d, self.sc)[0] is None for d in lp):
                raise SystemExit("%s: Form %s passt nicht" % (self.name, form))
            lroot = root + 24 if root >= 33 else root + 36
            lroot += 12 * int(w[2])
        self.notes["LD"] = notes(S.LINE[w[1]], lroot, self.sc, lp, form)
        for n, a in (("BS", .03), ("LD", .035)):
            for k in ("cut", "egt", "adec"):
                if k in self.p[n]:
                    self.p[n][k] = min(1, max(0, self.p[n][k] + rnd.uniform(-a, a)))
        self.p["BS"]["duck"], self.p["LD"]["duck"] = g["dbs"], g["dld"]
        # ---- Panorama
        s = rnd.choice((-1, 1))
        for n, a in (("PC", .22), ("CH", -.14), ("OH", .1), ("TM", -.16), ("CY", .2), ("C2", -.24)):
            self.p[n]["pan"] = .5 + s * a
        # ---- Effekte
        self.g = {G0.GLOBALS.index("gate"): g["gate"], G0.GLOBALS.index("tubeMaster"): g["tube"], G0.GLOBALS.index("goodOn"): 1,
                  G0.GLOBALS.index("goodAmt"): g["amt"], G0.GLOBALS.index("goodStyle"): g["good"], G0.GLOBALS.index("goodAuto"): 1}
        fx = [x.split() for x in c[7].split(";")]
        assert len(fx) == 3
        if sum(f[0] in DELAY for f in fx) > 1 or sum(f[0] == "rev" for f in fx) > 1:
            raise SystemExit(self.name + ": nur ein Delay-Effekt und ein Hall moeglich")
        for i, f in enumerate(fx):
            b = G0.GLOBALS.index("fx1_type") + 3 * i
            self.g[b], self.g[b + 1], self.g[b + 2] = FX.index(f[0]), float(f[1]), float(f[2])
        used = set()
        for e in c[8].split():
            n, k = e[:2], int(e[2:])
            self.p[n].update(fxs=1, fxsel=k - 1)
            used.add(k)
        # ---- LFOs
        seen = set()
        for e in c[9].split(";"):
            self.lfo(e.split(), seen, used)
        lev = levels.get(self.name, {})
        if lev.get("MAX", .5) != .5:
            self.g[18] = lev["MAX"]
        for n in self.p:
            self.p[n]["level"] = lev.get(n, ROLE[n])
        for n in list(self.p):
            if n not in self.steps and n not in self.notes:
                if "mdep" not in self.p[n] or self.p[n]["mdep"] == .5:
                    del self.p[n]

    def lfo(self, w, seen, used):
        n, form = w[0], re.match(r"(tri|sqr|saw|sin|s&h)(-?)(.+)$", w[1])
        q = self.p[n]
        if n in seen:
            raise SystemExit("%s: zwei LFOs auf %s" % (self.name, n))
        seen.add(n)
        q.update(mtype={"saw": 0, "sqr": 1, "tri": 2, "s&h": 3, "sin": 0}[form[1]], msine=float(form[1] == "sin"), mnoise=0,
                 mspd=takt(form[3]), mbar=3, mloop=1, msync=0)
        playing = n in self.steps or n in self.notes
        if w[2].startswith("gate"):   # Kanal kommt und geht: Tiefpass ueber 8 Oktaven zu und auf
            if not playing:
                raise SystemExit("%s: %s spielt nicht" % (self.name, n))
            first = -1 if (w[2] == "gate-") else 1
            if n in ("BS", "LD"):
                q["cut"] = max(.02, q["cut"] - 4 / math.log2(1000))
            else:
                q.update(ftype=0, fmodel=3, cut=GATECUT[n], res=0, egint=.5)
            q.update(mdest=1, mdep=.5 + .5 * first)
            return
        q["mdest"] = DEST[w[2]]
        if q["mdest"] < 4 and not playing:
            raise SystemExit("%s: %s spielt nicht" % (self.name, n))
        if q["mdest"] >= 4 and (q["mdest"] - 4) // 2 + 1 not in used:
            raise SystemExit("%s: Effekt fuer LFO %s ist nicht belegt" % (self.name, n))
        d = float(w[3])
        if w[2] == "cut":
            d = min(.5, d * {"LD": 1.5, "BS": 1.3}.get(n, 1))
        q["mdep"] = .5 + .5 * d

    def encode(self):
        out = bytearray()
        t = int(round(self.bpm * 10))
        out += bytes([1, t & 255, t >> 8, 2, 64])
        for n, s in self.steps.items():
            m = sum(1 << i for i, ch in enumerate(s) if ch == "x")
            out += bytes([3, PART[n], 8]) + m.to_bytes(8, "little")
        for k, n in enumerate(("BS", "LD")):
            no, le, m = [60] * 64, [1] * 64, 0
            for i, x, l in self.notes[n]:
                no[i], le[i] = x, l
                m |= 1 << i
            out += bytes([3, PART[n], 8]) + m.to_bytes(8, "little")
            out += bytes([4, k, 64]) + bytes(no) + bytes([5, k, 64]) + bytes(le)

        def par(pid, v):
            e = G0.enc_val(round(v, 4))
            out.extend(bytes([6, pid & 255, pid >> 8, e & 255, e >> 8]))
        for k, v in sorted(self.g.items()):
            par(k, v)
        for n, q in self.p.items():
            for f, v in sorted(q.items(), key=lambda x: F[x[0]]):
                par(G0.PART_BASE + PART[n] * G0.PF_COUNT + F[f], v)
        out.append(0)
        return bytes(out)


def songs():
    lev = json.loads(LEVELS.read_text()) if LEVELS.exists() else {}
    out, genre, sub = [], -1, 0
    for ln in S.SONGS.strip().split("\n"):
        if ln.startswith("@"):
            assert sub in (0, 5)
            genre, sub = int(ln[1:]), 0
            continue
        out.append(Song(genre, sub, ln, lev))
        sub += 1
    assert len(out) == 110 and len({s.name for s in out}) == 110
    return out


def head():
    """Richtungen und Unterstile stehen in der bisherigen Datei"""
    t = (ROOT / "core" / "gd_presets_data.c").read_text()
    return t[t.index("const int gd_num_genres"):t.index("const int gd_num_presets")]


def write(sl):
    blob, L, C = bytearray(), [], []
    for s in sl:
        L.append("    { %d, %d, %s, %d }," % (s.genre, s.sub, G0.c_str(s.name), len(blob)))
        e = s.encode()
        assert len(e) <= 2048, (s.name, len(e))
        blob += e
    for cat, tab in K.CATS:
        for name, spec in tab:
            C.append("    { %d, %s, %d }," % (cat, G0.c_str(name), len(blob)))
            for k, v in kv(spec).items():
                e = G0.enc_val(round(v, 4))
                blob += bytes([7, F[k], e & 255, e >> 8])
            blob.append(0)
    T = ["/* AUTOMATISCH ERZEUGT von tools/gen_songs.py aus preset_songs.py und preset_sounds.py.",
         "   Nicht von Hand aendern. Format siehe core/gd_preset.c. */", '#include "gd_preset.h"',
         "#if !GD_PRESETS_MINI   /* FM-1 (FM1 Open): nur Kanal-Presets in gd_presets_mini.c, Songs kommen ueber das Bedienfeld */", "",
         head().rstrip(), "const int gd_num_presets = %d;" % len(L), "const gd_preset_entry gd_presets[] = {"] + L + ["};",
         "const int gd_num_chan_presets = %d;" % len(C), "const gd_chan_entry gd_chan_presets[] = {"] + C + ["};",
         "const unsigned gd_preset_blob_size = %d;" % len(blob), "const uint8_t gd_preset_blob[] = {"]
    T += ["    " + ",".join(map(str, blob[i:i + 24])) + "," for i in range(0, len(blob), 24)]
    T += ["};", "const unsigned gd_preset_blob_packed = 0;", "#endif"]
    (ROOT / "core" / "gd_presets_data.c").write_text("\n".join(T) + "\n", encoding="ascii")
    print("%d Songs, %d Kanal-Presets, %d Byte" % (len(L), len(C), len(blob)))


def levels(sl):
    """Einzelkanal-Lautheit messen und die Pegel auf TARGET (+ Versatz der Richtung) stellen"""
    with tempfile.TemporaryDirectory() as d:
        exe = d + "/lv"
        subprocess.check_call(["cc", "-w", "-O3", "-ffast-math", "-march=native", "-I" + str(ROOT / "core"), "-o", exe,
                               str(ROOT / "tools" / "preset_levels.c")] + [str(p) for p in (ROOT / "core").glob("*.c")] + ["-lm"])
        ps = [subprocess.Popen([exe, str(k), "2"], stdout=subprocess.PIPE, text=True) for k in (0, 1)]
        rows = [r.split() for p in ps for r in p.communicate()[0].strip().split("\n")]
    lev = {}
    for r in rows:
        s = sl[int(r[0])]
        out = {}
        for x in r[1:]:
            n, db = x.split("=")
            if n == "MIX":
                g = s.g.get(18, .5) * 10 ** ((MIX - float(db)) / 20)
                out["MAX"] = round(min(.8, max(.5, g)), 2)
                continue
            if float(db) < -60:
                print("%s: %s fast stumm (%s dB)" % (s.name, n, db))
                continue
            out[n] = s.p[n]["level"] * 10 ** ((REF + TARGET[n] + s.off.get(n, 0) - float(db)) / 20) * s.g.get(18, .5) / .5
        m = min(1.6, max(1.0, out["BD"]))   # reicht der Regler der Bassdrum nicht, wird der ganze Song leiser
        lev[s.name] = {n: v if n == "MAX" else round(min(1.0, max(.04, v / m)), 3) for n, v in out.items()}
    LEVELS.write_text(json.dumps(lev, indent=0, sort_keys=True) + "\n")


if __name__ == "__main__":
    write(songs())
    if "--levels" in sys.argv:
        for _ in range(3):
            levels(songs())
            write(songs())
