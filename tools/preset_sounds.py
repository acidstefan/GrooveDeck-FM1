"""Klangbibliothek: Kanal-Presets (Werksauswahl am Geraet) und Klaenge der Song-Presets.
Grundmodulation der Drums macht der PMOD (pmt 4 = Huelle je Schlag, 5 = Rauschen); der LFO bleibt frei.
Kurznamen siehe F in gen_songs.py. Werte 0..1 wie am Regler (pmd/mdep: 0.5 = aus)."""

# Grundwerte der Drums, die ein Kanal-Preset vorfindet (siehe pitch_lfo_to_pmod in core/gd_preset.c)
BASE = {0: "pitch=.158 pmt=4 pmd=.78 pms=.35", 1: "pitch=.352 pmt=5 pmd=.6 pms=.5",
        2: "pitch=.266 pmt=4 pmd=.66 pms=.45", 3: "pitch=.595 pmt=4 pmd=.5 pms=.35"}

BD = """
808 Long      | pitch=.14 pmd=.7 pms=.3 adec=.8
909 Punch     | adec=.55 tube=.25
Deep Sub      | pitch=.12 cut=.7 pmd=.58 pms=.3 adec=.7
Techno Hard   | pitch=.15 pmd=.85 pms=.25 od=.4 muf=8
Click Kick    | pitch=.2 pmd=.92 pms=.12 adec=.3
Soft House    | pitch=.165 cut=.7 pmd=.62 pms=.4 adec=.45
Distorted     | pitch=.15 pmd=.8 pms=.3 od=.7 muf=9
Gabber        | pitch=.17 pmd=.95 pms=.3 adec=.62 od=1 muf=8
Triangle Thump| src=2 pitch=.16 cut=.65 pmd=.7 pms=.3 adec=.4
Boom Bap      | pitch=.175 cut=.62 pmd=.64 pms=.28 adec=.42 od=.2 muf=5
Long Sweep    | pitch=.14 pmd=.92 pms=.62 adec=.62
Filtered Kick | pitch=.155 cut=.45 res=.35 egint=.7 egt=.25 pmd=.75 pms=.3
Rumble        | pitch=.115 pmd=.82 pms=.3 adec=.74 od=.3 muf=11 lowb=.35
Psy Kick      | pitch=.15 pmd=.97 pms=.2 adec=.4 tube=.2
Hardstyle     | src=2 pitch=.18 pmd=.9 pms=.42 adec=.6 od=.95 muf=9
Zap Kick      | src=2 pitch=.19 pmd=1 pms=.4 adec=.36
Lo-Fi Kick    | pitch=.17 cut=.5 pmd=.66 pms=.34 adec=.36 od=.35 muf=10
Dub Kick      | pitch=.13 cut=.55 pmd=.6 pms=.42 adec=.6 lowb=.25
"""
SD = """
Tight Snare   | pitch=.36 adec=.25
Fat 808 Snare | pitch=.33 pmd=.7 adec=.42
Crisp 909     | pitch=.37 ftype=1 cut=.25 pmd=.78 adec=.32
Rimshot       | pitch=.45 pmt=4 pmd=.62 pms=.12 adec=.12
Snappy Break  | pitch=.4 ftype=2 cut=.55 res=.3 pmd=.66 adec=.28
Lo-Fi Snare   | pitch=.3 cut=.5 pmd=.58 adec=.36 od=.2 muf=5
Gated Snare   | pitch=.35 pmd=.72 adec=.36 od=.35 lowb=.2
Dirty Snare   | pitch=.34 pmd=.8 adec=.38 od=.6 muf=3
Brush         | pitch=.5 cut=.72 pmd=.92 adec=.22
Electro Snare | pitch=.3 pmt=4 pmd=.8 pms=.3 adec=.34 od=.3
Trap Snare    | pitch=.42 ftype=1 cut=.4 pmd=.74 adec=.24 od=.25
Noise Burst   | pitch=.62 ftype=2 cut=.65 res=.25 pmd=1 adec=.36
"""
TM = """
Low Tom       | pitch=.22 adec=.55
Mid Tom       | pitch=.27 pmd=.64 adec=.48
High Tom      | pitch=.33 pmd=.62 adec=.4
Electro Tom   | pitch=.28 pmd=.85 pms=.55 adec=.42
Tribal Tom    | src=2 pitch=.25 cut=.7 pmd=.6 pms=.4 adec=.45
Syn Drum      | pitch=.3 pmd=.95 pms=.7 adec=.5
Log Drum      | src=2 pitch=.19 cut=.6 pmd=.6 pms=.2 adec=.5 od=.45 muf=9
Zap Down      | pitch=.36 pmd=1 pms=.5 adec=.4
Taiko         | pitch=.16 cut=.6 pmd=.64 pms=.3 adec=.62 od=.3 muf=10
"""
PC = """
Rim Click     | pitch=.6 pmd=.6 pms=.2 adec=.14
Conga         | src=1 pitch=.42 pmd=.56 pms=.25 adec=.32
Cowbell       | src=2 pitch=.52 ftype=2 cut=.6 res=.4 pmt=1 pmd=.55 pms=.78 adec=.3
Metal Hit     | pitch=.7 pmt=1 pmd=.95 pms=.9 adec=.25
Blip          | src=1 pitch=.75 pmd=.7 pms=.3 adec=.1
FM Zap        | src=1 pitch=.45 pmd=1 pms=.45 adec=.35
Wood Block    | pitch=.58 ftype=2 cut=.55 res=.45 adec=.12
Shaker Noise  | pitch=.8 ftype=1 cut=.5 pmt=5 pmd=.9 adec=.18
Bongo         | src=1 pitch=.5 pmd=.6 pms=.15 adec=.22
Clave         | src=1 pitch=.74 adec=.16
Glass         | src=1 pitch=.82 pmt=6 pmd=.62 pms=.86 adec=.42
Bubble        | src=1 pitch=.5 pmd=.3 pms=.4 adec=.24
Anvil         | src=2 pitch=.6 pmt=6 pmd=.85 pms=.84 adec=.4 od=.3
Static        | pitch=.7 ftype=2 cut=.72 res=.5 pmt=5 pmd=1 adec=.07
"""
CP = """
Classic Clap  | ftype=2 cut=.55 res=.25 adec=.4
Tight Clap    | ftype=2 cut=.6 res=.2 adec=.28
Big Room Clap | ftype=2 cut=.5 res=.3 adec=.55
Snap          | ftype=1 cut=.62 adec=.16
Dirty Clap    | ftype=2 cut=.55 adec=.38 od=.55 muf=3
Low Clap      | cut=.68 res=.3 adec=.36
Bright Clap   | ftype=1 cut=.5 res=.2 adec=.34
"""
CH = """
Closed Short  | ftype=1 cut=.55 adec=.08
Closed Tight  | ftype=1 cut=.65 adec=.12
Closed Metal  | pitch=.6 ftype=2 cut=.78 res=.5 adec=.26
Closed Soft   | cut=.8 adec=.18
Closed High   | pitch=.7 ftype=1 cut=.7 adec=.1
Closed Lo-Fi  | pitch=.42 cut=.62 adec=.14 od=.25
Closed Ping   | pitch=.36 ftype=2 cut=.72 res=.6 adec=.2
Shaker Hat    | pitch=.85 ftype=2 cut=.85 res=.1 adec=.24
Closed Dirty  | pitch=.32 ftype=1 cut=.38 adec=.2 od=.85
"""
OH = """
Open Long     | ftype=1 cut=.55 adec=.5
Open Short    | ftype=1 cut=.6 adec=.35
Open Metal    | ftype=2 cut=.8 res=.4 adec=.45
Open Soft     | cut=.8 adec=.44
Open Sweep    | ftype=1 cut=.3 egint=.8 egt=.4 adec=.55
Open Dirty    | ftype=1 cut=.5 adec=.42 od=.4
Open High     | pitch=.68 ftype=1 cut=.68 adec=.4
"""
CY = """
Crash Long    | ftype=1 cut=.45 adec=.9
Crash Short   | ftype=1 cut=.5 adec=.65
Ride Bell     | ftype=2 cut=.75 res=.35 adec=.6
Ride Soft     | cut=.8 adec=.62
Splash        | pitch=.62 ftype=1 cut=.55 adec=.45
Reverse Swell | ftype=1 cut=.3 egint=.85 egt=.6 adec=.8
Ride Ping     | pitch=.66 ftype=2 cut=.82 res=.55 adec=.5
Dark Ride     | pitch=.38 cut=.66 adec=.6
"""
BS = """
Sub           | o1=2 o2=2 o2p=0 obal=.35 cut=.4 res=.1 egint=.55 egt=.3 adec=.55
Sub 808       | pitch=.3 o1=2 o2=2 o2p=0 obal=.3 cut=.42 res=.05 egt=.3 adec=.8 od=.15
Rolling       | o2p=.2027 obal=.35 cut=.36 res=.3 egint=.72 egt=.14 adec=.4
Acid 303      | pitch=.22 o2=1 obal=0 cut=.26 res=.8 egint=.86 egt=.22 fmodel=1 ftrk=.15 accd=.38 accs=.7 od=.25 muf=1 mono=1
Acid Square   | pitch=.18 o1=1 o2=1 obal=0 cut=.3 res=.74 egint=.8 egt=.2 adec=.45 fmodel=1 ftrk=.1 accd=.4 accs=.55 swsp=0 od=.35 muf=1 mono=1
Acid Dirty    | pitch=.28 o2p=.2025 obal=0 cut=.22 res=.86 egint=.9 egt=.26 adec=.55 fmodel=2 ftrk=.2 ffm=.35 accd=.35 accs=.9 swsp=0 od=.65 muf=2 mono=1
Reese         | o2p=.2032 dist=1 cut=.4 res=.28 egint=.55 egt=.5 adec=.75 mtype=2 mdep=.62 mspd=.18 mdest=1 mloop=1
Pluck         | o1=1 obal=.25 cut=.46 res=.25 egint=.8 egt=.1 adec=.26
Growl         | o1=1 o2p=.4 omod=1 dist=1 cut=.55 res=.35 egint=.7 egt=.2 adec=.45
Disco         | o1=1 o2p=.4 obal=.35 cut=.52 res=.18 egint=.66 egt=.12 adec=.22
Synthwave     | o2p=.2035 cut=.44 res=.22 egint=.62 egt=.2 adec=.38
Dub           | o1=2 o2=2 o2p=0 obal=.4 cut=.34 res=.12 egt=.4 adec=.7 lowb=.2
Wobble        | o2=1 o2p=0 dist=1 cut=.36 res=.52 egt=.5 adec=.85 mtype=2 mdep=.86 mspd=6s mdest=1 mbar=3 mloop=1
EBM           | o2=1 o2p=0 obal=.4 cut=.5 res=.3 egint=.6 egt=.14 adec=.3 od=.4 muf=1
Minimal       | o1=2 o2=1 o2p=0 obal=.35 cut=.36 res=.4 egint=.7 egt=.12 adec=.28
Garage        | o2=1 o2p=.4 obal=.6 cut=.44 res=.28 egint=.66 egt=.16 adec=.4
Hoover        | o1=0 o2=1 o2p=.206 obal=.5 cut=.6 res=.2 adec=.7 dist=1 pmt=6 pmd=.51 pms=.75
Trance        | o2p=.4 obal=.5 cut=.46 res=.4 egint=.64 egt=.09 adec=.24
Electro       | pitch=.1 o2=1 o2p=0 obal=.4 cut=.42 res=.42 egint=.72 egt=.15 adec=.32
FM Bass       | o1=2 o2=2 o2p=.2 omod=3 obal=.45 cut=.6 res=.05 egint=.62 egt=.14 adec=.36
Rubber        | pitch=.16 o1=1 o2=2 o2p=0 obal=.5 cut=.3 res=.5 egint=.78 egt=.2 fmodel=2 adec=.46 mono=1
Sync Bass     | o1=0 o2=0 o2p=.34 omod=2 obal=.8 cut=.5 res=.3 egint=.7 egt=.16 adec=.32 od=.2
Hard Lead Bass| o1=1 o2=0 o2p=.2015 obal=.5 cut=.62 res=.25 fmodel=2 adec=.5 od=.7 muf=4
Psy Bass      | o1=0 o2=1 o2p=0 obal=.2 cut=.3 res=.34 egint=.8 egt=.1 fmodel=2 adec=.2
Moog Walk     | o1=0 o2=1 o2p=0 obal=.35 cut=.34 res=.3 egint=.64 egt=.24 fmodel=2 adec=.5 mono=1 pitch=.08
Log Bass      | o1=2 o2=1 o2p=0 obal=.2 cut=.46 res=.2 egint=.6 egt=.1 adec=.44 od=.45 muf=3 pitch=.12
Upright       | o1=2 o2=0 o2p=0 obal=.3 cut=.4 res=.12 egint=.66 egt=.12 adec=.44
Drone         | o1=0 o2=0 o2p=.2022 cut=.32 res=.35 fmodel=2 adec=.9 ampeg=0
"""
LD = """
Saw           | o2p=.203 cut=.68 res=.2 egint=.62 egt=.3 adec=.5
Supersaw      | o2p=.2045 cut=.78 res=.12 egint=.55 egt=.3 adec=.62
Square        | o1=1 o2=1 o2p=.2028 cut=.62 res=.22 egint=.6 egt=.25 adec=.45
Lead Pluck    | o1=1 obal=.4 cut=.5 res=.28 egint=.86 egt=.09 adec=.22
Pad           | o2p=.204 cut=.46 res=.18 egint=.58 egt=.7 adec=.9 ampeg=0 mtype=2 mdep=.6 mspd=.12 mdest=1 mloop=1
Bell          | o1=2 o2=2 o2p=.55 omod=1 obal=.6 cut=.85 res=.05 egt=.4 adec=.55
Stab          | o2=1 o2p=.3172 cut=.5 res=.3 egint=.78 egt=.1 adec=.2
Organ         | o1=2 o2=1 o2p=.4 obal=.4 cut=.66 res=.1 egt=.3 adec=.4 ampeg=0
Vibes         | o1=2 o2=2 o2p=.6 obal=.25 cut=.75 res=.05 egt=.2 adec=.5 pmt=6 pmd=.51 pms=.72 mtype=6 mdep=.65 mspd=.72 mdest=2 mloop=1
Glass Pad     | o1=2 o2=1 o2p=.4 obal=.25 cut=.6 res=.2 adec=.85 ampeg=0 mtype=6 mdep=.6 mspd=.2 mdest=1 mloop=1
Hoover Lead   | o1=0 o2=1 o2p=.207 cut=.7 res=.15 adec=.6 dist=1 pmt=6 pmd=.512 pms=.74 pitch=.12
Sync Lead     | o1=0 o2=0 o2p=.46 omod=2 obal=.85 cut=.72 res=.2 egint=.62 egt=.24 adec=.46
FM Bell       | o1=2 o2=2 o2p=.4 omod=3 obal=.45 cut=.85 egt=.3 adec=.5
Chip          | o1=1 o2=1 o2p=.4 obal=.3 cut=.9 adec=.3 pitch=.04
Brass         | o1=0 o2=0 o2p=.2025 cut=.48 res=.12 egint=.72 egt=.36 adec=.55 fmodel=2
Clav          | o1=1 o2=0 o2p=.4 obal=.3 cut=.56 res=.45 egint=.78 egt=.12 ftype=2 adec=.24
Dub Chord     | o1=0 o2=1 o2p=.2018 cut=.42 res=.34 egint=.74 egt=.16 fmodel=2 adec=.26
Flute         | o1=2 o2=2 o2p=.4 obal=.12 cut=.6 res=.1 adec=.6 ampeg=0 pmt=6 pmd=.508 pms=.72 pitch=.1
Strings       | o1=0 o2=0 o2p=.2032 cut=.58 res=.05 egint=.46 egt=.6 adec=.8 ampeg=0
Acid Lead     | pitch=.16 o1=0 obal=0 cut=.36 res=.78 egint=.84 egt=.2 fmodel=1 accs=.6 od=.4 muf=1 mono=1 adec=.5
Reed          | o1=1 o2=2 o2p=.2 obal=.4 omod=1 cut=.62 res=.2 adec=.4
Marimba       | o1=2 o2=2 o2p=.6 obal=.18 cut=.62 egint=.66 egt=.1 adec=.24
Rave Stab     | o1=0 o2=0 o2p=.309 obal=.5 cut=.7 res=.2 egint=.66 egt=.18 adec=.3 od=.2
Noise Lead    | o1=1 o2=1 o2p=.34 omod=1 cut=.6 res=.4 egint=.7 egt=.2 adec=.36 od=.5 muf=1
"""


def table(txt):
    out = []
    for ln in txt.strip().split("\n"):
        n, p = ln.split("|")
        out.append((n.strip(), p.strip()))
    return out


CATS = [(0, table(BD)), (1, table(SD)), (2, table(TM)), (3, table(PC)), (4, table(CP)), (5, table(CH)), (6, table(OH)),
        (7, table(CY)), (14, table(BS)), (15, table(LD))]
