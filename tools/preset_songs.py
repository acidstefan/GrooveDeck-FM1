"""Songs: je Unterstil einer, alle 64 Steps (4 Takte) mit LFO-Fahrten ueber 8 bis 64 Takte.

Pattern: 16, 32 oder 64 Zeichen, werden auf 64 Steps wiederholt.
Drums:   x = Step.   Noten: 0-9 Tonleiterstufe ueber dem Grundton des Takts, a-g dieselben eine Oktave tiefer,
         - verlaengert die vorige Note, . Pause.
Song:    Name | Tempo Grundton Tonleiter | Grundstufe je Takt Bass, Lead | Klaenge BD,SD,TM,PC,CP,CH,OH,CY,C2 |
         Bassdrum Snare/Clap Hats Percussion Akzent Fill | Bass: Klang,Linie,Oktave | Lead: Klang,Linie,Oktave,Spielart |
         Effekte 1-3 | Wege (Kanal + Effekt, r = Roll-Typ) | LFOs: Kanal Form+Takte Ziel Tiefe"""

KICK = {
 "four": "x...x...x...x...",
 "four+": "x...x...x...x...x...x...x...x...x...x...x...x...x...x...x...x.x.",
 "drive": "x...x...x...x..xx...x...x...x...",
 "skip": "x...x...x..xx...x...x...x...x..x",
 "stomp": "x..xx...x..xx...x..xx...x...x.x.",
 "pump": "x...x...x...x...x...x...x...x...x...x...x...x...x...x...x.x.x.xx",
 "rock": "x.....x...x.....x.....x..xx.....",
 "breakin": "x.....x...x.....x..x..x...x.....",
 "cyber": "x..x..x...x..x..x..x......x..x..",
 "detro": "x.....x..x......x.....x..x.x....",
 "robot": "x...x.....x...x.x...x.....x.x...",
 "dnb": "x.........x.....x.........x.....x.........x.....x..x......x.....",
 "neuro": "x..x......x.....x.....x...x.....",
 "jump": "x.x.......x.....x.x.......xx....",
 "tech": "x.........xx....x..x.......x....",
 "amen": "x.x.......xx....x.x.......xx....x.x.......x.......xx......x.....",
 "big": "x..x..x...x..x..x..x..x...x.x...",
 "nu": "x.....x..x..x...x.....x....x.x..",
 "funky": "x.x...x..xx.....x.x...x...x..x..",
 "chem": "x..x...x..x.....x..x...x..x.x...",
 "bap": "x......x..x.....x.x....x..x.....",
 "gfunk": "x.....x.x.......x..x....x.x.....",
 "lofi": "x.........x..x..x......x..x.....",
 "old": "x..x..x...x.....x..x..x...x...x.",
 "jazz": "x......x..x.....x.........xx....",
 "trap": "x.....x...x.....x..x......x..x..x.....x...x.....x.x....x..x.....",
 "drill": "x.....x....x....x..x......x....x",
 "cloud": "x.........x.....x.....x.........",
 "phonk": "x..x..x...x.x...x..x..x....xx...",
 "rage": "x..x....x.x...x.x..x....x..x..x.",
 "drop": "........x...............x.......",
 "stepper": "x...x...x...x...x...x...x...x.x.",
 "roots": "x.......x.....x.x.......x.......",
 "drift": "x...............x.........x.....",
 "slow": "x.......x.......x.......x..x....",
 "trip": "x......x..x.....x.....x...x.....",
 "half": "x...............x.........x.....x...............x.....x...x.....",
 "bro": "x.........x.....x......x........",
 "ridd": "x...........x...x.......x.......",
 "2step": "x.........x.....x.....x...x.....",
 "swing": "x.........x..x..x......x..x.....",
 "future": "x.......x.x.......x.......x.....",
 "pop": "x...x...x...x...x...x...x..xx...",
 "ballad": "x.......x.x.....x.......x.....x.",
 "indie": "x...x...x.x.x...x...x...x...x...",
 "march": "x...x.x.x...x...x...x.x.x.x.x...",
 "batida": "x..x..x...x.x...x..x..x..xx.x...",
 "tribal": "x...x...x..xx.x.x...x...x...x..x",
 "gabb": "x...x...x...x...x...x...x...x...x...x...x...x...x...x...x.x.xxxx",
}
SNARE = {
 "clap": {"CP": "....x.......x..."},
 "claps": {"CP": "....x.......x.......x.......x.x."},
 "both": {"CP": "....x.......x...", "SD": "....x.......x......xx.......x..x"},
 "snare": {"SD": "....x.......x..."},
 "ghost": {"SD": "....x..x.x..x.......x..x.x..x..x"},
 "amen": {"SD": "....x..x.x..x..x....x..x.x..x..x....x..x.x....x..x..x..x.x....x."},
 "half": {"SD": "........x......."},
 "halfc": {"SD": "........x.......", "CP": "........x...............x.....x."},
 "drill": {"SD": "......x.......x.......x.....x...", "CP": "......x.......x................."},
 "tech": {"CP": "....x.......x.x.....x.......x..x"},
 "one": {"CP": "............x..................."},
 "late": {"CP": "............x...............x..x"},
 "rim": {"SD": "...x..x...x..x.....x..x....x...."},
 "side": {"SD": "........x...............x..x...."},
 "roll": {"SD": "....x.......x.......x.......x...x...x...x...x...x.x.x.x.xxxxxxxx", "CP": "....x.......x..."},
 "backc": {"SD": "....x.......x.......x.....x.x...", "CP": "............x..................."},
 "elec": {"SD": "....x.......x.......x.......x...", "CP": "..............x...............xx"},
 "stut": {"SD": "....x.......x..x....x..x....x...", "CP": "....x..................x........"},
 "none": {},
 "ind": {"SD": "....x.......x.......x..x....x.xx", "CP": "....x...x...x..."},
}
HAT = {
 "off": {"OH": "..x...x...x...x."},
 "off8": {"OH": "..x...x...x...x.", "CH": "x.x.x.x.x.x.x.x."},
 "off16": {"OH": "..x...x...x...x.", "CH": "xx.xxx.xxx.xxx.x"},
 "drive": {"OH": "..x...x...x...x.", "CH": "xxxxxxxxxxxxxxxx", "CY": "x.x.x.x.x.x.x.x."},
 "ride": {"CY": "..x...x...x...x.", "CH": "x..xx..xx..xx..x"},
 "ride8": {"CY": "x.x.x.x.x.x.x.x.", "CH": "...x..x....x..x."},
 "16": {"CH": "xxxxxxxxxxxxxxxx", "OH": "..............x."},
 "8": {"CH": "x.x.x.x.x.x.x.x.", "OH": "..............................x."},
 "swing": {"CH": "x..xx..xx..xx.xx", "OH": "......x.......x...x...x.......x."},
 "shuf": {"CH": "x.xx..xxx.xx..x.", "OH": "......x.........x.....x.......x."},
 "gar": {"CH": "..xx..x.x.xx..xx", "OH": "..x...x...x...x...x...x....x..x."},
 "break": {"CH": "x.x.x.x.x.xxx.x.", "OH": "......x.............x...........", "CY": "x..............................."},
 "amen": {"CY": "x.x.x.x.x.x.x.x.", "CH": "...x.......x..x.", "OH": "..........................x....."},
 "trap": {"CH": "x.x.x.xxx.x.x.x.x.xxx.x.xxxxx.x.", "OH": "......................x........."},
 "trap3": {"CH": "x..x..x.x..x..x.x..x..x.xxxxx.x.", "OH": "..........x...................x."},
 "phonk": {"CH": "x.x.x.x.x.x.x.x.", "OH": "..x...........x...............x."},
 "sparse": {"CH": "..x...x...x...xx", "OH": "..........x....................."},
 "min": {"CH": "..x..x....x..x....x..x...xx..x..", "OH": "..............x................."},
 "dub": {"CH": "..x...x...x...x.", "OH": "......x...............x........x"},
 "roots": {"CH": "x.x.x.x.x.x.xx.x", "OH": "..............x."},
 "disco": {"OH": "..x...x...x...x.", "CH": "xx.xxx.xxx.xxx.x", "CY": "x..............................."},
 "elec": {"CH": "x.xxx.x.x.xxx.x.", "OH": "..........x...............x...x."},
 "elec16": {"CH": "xxxxxxxxxxxxxxxx", "OH": "..x.......x.....", "C2": "....x.......x..."},
 "glit": {"CH": "x..xx.x..xx.x.xx.x.xx..xx..x.xx.", "OH": ".....x.................x........"},
 "afro": {"CH": "x.xxx.xxx.xxx.xx", "OH": "..x...x...x...x...x...x...x..x.."},
 "psy": {"CH": "x.xxx.xxx.xxx.xx", "OH": "..x...x...x...x."},
 "gabb": {"OH": "..x...x...x...x.", "CY": "x...x...x...x..."},
 "pads": {"C2": "x...............................", "CH": "....x..x....x....x..x.......x..."},
 "none": {"CY": "x..............................."},
}
PERC = {
 "-": {},
 "ware": {"PC": "...x.......x..x....x.......x..x."},
 "stabp": {"PC": "x..x..x...x..x..", "TM": "..............................xx"},
 "poly3": {"PC": "x..x..x..x..x..x..x..x..x..x..x."},
 "poly5": {"PC": "x....x....x....x....x....x....x."},
 "tomrun": {"TM": "..........x..x............x..xx."},
 "tomroll": {"TM": "................................................x..x..x.x.x.xxxx", "PC": "..x.......x....."},
 "conga": {"PC": "..x..xx...x..xx...x..xx...x.xx.x", "TM": "...x......x........x......x...x."},
 "bongo": {"PC": "x.xx.xx.x.xx.xx.x.xx.xx.x.xxxxx.", "TM": "......x.......x."},
 "cowb": {"PC": "x..x..x...x.x...x..x..x...x.x.x."},
 "clave": {"PC": "x..x..x...x.x..."},
 "rumba": {"PC": "x..x...x..x.x...", "TM": "....x..x....x.xx"},
 "samba": {"PC": "x.xx.x.xx.xx.x.x", "TM": "x...x.x.x...x.xx"},
 "rim16": {"PC": ".x..x..x.x..x..x"},
 "off": {"PC": "......x.......x.......x...x...x."},
 "sprk": {"PC": ".......x...x...........x.x......"},
 "sprk2": {"PC": "...............x......x.......x.", "TM": "............................x..x"},
 "synd": {"TM": "......x...x.........x.x...x....x"},
 "log": {"TM": "x..x...x..x..x....x..x.x..x...x."},
 "log2": {"TM": "...x..x...x.xx.....x..x..xx.x..x", "PC": "x.xxx.xxx.xxx.xx"},
 "skank": {"PC": "...x..x........x...x..x....x...."},
 "glit": {"PC": ".xx....x.x....xx..x..xx....x.x..", "TM": ".........x.................x...."},
 "ind": {"PC": "x..x..x.x..x..x.", "TM": "....x.......x.x."},
 "anvil": {"PC": "....x.......x.......x.....x.x..."},
 "taiko": {"TM": "x.....x...x.....x..x..x...x.x.xx"},
 "wind": {"PC": "...x................x..........."},
 "tribe": {"TM": "x.x..x.xx.x..x.xx.x..x.xx.x.xxxx", "PC": "..x...x...x..x.."},
}
ACC = {"q": "x...x...x...x...", "off": "..x...x...x...x.", "back": "....x.......x...", "3": "x..x..x..x..x...", "16": "x.......x..x....",
       "sync": "x..x..x...x..x..", "acid": "..x...x...x..xx...x...x...x.x.x.", "h": "x.......x......."}
# Fill im letzten Takt (Steps 49-64): ersetzt die genannten Kanaele
FILL = {"-": {}, "snr": {"SD": "....x.......xxxx"}, "snr2": {"SD": "....x..x.x.xxxxx"}, "tom": {"TM": "........x.xx.xxx"},
        "tom3": {"TM": "x..x..x..x..x.xx"}, "clp": {"CP": "....x.......x.xx"}, "cut": {"BD": "x...x...........", "TM": "..........xxx.x."},
        "hat": {"OH": "..x...x...x.x.x."}, "perc": {"PC": "x.xx.xx.x.xxxxxx"}, "drop": {"BD": "x...x...x.......", "SD": "....x...xxxxxxxx"},
        "roll": {"SD": "x.x.x.x.xxxxxxxx"}, "ride": {"CY": "x.x.x.x.x.x.xxxx"}, "brk": {"BD": "x..x..x.........", "SD": "....x...x.xx.x.x"}}

# --------------------------------------------------------------------------- Noten
LINE = {
 "off": "..0...0...0...0...0...0...0..07.",
 "offup": "..0...0...0...7...0...0...7...4.",
 "off2": "..0..00...0..00...0..00...0..04.",
 "roll": ".000.000.000.000.000.000.000.007",
 "rollb": ".0a0.0a0.0a0.0a0.0a0.0a0.0a0.047",
 "gallop": "0.000.000.000.000.000.000.007.04",
 "pump8": "0.0.0.0.0.0.0.0.0.0.0.0.0.0.4.7.",
 "oct": "0.7.0.7.0.7.0.7.0.7.0.7.0.7.4.9.",
 "oct16": "0077007700770077007700770077b0c0",
 "acid1": "00700.30.0400g0000700.3-.04-0g74",
 "acid2": "0.0370.0.70.0-3.0.0370.0470-3.g.",
 "acid3": "0--7..0.3-0..70.0--7..0.4-6..7g.",
 "acid4": "0700.0730.0b70.00700.0730.5470-.",
 "acid5": "00-0.77-0.0300-.00-0.77-0.6430-.",
 "sixt": "0000000000000000000000000000ggff",
 "ebm": "00.000.000.000.000.000.000.0a07.",
 "ebm2": "0.00a.000.00a.000.00a.000.0037g.",
 "sub1": "0-----..0-......0-----....0-4-..",
 "sub2": "0---------------0-------..4-7---",
 "sub3": "0......0..0-....0......0..4-3-..",
 "long": "0---------------",
 "long2": "0-------------..0-------3---g---",
 "walk": "0.2.4.5.7.5.4.2.0.2.4.6.7.4.2.g.",
 "walk2": "0...4..67.4.3.2.0..04..67...4.g.",
 "disco": "0.0.7.0.0.4.7.6.0.0.7.0.4.5.6.7.",
 "disco2": "0..07.0.0..07.450..07.0.4..45.67",
 "funk": "0..0..7.0.6-7...0..0..7..4.3.g0.",
 "funk2": "0.07..0..07.4.3.0.07..0.0g.0.4.6",
 "slap": "0...0.7..0.4..7.0...0.7.6.4.3.g.",
 "house": "0..0..0...4..6..0..0..0...7.4.g.",
 "house2": "..0..0.4..0..7....0..0.4..6.4.3.",
 "deep": "0..0...0..3...g.0..0...0..4...3.",
 "garage": "0.......0.3.....0..4....7-4.3.g.",
 "2step": "0..-..7...0.3-..0..-..4...6-4-..",
 "reese": "0-----------3-g-0-----------7-6-",
 "neuro": "0..0.0-..0..3-0.0..0.0-..0.76-4.",
 "jungle": "0-----..0-..4-..0-----..7---4-3-",
 "trap": "0-----0---..0---0-----..3---g---",
 "drill": "0-----7-----4---0---..3-----g---",
 "phonk": "0..0..0...0.0...0..0..3...3.g.g.",
 "dub1": "0-..0...4-..3...0-..0...g-..f-..",
 "dub2": "....0-0-..4-7-......0-0-..3-g-0-",
 "roots": "0-..0-0.4-..7...0-..0-0.3-2-g-..",
 "step": "0-0...0-4...3...0-0...0-7...6-4.",
 "drift": "0---------------....4-------3---",
 "bap": "0......0..3-....0-.....0..g-0-..",
 "gfunk": "0-..0.7-..6-7.4-0-..0.7-..4-3-g-",
 "jazz": "0--.2--.4--.5-6-7--.5--.4--.3-2-",
 "wob": "0-------0-------0-------3---g---",
 "wob2": "0---0-0---7-0---0---0-0---6-4-3-",
 "ridd": "0-..0-..0-..0-..0-..0-..3-..g-..",
 "elec": "0..00.7..0.0..7.0..00.7..3.g.0..",
 "elec2": "0.0..07.0..0.3.70.0..07.0..4.6.7",
 "elec3": "0...0..70.0...3.0...0..70.4.3.g.",
 "log": "0..0...0..3..4....0..0.7..4...g.",
 "bati": "0..0..7...0.4...0..0..7..34.g...",
 "tresi": "0..0..0.0..0..0.0..0..0.3..3..g.",
 "min": "0.......0..3......0....0......7.",
 "min2": "...0..0......0.....0..0...g..0..",
 "psy": ".000.000.000.000",
 "psy2": ".00..000.00..000.00..000.00.0034",
 "psy3": ".0a0.000.0a0.000.0a0.000.070.043",
 "hard": "..0...0...0...0...0...0.0.0.4.3.",
 "hoov": "0-----0-----0---0-----3-----g---",
 "pop": "0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.4.",
 "pop2": "0..0..0.0...4...0..0..0.0...7.4.",
 "synw": "0.0.0.0.0.0.7.7.0.0.0.0.0.0.4.4.",
 "synw2": "0077007700770077",
 # Akkorde und Melodien
 "stab1": "..0....0..0...0-..0....0..0...0-",
 "stab2": "0..0..0...0..0..0..0..0...0.....",
 "stab3": "...0...0...0...0...0...0...0..00",
 "stab4": "......0...............0..0......",
 "stab5": "0.......0..0........0.....0..0..",
 "offst": "..0...0...0...0.",
 "piano": "0..0..0.0..0..0.0..0..0.0..0.0..",
 "piano2": "0--.0--.0-..0--.0--.0--.0-0-0--.",
 "house1": "0..0...0..0.....0..0...0.....0..",
 "deep1": "...0-.....0-.......0-.....0---..",
 "deep2": "0-.....0-.......0-.....0-...0-..",
 "pad": "0---------------",
 "pad2": "0-------0-------",
 "skank": "....0.......0.......0.......0.0.",
 "skank2": "..0...0...0...0...0...0...0..0..",
 "dubch": "......0.........................",
 "dubch2": "..0..0..............0...........",
 "gate": "0.00.0.00.00.0.0",
 "gate2": "00.00.00.00.0.0.",
 "hold": "0---------------0---------------",
 "mel1": "7-..4-..3...2-3-4-------....2-3-",
 "mel2": "4---..3-2---0---....2-3-4---7---",
 "mel3": "0.2.4.7.6.4.2.4.3.2.0.g.0-------",
 "mel4": "7.6.7.9.7.6.4...7.6.7.4.3.2.0...",
 "mel5": "4..4..7-..6-4...3..3..4-..2-0...",
 "mel6": "0---4---7---6-4-5---4---2---3-2-",
 "mel7": "..7.9.7...4.7.....7.9.b...6.4...",
 "goa": "0470247036702470047024709670h470",
 "goa2": "0.7.6.7.3.7.4.7.0.7.6.7.9.7.6.4.",
 "acidl": "7..7.4.7..6.7-4.7..7.9.7..6.4-3.",
 "chip": "0247024702470247025702573467346a",
 "arpg": "0-4-7-4-2-4-7-9-",
 "riff1": "0..0..3.0..0..2.0..0..3.4.3.2.g.",
 "riff2": "7.77.7.67.77.7.47.77.7.69.7.6.4.",
 "riff3": "0.0.3...0.0.4.3.0.0.3...6.4.3.2.",
 "hoov1": "0--0--0-3---....0--0--0-g---....",
 "bell1": "....7.......9...........4...6...",
 "bell2": "7.....4.....9...7.....6.....4...",
 "bell3": "7..4..7..4..9...7..4..6..4..2...",
 "call": "0.0.....3-2-....0.0.....4-3-2-..",
 "brass": "0..0....0..0..0.0..0....0.0.....",
 "future": "0--.0-.0--.0--.00--.0-.0--.0.0..",
 "flute": "4-----7-------6-4-----2---------",
 "vib1": "4...7.6...4.....2...4.3.........",
 "vib2": "..4..6.7....9.7...4..6.4....2...",
 "g808": "7-------9-------7-----6-4-------",
 "marim": "0.4.7.4.9.4.7.4.0.4.7.4.6.4.3.2.",
 "monta": "0.0.4.0..4.0.6.40.0.4.0..4.3.2.0",
 "poly": "0..4..7..3..0..4..7..3..0..4..7.",
 "trill": "....................4.5.4.......",
}

G = {  # Richtung: Goodizer-Stil, Anteil, Ducking Bass/Lead, Roehre, Gate, Pegelversatz in dB
 0: "good=1 amt=.35 dbs=.5 dld=.7 tube=.25 gate=.5 CY=-1", 1: "good=2 amt=.35 dbs=.35 dld=.6 tube=.2 gate=.55 LD=1",
 2: "good=2 amt=.3 dbs=.35 dld=.6 tube=.25 gate=.6 BD=-1 LD=1", 3: "good=1 amt=.35 dbs=.2 dld=.7 tube=.35 gate=.45 BS=2 LD=-1",
 4: "good=4 amt=.4 dbs=.4 dld=.8 tube=.15 gate=.5 LD=2", 5: "good=1 amt=.4 dbs=.2 dld=.2 tube=.2 gate=.6 BS=1 SD=1",
 6: "good=1 amt=.4 dbs=.2 dld=.2 tube=.35 gate=.5 SD=1", 7: "good=2 amt=.3 dbs=.2 dld=.2 tube=.35 gate=.6 CH=-1",
 8: "good=1 amt=.35 dbs=.3 dld=.3 tube=.25 gate=.6 BS=2 CH=1", 9: "good=3 amt=.3 dbs=.2 dld=.3 tube=.2 gate=.45",
 10: "good=2 amt=.3 dbs=.1 dld=.2 tube=.3 gate=.6 BS=2 BD=-1", 11: "good=4 amt=.3 dbs=.2 dld=.3 tube=.2 gate=.8 BD=-4 SD=-4 CP=-4 CH=-3 OH=-3 PC=-2 LD=3",
 12: "good=2 amt=.35 dbs=.3 dld=.4 tube=.25 gate=.55 LD=1", 13: "good=4 amt=.4 dbs=.4 dld=.5 tube=.2 gate=.55 LD=2 SD=1",
 14: "good=1 amt=.45 dbs=.3 dld=.3 tube=.3 gate=.6 BS=2 SD=1", 15: "good=3 amt=.4 dbs=.4 dld=.6 tube=.15 gate=.55 LD=2",
 16: "good=1 amt=.4 dbs=.3 dld=.4 tube=.4 gate=.45 SD=1", 17: "good=2 amt=.35 dbs=.3 dld=.4 tube=.2 gate=.55 BS=1",
 18: "good=0 amt=.3 dbs=.3 dld=.5 tube=.15 gate=.4 CP=-2", 19: "good=1 amt=.45 dbs=.6 dld=.9 tube=.4 gate=.5 BD=1 LD=1",
 20: "good=2 amt=.35 dbs=.3 dld=.5 tube=.2 gate=.55 PC=2 TM=2", 21: "good=1 amt=.35 dbs=.6 dld=.7 tube=.2 gate=.4 BS=1",
}

SONGS = """
@0
Halle 9 | 134 A min | 0000 0000 | Rumble,Tight,Low,Metal,Big,Closed Tight,Open Short,Dark,Crash L | four+ clap off16 ware acid tom | Rolling,roll,0 | Dub Chord,stab4,0,ch:Min7:4 | rev .75 .3;sync .5 .55;lpf .8 .3 | LD2 CP1 PC1 | LD tri64 cut .22;OH sqr32 gate-;CP sqr16 gate-;PC tri16 f1b .3;CH s&h1/8 pan .5;BS tri32 cut .12
Gluehstrumpf | 140 F min | 0050 0052 | Techno,Crisp,High,FM Zap,Classic,Closed High,Open Long,Ride Bell,Crash S | drive both drive stabp q drop | Hard Lead,off2,0 | Rave Stab,stab2,0,ch:Moll:3 | rev .5 .3;short .75 .4;pha .3 .5 | LD1 CP1 PC2 | LD saw32 cut .25;CY sqr32 gate-;PC sqr16 gate;SD sqr-64 gate-;BS tri64 cut .2
Kreiselkompass | 130 D phr | 0000 0000 | Deep,Rim,Mid,Glass,Snap,Closed Soft,Open Soft,Ride Soft,Splash | four late min poly5 3 perc | Minimal,min2,0 | Bell,hold,1,arp:Random:16:2:Quartal:3 | mod .6 .5;rev .85 .35;hpf .2 .2 | LD1 PC2 | PC tri32 f1a .5;LD tri64 cut .3;CH tri16 pan .7;CP sqr32 gate-;OH sqr16 gate-;TM saw64 f2b .3
Walzwerk | 138 E phr | 0010 0010 | Distorted,Noise,Taiko,Anvil,Dirty,Closed Dirty,Open Dirty,Crash S,Dark | stomp ind 16 anvil 16 snr2 | EBM,sixt,0 | Noise Lead,riff1,0,mono | dist .35 .5;rev .6 .3;ring .25 .3 | PC2 SD2 LD3 | BS tri32 cut .25;LD sqr32 gate-;PC tri16 f3a .6;CH sqr16 gate-;SD tri64 f2b .3
Autostadt | 128 G dor | 0033 0033 | 909,Crisp,High,Cowbell,Tight,Closed Short,Open Metal,Ride Ping,Splash | four claps ride rim16 sync clp | Rubber,house2,0 | Strings,deep2,0,ch:Min9:5 | pha .15 .4;rev .7 .35;sync .55 .4 | LD1 CP2 PC3 | LD tri32 cut .2;CY sqr16 gate-;PC sqr32 gate-;BS tri64 cut .18;CP tri64 f1b .4
@1
Suedseite | 122 C min | 0000 0000 | Soft,Tight,Mid,Wood,Classic,Closed Tight,Open Short,Ride Soft,Crash S | four clap off8 cowb off clp | Rubber,house,0 | Organ,house1,0,ch:Moll:3 | rev .4 .25;cho .3 .5;eq .5 .6 | LD2 CP1 | LD tri64 cut .22;PC sqr32 gate-;OH sqr16 gate;BS tri32 cut .15
Sonntagschor | 124 F maj | 0534 0534 | Triangle,Snappy,High,Shaker,Big,Closed Short,Open Long,Splash,Crash L | four claps disco conga back clp | Upright,house2,0 | Saw,piano,0,ch:auto7:4 | cho .2 .4;rev .6 .35;comp .4 .3 | LD2 CP2 | LD tri32 cut .2;PC sqr16 gate-;CY tri64 f2b .3;TM sqr32 gate-
Boulevard | 124 B min | 0053 0053 | Filtered,Dirty,Mid,Clave,Dirty,Closed High,Open High,Crash S,Splash | four both off16 - q hat | Disco,disco2,0 | Rave Stab,gate2,0,ch:Min7:4 | lpf .55 .35;pha .25 .5;rev .4 .2 | LD1 BS1 CP3 | CH tri16 f1a .45;LD tri64 cut .15;OH sqr32 gate-;CP sqr16 gate-;SD sqr64 gate-
Werkbank | 126 G min | 0000 0000 | Click,Rim,Zap,Bongo,Tight,Shaker,Open Metal,Ride Bell,Splash | skip tech shuf bongo 3 perc | FM Bass,off2,0 | Clav,stab4,0,ch:Quartal:3 | grain .4 .45;rev .35 .25;talk .3 .4 | PC1 LD3 CP2 | BS s&h1/4 cut .16;PC sqr16 gate-;LD tri32 cut .25;OH sqr32 gate-;CP tri64 f1b .4
Hosenbund | 118 E dor | 0030 0030 | Boom,Lo-Fi,High,Cowbell,Snap,Closed Metal,Open Soft,Ride Ping,Crash S | four+ backc swing cowb sync tom | Moog,funk2,0 | Brass,brass,0,ch:Dom9:4 | comp .45 .35;short .8 .3;rev .45 .25 | LD3 SD3 PC2 | BS tri16 cut .2;PC sqr32 gate-;LD tri64 cut .15;CP sqr16 gate-
@2
Nachtbus | 120 A min | 0053 0053 | Deep,Brush,Low,Rim,Low,Closed Soft,Open Soft,Ride Soft,Dark | four clap min off off - | Dub,deep,0 | Vibes,deep1,0,ch:Min9:4 | rev .8 .35;sync .6 .45;lpf .85 .1 | LD2 CP1 PC2 | LD tri64 cut .3;PC tri32 pan .6;OH sqr32 gate-;BS tri32 cut .1
Kellerbar | 121 D dor | 0000 0000 | Lo-Fi,Lo-Fi,Tribal,Bubble,Dirty,Closed Lo-Fi,Open Dirty,Dark,Ride Soft | four+ late swing conga 3 tom | Sub,sub3,0 | Dub Chord,stab1,0,ch:Min7:4 | deci .75 .3;rev .5 .3;short .6 .4 | LD2 PC3 CP2 CH1 | LD saw32 cut .22;PC sqr16 gate-;CH tri64 f1b .3;OH sqr32 gate-
Hotelhalle | 118 Eb maj | 0541 0541 | Soft,Brush,High,Clave,Snap,Shaker,Open High,Ride Bell,Splash | four one off8 clave off - | Upright,walk2,0 | Organ,deep2,0,ch:auto7:4 | cho .15 .5;rev .6 .4;eq .5 .5 | LD1 PC2 CP2 | LD tri32 cut .15;PC sqr32 gate-;CP sqr16 gate-;CH tri16 pan .4
Handschlag | 122 G min | 0350 0350 | 909,Snappy,Mid,Shaker,Classic,Closed Tight,Open Long,Ride Ping,Crash S | four both gar conga back clp | Moog,walk,0 | Strings,house1,0,ch:Min7:4 | rev .55 .35;pha .1 .35;comp .5 .4 | LD1 SD1 PC2 | LD tri64 cut .2;TM sqr32 gate-;PC sqr16 gate-;BS tri32 cut .15;SD sqr64 gate-
Nebelkammer | 119 C min | 0000 0000 | Dub,Rim,Low,Static,Low,Closed Short,Open Short,Dark,Splash | four none dub wind h perc | Sub 808,sub2,0 | Glass Pad,dubch2,0,ch:Min9:5 | sync .55 .7;rev .9 .4;pha .08 .5 | LD1 PC2 CH3 | LD tri32 cut .25;OH sqr16 gate-;PC tri64 f1b .25;BS tri64 cut .12;TM tri16 f2b .3
@3
Silberkasten | 128 A min | 0000 0000 | Filtered,Crisp,High,Rim,Classic,Closed Tight,Open Short,Crash S,Ride Bell | four clap off - acid snr | Acid 303,acid1,0 | Bell,trill,1,mono | dist .3 .5;sync .4 .5;rev .4 .2 | BS1 CP3 LD2 | BS tri32 cut .35;OH sqr16 gate-;CP sqr32 gate-;LD tri64 f2b .3
Froschkoenig | 132 F phr | 0000 0000 | Click,Electro,Zap,Bubble,Snap,Closed High,Open Metal,Splash,Crash S | four+ late off16 poly3 acid perc | Rubber,acid2,0 | Acid Lead,acidl,0,mono | talk .25 .6;short .7 .5;rev .3 .2 | BS1 LD2 PC2 | BS s&h1/8 cut .25;LD tri64 cut .3;PC sqr32 gate-;CH tri16 pan .6;OH sqr32 gate-
Rutschbahn | 130 D min | 0030 0030 | Techno,Gated,Electro,Blip,Tight,Closed Short,Open Long,Ride Soft,Crash L | drive tech ride sprk 3 tom | Acid 303,acid3,0 | Square,hold,0,arp:Up:16:2:Power:3 | pha .12 .7;sync .5 .45;rev .45 .2 | BS1 LD2 CP3 | BS tri64 cut .38;CY sqr32 gate-;PC sqr16 gate;LD sqr-32 gate-;TM tri32 f1b .4
Kantholz | 126 G min | 0000 0000 | 808,Fat,Low,Wood,Low,Closed Metal,Open Soft,Dark,Splash | rock elec elec rim16 sync brk | Acid Square,acid4,0 | Chip,bell2,1,mono | mod .3 .5;rev .55 .3;deci .8 .35 | BS1 LD2 PC3 | BS saw32 cut .35;LD tri32 pan .7;PC sqr16 gate-;OH sqr32 gate-;SD tri64 f1a .5
Saeurebad | 142 E min | 0050 0050 | Distorted,Noise,Taiko,Metal,Dirty,Closed Dirty,Open Dirty,Ride Bell,Crash L | pump roll drive ware 16 snr2 | Acid Dirty,acid5,0 | Rave Stab,stab5,0,ch:RaveStack:4 | dist .5 .45;rev .5 .3;pha .2 .6 | BS1 LD2 SD2 CP3 | BS tri16 cut .35;LD tri64 cut .25;CY sqr32 gate-;PC sqr16 gate-;CP tri32 f3b .4
@4
Gipfelkreuz | 138 A min | 0526 0526 | 909,Crisp,High,Shaker,Big,Closed High,Open Long,Ride Bell,Crash L | four+ clap off16 - q roll | Trance,roll,0 | Supersaw,hold,0,arp:TranceGate:16:1:Moll:3 | rev .75 .35;sync .55 .45;hpf .1 .1 | LD2 CP1 | LD tri64 cut .22;CP sqr32 gate-;OH sqr16 gate;BS tri32 cut .1;CH saw32 f1b .35
Hohlspiegel | 144 F phrd | 0000 0001 | Psy,Tight,Zap,FM Zap,Tight,Closed Short,Open High,Splash,Crash S | four claps psy sprk q perc | Psy Bass,psy,0 | Acid Lead,riff2,0,mono | eq .6 .6;sync .3 .5;rev .45 .25 | LD2 PC2 CP3 | LD tri32 cut .35;PC sqr16 gate-;OH sqr32 gate-;BS tri64 cut .15
Fernlicht | 130 D min | 0033 0032 | Deep,Brush,Mid,Clave,Snap,Closed Soft,Open Soft,Ride Soft,Splash | four one off8 poly5 off tom | Synthwave,offup,0 | Lead Pluck,hold,0,arp:UpDown:16:2:Add9:4 | eq .55 .6;rev .8 .35;cho .1 .4 | LD1 PC1 CP2 | LD tri64 cut .35;PC sqr32 gate-;CH tri16 pan .5;OH sqr16 gate-;BS tri32 cut .12
Zwiebelturm | 146 E phrd | 0000 0000 | Click,Gated,Tribal,Bubble,Classic,Closed Metal,Open Metal,Ride Ping,Splash | four tech drive tribe 3 tom3 | Rolling,gallop,0 | Sync Lead,goa,0,mono | mod .4 .6;pha .3 .6;rev .6 .25 | LD1 TM3 | LD tri32 cut .3;PC sqr16 gate-;TM sqr32 gate-;CY sqr64 gate-;BS s&h1/4 cut .12
Kinderzimmer | 132 F maj | 0534 0534 | Soft,Snappy,High,Glass,Big,Shaker,Open Short,Crash S,Splash | four clap 8 - h clp | Moog,oct,0 | FM Bell,mel6,1,mono | rev .85 .4;sync .6 .5;pha .2 .5 | LD2 CP1 PC1 | LD tri64 f2b .3;OH sqr32 gate-;CP sqr16 gate-;BS tri32 cut .18;CH tri32 pan .5
@5
Flussbett | 174 D min | 0352 0352 | 909,Snappy,High,Shaker,Tight,Closed Tight,Open Soft,Ride Soft,Splash | dnb snare ride8 rim16 back snr | Sub,jungle,0 | Glass Pad,pad,0,ch:Min9:4 | rev .75 .35;comp .5 .35;cho .1 .4 | LD1 SD1 PC2 | LD tri32 cut .2;PC sqr32 gate-;CY sqr16 gate;BS tri64 cut .12
Nervenbahn | 174 F phr | 0000 0000 | Techno,Dirty,Zap,Static,Snap,Closed Dirty,Open Metal,Ride Ping,Crash S | neuro snare break glit 16 brk | Reese,neuro,0 | Noise Lead,bell1,0,mono | pha .3 .7;dist .4 .5;rev .35 .25 | BS1 LD3 PC2 | BS tri1/2 cut .3;LD tri64 pan .7;PC sqr16 gate-;CH tri32 f1a .4;TM tri64 f2a .3
Huepfburg | 175 G min | 0000 0000 | Boom,Crisp,High,Cowbell,Classic,Closed Short,Open Short,Crash S,Splash | jump backc 8 cowb back snr2 | Growl,wob2,0 | Brass,call,0,ch:Power:3 | talk .4 .6;rev .4 .25;short .6 .35 | BS1 LD2 PC3 | BS tri1/4 cut .35;LD sqr16 gate-;PC sqr32 gate-;OH tri32 f1a .5
Urwald | 168 A dor | 0030 0030 | 808,Lo-Fi,Tribal,Conga,Low,Closed Lo-Fi,Open Dirty,Dark,Crash L | amen amen amen conga back brk | Sub 808,sub1,0 | Strings,pad2,0,ch:Min7:4 | rev .6 .3;sync .3 .45;deci .8 .25 | SD3 LD1 PC2 | LD tri64 cut .25;PC sqr16 gate-;TM sqr32 gate-;SD tri32 f3a .3;BS tri32 cut .1
Rohrpost | 172 E min | 0010 0010 | Click,Gated,Electro,Metal,Dirty,Closed Metal,Open Long,Dark,Crash S | tech ghost elec ware 3 snr | Hoover,reese,0 | Reed,stab4,0,ch:Dim:3 | dist .35 .5;rev .55 .3;ring .15 .35 | BS1 PC2 LD3 | BS tri32 cut .3;PC tri16 f3a .5;LD sqr32 gate-;OH sqr16 gate-
@6
Lastkran | 126 E mix | 0000 0000 | Boom,Dirty,Taiko,Cowbell,Dirty,Closed Lo-Fi,Open Dirty,Crash L,Ride Bell | big snare break cowb back brk | Hard Lead,funk,0 | Clav,riff3,0,mono | dist .3 .55; hpf .25 .15;rev .4 .25 | BS1 LD2 SD3 | BS tri16 cut .3;LD sqr32 gate-;PC sqr16 gate-;SD tri64 f1a .3
Datenleck | 132 F min | 0000 0000 | Click,Electro,Zap,Blip,Snap,Closed High,Open High,Splash,Crash S | nu stut elec glit sync snr2 | Sync Bass,elec2,0 | FM Bell,hold,0,arp:Random:16:2:Sus2:3 | grain .5 .5;deci .8 .35;rev .35 .25 | PC1 LD1 SD3 | BS s&h1/8 cut .3;PC sqr16 gate-;LD tri64 pan .7;CH tri32 f1a .5;OH sqr32 gate-
Turnbeutel | 116 D dor | 0030 0030 | Lo-Fi,Snappy,High,Bongo,Classic,Closed Tight,Open Soft,Ride Ping,Splash | funky ghost 8 bongo sync tom | Moog,slap,0 | Organ,brass,0,ch:Dom7:4 | talk .15 .5;rev .35 .25;short .5 .3 | LD1 SD2 | LD tri16 f1a .5;PC sqr32 gate-;BS tri32 cut .28;TM sqr16 gate-
Reaktorblock | 124 G min | 0050 0050 | Gabber,Fat,Low,Anvil,Big,Closed Dirty,Open Sweep,Dark,Crash L | chem both 16 stabp q drop | Acid Dirty,sixt,0 | Supersaw,hoov1,0,ch:Power:3 | pha .35 .7;dist .4 .45;rev .5 .3 | BS1 LD1 CP3 | BS saw32 cut .35;LD sqr32 gate-;PC sqr16 gate-;CP sqr64 gate-;OH tri16 f1a .4
Pappkarton | 128 C min | 0000 0033 | 808,Electro,Syn,Rim,Tight,Closed Ping,Open Short,Crash S,Splash | breakin elec elec16 synd 3 tom | Electro,elec,0 | Chip,chip,0,mono | sync .25 .5;pha .2 .5;rev .4 .3 | LD1 CP3 TM3 | LD tri64 cut .35;TM sqr32 gate-;C2 sqr16 gate-;BS tri32 cut .2;CH tri16 pan .7
@7
Treppenhaus | 90 A min | 0000 0053 | Boom,Lo-Fi,Mid,Rim,Dirty,Closed Lo-Fi,Open Dirty,Dark,Crash S | bap snare 8 off back snr | Upright,bap,0 | Vibes,vib1,1,mono | deci .7 .4;rev .35 .25;short .8 .3 | LD2 SD2 CH1 | LD sqr32 gate-;PC sqr16 gate-;OH sqr32 gate-;BS tri64 cut .1;SD tri64 f1a .3
Tieferlegung | 94 F min | 0000 0000 | 808,Tight,High,Shaker,Classic,Closed Tight,Open Short,Splash,Crash S | gfunk both 16 - sync clp | Moog,gfunk,0 | Acid Lead,g808,1,mono | pha .15 .5;rev .5 .3;sync .6 .35 | LD3 BS1 CP2 | LD tri64 cut .15;BS tri16 cut .18;CP sqr32 gate-;OH sqr16 gate-
Teekanne | 78 Eb maj | 0341 0341 | Lo-Fi,Brush,Low,Wood,Snap,Closed Soft,Open Soft,Ride Soft,Dark | lofi snare swing sprk back - | Upright,jazz,0 | Vibes,deep2,0,ch:auto7:4 | deci .55 .45;rev .55 .35;lpf .6 .1 | LD2 SD1 CH3 PC2 | LD tri32 cut .12;CH tri64 f3a .3;PC tri16 pan .5;OH sqr32 gate-
Blockparty | 104 D min | 0000 0000 | Dub,Fat,Syn,Cowbell,Big,Closed Short,Open Long,Crash S,Ride Bell | old both elec cowb sync tom | Electro,pop2,0 | Rave Stab,call,0,ch:Moll:3 | short .85 .45;rev .3 .25; ring .1 .25 | LD1 CP2 PC3 | PC sqr16 gate-;LD sqr32 gate-;TM sqr32 gate;BS tri64 cut .2;CH tri16 pan .4
Kontrabass | 86 G dor | 0043 0043 | Soft,Brush,High,Clave,Snap,Shaker,Open High,Ride Bell,Ride Soft | jazz side ride8 clave h - | Upright,walk,0 | Flute,vib2,1,mono | rev .5 .3;cho .1 .3;lpf .85 .15 | LD1 SD1 PC3 | LD sqr32 gate-;PC sqr32 gate-;CY tri16 pan .4;BS tri32 cut .12
@8
Pfirsich | 142 C min | 0050 0052 | 808,Trap,High,Blip,Tight,Closed Tight,Open Short,Crash S,Splash | trap halfc trap sprk back snr2 | Sub 808,trap,0 | Bell,hold,0,arp:Down:8:2:Min7:4 | rev .65 .35;sync .5 .4;hpf .1 .1 | LD2 CP1 PC2 | LD sqr32 gate-;CH s&h1/4 pan .5;OH sqr16 gate-;PC sqr32 gate-;BS tri64 cut .1
Rutschpartie | 142 F# min | 0010 0010 | Deep,Rim,Mid,Clave,Snap,Closed Short,Open Metal,Dark,Splash | drill drill trap3 clave 3 snr | Sub 808,drill,0 | Strings,mel2,1,mono | rev .7 .35;short .75 .4;pha .1 .3 | LD1 SD1 PC2 | LD tri64 cut .25;PC sqr16 gate-;BS tri32 cut .1;OH sqr32 gate-;CH tri16 pan .5
Wattewolke | 130 Ab maj | 0534 0534 | Soft,Brush,High,Glass,Low,Closed Soft,Open Soft,Ride Soft,Splash | cloud half trap sprk2 h - | Sub,long2,0 | Glass Pad,pad,0,ch:auto7:5 | rev .95 .45;mod .5 .6;pha .05 .5 | LD1 SD1 PC2 | LD tri64 cut .25;PC tri32 pan .8;CH tri32 f1b .25;BS tri32 cut .1
Kuhglocke | 136 E phr | 0000 0000 | Distorted,Dirty,Zap,Cowbell,Dirty,Closed Dirty,Open Dirty,Crash L,Dark | phonk halfc phonk cowb q cut | Log Bass,phonk,0 | FM Bell,riff2,0,mono | deci .7 .4;dist .5 .5;rev .4 .3 | LD3 SD2 BD2 | LD tri16 cut .25;SD tri64 f2a .4;OH sqr32 gate-;BS tri32 cut .2
Pixelwut | 156 G min | 0053 0053 | Hardstyle,Gated,Syn,Metal,Bright,Closed High,Open High,Crash S,Splash | rage half 16 stabp sync snr | FM Bass,wob,0 | Chip,hold,0,arp:Up:16:2:Power:3 | pha .4 .6;short .55 .5;rev .4 .25 | LD1 SD3 PC2 | LD tri32 cut .3;PC sqr16 gate-;TM sqr32 gate-;BS tri64 cut .2;CH tri16 f1a .5
@9
Rollschuh | 118 E dor | 0030 0030 | 808,Electro,Syn,Cowbell,Classic,Closed Tight,Open Short,Splash,Crash S | rock elec elec cowb sync tom | Electro,funk,0 | Clav,brass,0,ch:Min7:4 | talk .2 .55;rev .35 .25;short .7 .35 | LD1 CP2 PC3 | LD tri16 f1a .5;PC sqr32 gate-;TM sqr16 gate-;BS tri32 cut .2
Fliessband | 128 A min | 0053 0053 | Click,Crisp,Electro,Glass,Snap,Closed High,Open Metal,Ride Ping,Splash | detro snare elec16 poly3 3 perc | FM Bass,elec3,0 | Strings,hold,0,arp:Up:8:2:Sus2:4 | lpf .9 .25;rev .75 .35;sync .5 .4 | LD1 PC3 SD2 | LD tri64 cut .25;PC tri32 pan .8;C2 sqr16 gate-;OH sqr32 gate-;BS tri32 cut .15
Pappe und Tape | 112 D min | 0000 0000 | Boom,Fat,Mid,Rim,Tight,Closed Short,Open Long,Crash S,Ride Bell | breakin stut 16 synd back snr2 | Disco,elec,0 | Rave Stab,stab5,0,ch:Moll:3 | sync .3 .5;rev .4 .3;deci .85 .3 | LD1 SD2 TM1 | TM sqr16 gate-;LD tri32 cut .25;BS tri64 cut .2;CP sqr32 gate-;CH tri16 pan .6
Greifarm | 122 C min | 0000 0000 | Zap,Noise,Zap,Blip,Snap,Closed Ping,Open Sweep,Splash,Dark | robot elec glit glit 16 perc | Sync Bass,elec2,0 | Reed,riff1,1,mono | talk .5 .7;ring .3 .4;rev .35 .25 | LD1 PC2 SD3 | LD s&h1/4 f1a .5;BS tri32 cut .3;PC sqr16 gate-;CH tri16 pan .8;OH sqr32 gate-;TM tri64 f2a .5
Stromausfall | 134 F phr | 0010 0010 | Techno,Trap,Electro,Static,Dirty,Closed Metal,Open High,Crash L,Ride Bell | cyber backc elec ware 3 brk | Acid Square,elec3,0 | Sync Lead,mel4,0,mono | sync .4 .5;pha .4 .6;rev .45 .3 | LD1 BS2 SD3 | BS tri32 cut .3;LD sqr32 gate-;PC sqr16 gate-;TM tri64 f1b .3;OH tri64 f2a .5
@10
Kreidefels | 75 A min | 0033 0033 | Dub,Rim,Mid,Wood,Low,Closed Tight,Open Short,Splash,Crash S | drop side roots skank off tom | Dub,dub1,0 | Organ,skank,0,ch:Moll:3 | sync .55 .6;rev .7 .35;hpf .2 .2 | LD1 SD2 PC1 | PC tri16 f1b .25;LD tri64 cut .15;SD tri32 f2b .3;OH sqr16 gate-
Marschgepaeck | 140 D min | 0000 0000 | 909,Crisp,Taiko,Clave,Big,Closed Short,Open Metal,Dark,Crash L | stepper one dub off off tom3 | Dub,step,0 | Reed,skank2,0,ch:Moll:3 | sync .4 .65;rev .6 .35;pha .1 .5 | LD1 CP2 PC1 | LD tri32 cut .2;PC sqr16 gate-;TM sqr32 gate-;CP tri64 f1b .25;BS tri64 cut .1
Tiefenrausch | 118 F min | 0000 0000 | Rumble,Brush,Low,Static,Snap,Closed Soft,Open Soft,Dark,Ride Soft | four none min wind off - | Drone,sub2,0 | Dub Chord,dubch2,0,ch:Min7:4 | sync .7 .75;rev .9 .4;lpf .75 .3 | LD1 PC2 CH2 | LD tri64 cut .3;PC tri32 f1b .2;OH sqr32 gate-;CH tri16 pan .6;BS tri32 cut .12
Echolot | 72 E dor | 0043 0043 | Deep,Lo-Fi,Tribal,Bubble,Low,Closed Lo-Fi,Open Dirty,Splash,Dark | roots side dub skank h perc | Sub,dub2,0 | Flute,call,0,ch:Sus2:3 | sync .5 .75;lpf .75 .2;rev .75 .4 | LD1 SD1 PC1 | PC tri32 f1a .4;SD tri16 f1b .2;LD tri64 pan .7;BS tri64 cut .12;OH sqr32 gate-
Holzfeuer | 80 G mix | 0050 0050 | Soft,Snappy,High,Conga,Classic,Shaker,Open High,Ride Soft,Splash | roots snare roots conga back tom | Moog,roots,0 | Clav,skank2,0,ch:Dur:3 | rev .5 .3;sync .6 .45;pha .1 .4 | LD3 SD2 PC1 | LD tri32 cut .15;PC sqr32 gate-;TM sqr16 gate-;BS tri64 cut .1
@11
Treibeis | 72 D lyd | 0010 0010 | Deep,Brush,Low,Glass,Snap,Closed Soft,Open Soft,Reverse,Dark | drift none pads wind h - | Drone,drift,0 | Strings,pad,0,ch:Maj9:5 | rev .95 .5;mod .7 .6; deci .85 .3 | LD1 PC2 C21 | LD tri64 cut .3;PC tri32 pan .9;BS tri32 cut .15;CH tri16 f2a .5
Milchglas | 66 F maj | 0341 0341 | Soft,Brush,Low,Bubble,Low,Closed Ping,Open Sweep,Ride Soft,Reverse | drift side none sprk h - | Sub,long,0 | Pad,hold,0,arp:Random:8T:1:auto7:4 | cho .03 .7;rev .9 .45;eq .55 .6 | LD1 PC3 SD2 | LD tri64 cut .22;PC tri32 f3b .3;BS tri32 cut .1;CY tri16 pan .6
Zeitlupe | 84 C min | 0050 0050 | Lo-Fi,Dirty,Mid,Rim,Dirty,Closed Lo-Fi,Open Dirty,Dark,Crash S | trip ghost 8 off back - | Upright,bap,0 | Brass,flute,0,mono | rev .7 .35;deci .65 .4;sync .5 .4 | LD1 SD2 PC3 | LD tri64 cut .2;SD tri32 f2a .3;OH sqr16 gate-;PC sqr32 gate-;BS tri16 cut .12
Haengematte | 96 Bb maj | 0534 0534 | Triangle,Snap,High,Shaker,Snap,Shaker,Open High,Splash,Ride Bell | slow one swing clave off - | Upright,pop2,0 | Marimba,hold,0,arp:UpDown:8T:2:Sus2:3 | rev .65 .35;sync .55 .45;pha .08 .4 | LD2 CP1 PC1 | LD tri32 pan .6;PC sqr32 gate-;OH sqr16 gate-;BS tri64 cut .1
Funkstille | 60 E phr | 0000 0000 | Long,Noise,Taiko,Static,Big,Closed Metal,Open Metal,Reverse,Crash L | drift none none wind h tom | Drone,long,0 | Bell,bell2,1,mono | mod .9 .7;rev .98 .5;ring .1 .3 | LD2 PC1 TM2 CY3 | BS tri64 cut .25;LD tri32 pan .8;PC tri16 f1a .5;CY saw32 f3a .5;TM tri32 f2b .3
@12
Glitzerkugel | 118 A min | 0341 0341 | Long,Snappy,High,Conga,Classic,Closed Tight,Open Long,Crash S,Splash | four both disco conga off snr | Disco,disco,0 | Strings,mel6,1,mono | pha .15 .45;rev .55 .35;sync .5 .35 | LD2 CP2 PC1 | LD tri32 cut .15;PC sqr16 gate-;TM sqr32 gate-;BS tri64 cut .15
Schlaghose | 106 E dor | 0000 0030 | Boom,Crisp,Mid,Bongo,Tight,Closed Short,Open Short,Ride Bell,Crash S | funky ghost shuf bongo sync tom | Moog,funk,0 | Clav,gate,0,ch:Dom9:4 | talk .3 .5; comp .45 .35;rev .3 .2 | LD1 BS2 SD3 | LD tri32 cut .2;PC sqr32 gate-;BS tri16 cut .2;OH sqr16 gate-
Spiegelsaal | 116 F min | 0053 0053 | Filtered,Dirty,Zap,Clave,Dirty,Closed High,Open High,Splash,Crash L | four claps off8 off q hat | Rubber,oct16,0 | Square,hold,0,arp:Up:16:2:Min7:4 | cho .2 .5;comp .5 .35;rev .5 .3 | LD2 CP3 BS1 | LD tri64 cut .3;OH sqr16 gate-;PC sqr32 gate-;BS tri32 cut .18
Schulterpolster | 108 G min | 0350 0350 | 808,Fat,Syn,Cowbell,Big,Closed Metal,Open Soft,Ride Ping,Splash | indie snare 16 synd sync tom | Electro,slap,0 | Brass,brass,0,ch:Min7:4 | rev .5 .35;short .75 .35;eq .6 .6 | SD1 LD1 CP2 | LD tri32 cut .18;TM sqr16 gate-;OH sqr32 gate-;BS tri64 cut .15;CH tri16 pan .4
Adria | 120 D min | 0526 0526 | Soft,Gated,High,Shaker,Low,Shaker,Open Metal,Crash S,Ride Bell | four clap off16 - off clp | Trance,oct,0 | Chip,hold,0,arp:Up:16:2:Add9:4 | sync .55 .5;rev .6 .35;pha .1 .5 | LD1 CP2 BS3 | LD tri64 cut .3;OH sqr32 gate-;BS tri32 cut .2;CP sqr16 gate-
@13
Tunnelblick | 100 A min | 0526 0526 | Triangle,Gated,Syn,Shaker,Big,Closed Tight,Open Short,Crash L,Splash | four snare 8 synd back tom | Synthwave,synw,0 | Pad,pad,0,ch:Sus2:4 | cho .08 .6;rev .8 .4;lpf .85 .15 | LD1 SD2 TM2 | LD tri64 cut .25;TM sqr32 gate-;OH sqr16 gate-;BS tri32 cut .18
Leuchtreklame | 112 F# min | 0350 0350 | 909,Fat,Electro,Blip,Classic,Closed High,Open High,Ride Bell,Crash S | pop both off16 sprk q tom3 | Pluck,oct16,0 | Supersaw,mel5,1,mono | sync .55 .45;rev .65 .35;pha .15 .4 | LD1 SD2 PC1 | LD tri32 cut .2;CP sqr32 gate-;PC tri16 pan .8;BS tri64 cut .25
Muenzschlitz | 126 C maj | 0534 0534 | Click,Electro,Zap,Blip,Snap,Closed Ping,Open Metal,Splash,Crash S | pop elec 8 glit sync perc | FM Bass,pop2,0 | Chip,hold,1,arp:Up:32:1:Dur:3 | deci .6 .5;short .6 .4;rev .3 .2 | LD1 PC2 BS1 | LD tri16 cut .3;PC sqr16 gate-;CH tri64 f1a .4;OH sqr32 gate-;BS tri32 cut .2
Kuestenstrasse | 106 D min | 0563 0563 | Soft,Dirty,Taiko,Cowbell,Tight,Closed Soft,Open Long,Crash S,Ride Soft | four+ snare off - back tom | Hard Lead,synw2,0 | Sync Lead,mel3,1,mono | dist .2 .55;sync .6 .45;rev .7 .35 | LD2 SD3 BS1 | LD tri64 cut .25;OH sqr16 gate-;BS tri32 cut .25;TM sqr32 gate-
Mondfinsternis | 118 E phr | 0010 0010 | Techno,Noise,Low,Anvil,Low,Closed Dirty,Open Dirty,Dark,Crash L | march snare off8 anvil 3 snr2 | EBM,ebm2,0 | Strings,riff1,1,mono | rev .75 .4; eq .6 .6;sync .35 .4 | LD1 PC1 SD1 BS2 | LD tri32 cut .3;PC sqr32 gate-;BS tri64 cut .3;OH sqr16 gate-;CH sqr64 gate-
@14
Zahnarzt | 140 F min | 0000 0000 | Techno,Gated,Zap,FM Zap,Dirty,Closed Tight,Open Metal,Crash L,Crash S | bro halfc trap glit 3 cut | Wobble,wob2,0 | Noise Lead,riff3,1,mono | talk .45 .6;dist .35 .5;rev .45 .3 | BS1 SD3 LD2 | BS tri1/4 cut .38;LD sqr16 gate-;PC sqr32 gate-;OH tri32 f1a .6;CH tri64 f2a .3
Kettensaege | 146 E phr | 0000 0001 | Distorted,Noise,Electro,Metal,Big,Closed Dirty,Open Dirty,Dark,Crash L | ridd half sparse stabp h snr | Growl,ridd,0 | Hoover Lead,stab3,0,mono | ring .2 .5;dist .5 .45;rev .4 .3 | BS1 LD2 SD3 | BS sqr1/8T cut .35;PC sqr16 gate-;LD sqr32 gate-;CH tri32 f1a .5;TM tri64 f1b .3
Unterdeck | 140 G phr | 0000 0000 | Deep,Rim,Taiko,Wood,Low,Closed Soft,Open Soft,Dark,Splash | half side sparse skank off perc | Sub,sub1,0 | Flute,bell1,0,mono | rev .85 .4;sync .55 .6;pha .05 .4 | LD2 SD1 PC2 | BS tri1/2 cut .2;LD tri64 pan .6;PC sqr32 gate-;CH sqr16 gate-;OH sqr32 gate-
Seifenblase | 150 D maj | 0534 0534 | 808,Trap,High,Glass,Bright,Closed High,Open High,Crash S,Splash | trip half trap sprk2 sync clp | Reese,sub3,0 | Supersaw,future,0,ch:auto7:5 | cho .1 .5;rev .7 .4;eq .55 .6 | LD1 SD2 PC2 | LD tri1/4T amp .7;PC sqr32 gate-;OH sqr16 gate-;BS tri64 cut .3;CP sqr16 gate-;CH tri16 f2b .3
Halbmast | 86 C min | 0050 0050 | Rumble,Fat,Tribal,Bubble,Classic,Closed Lo-Fi,Open Short,Ride Soft,Splash | half ghost swing sprk 3 tom | Rubber,wob,0 | Glass Pad,hold,0,arp:Random:16T:2:Min9:4 | grain .7 .4;rev .75 .4;lpf .7 .3 | LD1 SD2 PC2 | BS tri1/4T cut .3;LD tri64 cut .25;PC sqr16 gate-;TM sqr32 gate-;OH tri32 f1a .5
@15
Konfetti | 122 G maj | 0534 0534 | 909,Snappy,High,Shaker,Bright,Closed Tight,Open Short,Crash S,Splash | pop claps off8 - back clp | Pluck,pop,0 | Saw,house1,0,ch:auto3:3 | pha .15 .4;rev .55 .35;sync .5 .3 | LD2 CP2 | LD tri32 cut .2;OH sqr16 gate-;CP sqr32 gate-;BS tri64 cut .2
Lockenwickler | 116 A min | 0526 0526 | 808,Gated,Syn,Rim,Big,Closed Short,Open Long,Crash L,Ride Bell | indie snare 16 synd sync tom3 | Synthwave,off2,0 | Brass,mel1,1,mono | cho .12 .5;rev .6 .4;comp .5 .35 | LD2 SD2 TM2 BS1 | LD tri64 cut .15;TM sqr16 gate-;OH sqr32 gate-;BS tri32 cut .15
Steckdose | 128 F min | 0053 0053 | Click,Crisp,Zap,FM Zap,Dirty,Closed High,Open Metal,Splash,Crash S | drive both elec cowb 3 perc | Sync Bass,oct,0 | Hoover Lead,riff3,1,mono | dist .3 .5;sync .35 .4;rev .4 .3 | LD2 BS1 CP3 | LD tri16 cut .25;BS tri32 cut .28;PC sqr16 gate-;SD sqr32 gate-;OH tri64 f2b .3
Kerzenschein | 88 D maj | 0534 0534 | Deep,Brush,Low,Glass,Low,Closed Soft,Open Soft,Ride Soft,Splash | ballad snare 8 wind h - | Upright,long2,0 | FM Bell,hold,0,arp:UpDown:8:2:Sus2:3 | rev .85 .45; hpf .25 .15;sync .6 .35 | LD1 SD1 PC1 | LD tri64 cut .28;OH sqr32 gate-;BS tri64 cut .12;CH tri16 pan .4
Jutebeutel | 114 E min | 0341 0341 | Lo-Fi,Lo-Fi,Mid,Cowbell,Tight,Closed Lo-Fi,Open Dirty,Dark,Crash S | indie backc off16 cowb off snr | Moog,disco2,0 | Reed,mel7,0,mono | short .7 .45;pha .1 .5;rev .4 .3 | LD1 PC3 SD3 | LD tri64 cut .25;PC sqr16 gate-;BS tri32 cut .2;OH sqr32 gate-
@16
Stechschritt | 126 D min | 0000 0000 | Zap,Gated,Electro,Anvil,Tight,Closed Tight,Open Short,Crash S,Dark | four snare off8 anvil q snr | EBM,ebm,0 | Reed,hold,0,arp:Down:16:1:Moll:3 | rev .4 .3;short .5 .45;dist .3 .5 | LD2 SD1 BS3 | BS tri32 cut .25;LD sqr32 gate-;PC sqr16 gate-;TM tri64 f3a .3
Presslufthammer | 118 F phr | 0010 0010 | Gabber,Noise,Taiko,Metal,Dirty,Closed Dirty,Open Dirty,Dark,Crash L | stomp ind 16 ind 16 drop | Growl,sixt,0 | Noise Lead,hoov1,0,ch:Power:3 | dist .5 .5;ring .15 .5;rev .6 .35 | BS1 PC2 SD3 LD1 | BS tri16 cut .3;PC tri32 f2a .5;LD sqr32 gate-;TM sqr16 gate-;CH sqr64 gate-
Blackout | 130 E phr | 0000 0052 | Hardstyle,Dirty,Zap,Static,Big,Closed Metal,Open Metal,Crash L,Ride Bell | four+ both drive ware 3 snr2 | Synthwave,gallop,0 | Strings,mel2,1,mono | rev .7 .4;pha .2 .6;dist .35 .5 | LD1 SD1 BS2 | BS tri64 cut .35;LD tri32 cut .25;CY sqr16 gate-;PC sqr32 gate-;CP sqr64 gate-
Giftschrank | 136 A min | 0050 0050 | Distorted,Crisp,Electro,FM Zap,Dirty,Closed High,Open Long,Splash,Crash S | pump both off16 stabp q cut | EBM,oct16,0 | Chip,hold,0,arp:TranceGate:16:1:Power:3 | dist .25 .5;sync .4 .45;rev .5 .3 | BS1 LD2 CP3 | LD saw32 cut .3;BS tri32 cut .28;PC sqr16 gate-;OH sqr32 gate-;SD tri64 f1a .3
Beton | 120 C min | 0053 0053 | Triangle,Lo-Fi,Low,Rim,Low,Closed Short,Open Soft,Dark,Splash | march stut 8 off back tom | Synthwave,pump8,0 | Square,flute,0,mono | mod .4 .7;rev .8 .4; ring .1 .25 | LD1 SD2 BS3 PC2 | LD tri64 cut .28;BS tri32 cut .2;OH sqr16 gate-;PC sqr32 gate-
@17
Doppeldecker | 132 F min | 0050 0050 | 909,Rim,High,Clave,Classic,Closed Tight,Open Short,Splash,Crash S | 2step both gar clave 3 snr | Garage,2step,0 | Organ,stab5,0,ch:Min9:4 | rev .45 .3;sync .35 .35;eq .5 .6 | LD1 SD1 PC2 | LD tri32 cut .18;PC sqr32 gate-;BS tri64 cut .12;OH sqr16 gate
Pfandflasche | 134 G min | 0000 0033 | Click,Snappy,Mid,Wood,Tight,Closed Metal,Open Metal,Ride Ping,Splash | swing ghost shuf rim16 sync perc | FM Bass,garage,0 | Marimba,stab1,0,ch:Min7:3 | short .7 .4;rev .4 .3;pha .15 .4 | LD1 SD2 PC2 | LD tri64 cut .25;PC sqr16 gate-;BS tri32 cut .15;OH sqr32 gate-;CH tri16 pan .5
Blaulicht | 136 D min | 0000 0000 | Techno,Dirty,Zap,Shaker,Dirty,Closed Dirty,Open Dirty,Crash S,Ride Bell | skip clap off16 - off clp | Reese,off2,0 | Rave Stab,stab2,0,ch:Moll:3 | pha .25 .6;rev .4 .3;short .5 .4 | BS1 LD2 CP2 | BS tri1/2 cut .25;LD sqr32 gate-;OH sqr16 gate-;CH tri64 f1b .3
Regenfenster | 134 A min | 0350 0350 | Lo-Fi,Rim,Low,Bubble,Low,Closed Soft,Open Soft,Dark,Splash | future side gar sprk h - | Sub,sub3,0 | Pad,hold,0,arp:Up:8T:2:Min9:4 | rev .9 .45;deci .7 .3;sync .5 .5 | LD1 SD1 PC3 CH2 | LD tri64 cut .25;PC tri32 pan .8;OH sqr32 gate-;CH tri16 f2a .3;BS tri32 cut .1
Kaugummi | 140 E min | 0000 0053 | Boom,Trap,High,Blip,Bright,Closed Short,Open High,Splash,Crash S | four+ claps off8 stabp q hat | Growl,house,0 | Chip,brass,0,ch:Moll:3 | talk .3 .45;rev .35 .3;sync .25 .35 | BS1 LD3 CP2 | BS s&h1/8 cut .3;PC sqr16 gate-;LD tri64 cut .3;OH sqr32 gate-;TM tri32 f1a .5
@18
Nadelkissen | 124 C min | 0000 0000 | Click,Rim,Mid,Clave,Snap,Closed Short,Open High,Splash,Ride Soft | four none min clave off perc | Minimal,min,0 | Marimba,hold,1,arp:Random:8:2:Min9:4 | short .55 .5;rev .4 .25;hpf .15 .1 | LD1 PC2 | PC tri32 f1a .4;LD sqr32 gate-;OH sqr16 gate-;CH tri16 pan .6;BS tri64 cut .15
Staubsauger | 122 F dor | 0000 0030 | Soft,Brush,High,Bubble,Low,Shaker,Open Soft,Ride Soft,Splash | four+ one shuf conga 3 tom | Garage,deep,0 | Vibes,stab4,0,ch:Min7:4 | rev .55 .3;grain .3 .4;pha .08 .4 | LD1 PC2 CP1 | LD tri32 cut .2;PC sqr16 gate-;TM sqr32 gate-;BS tri32 cut .12;OH tri64 f2b .3
Wackelkontakt | 126 G phr | 0000 0000 | Zap,Trap,Zap,Static,Snap,Closed Ping,Open Metal,Splash,Dark | skip late glit glit 16 perc | Sync Bass,min2,0 | Bell,bell1,1,mono | grain .6 .6;deci .6 .5;rev .35 .25 | PC1 LD1 CH2 | PC tri8 f1a .6;CH tri32 f2a .5;LD sqr32 gate-;BS s&h1/8 cut .25;OH sqr16 gate-;CP sqr32 gate-
Karpaten | 128 D dor | 0000 0000 | Triangle,Tight,Tribal,Conga,Tight,Closed Tight,Open Short,Ride Bell,Crash S | drive tech swing rumba 3 tom3 | Rubber,house2,0 | Dub Chord,stab4,0,ch:Sus4:3 | sync .35 .4;rev .45 .25;lpf .7 .3 | LD1 PC2 CH3 | CH tri32 f3a .4;PC sqr16 gate-;LD tri64 cut .28;OH sqr32 gate-;BS tri16 cut .15
Millimeterpapier | 125 B min | 0000 0000 | Deep,Rim,Low,Blip,Tight,Closed High,Open Long,Dark,Splash | four rim off16 poly5 q cut | Moog,off,0 | Clav,poly,0,mono | mod .5 .5;rev .5 .25; lpf .9 .25 | LD1 SD2 PC3 | LD tri64 cut .3;PC tri16 pan .8;SD sqr32 gate-;OH sqr16 gate-;BS tri32 cut .2
@19
Sturmhaube | 150 F min | 0526 0526 | Hardstyle,Gated,Taiko,Metal,Big,Closed High,Open Long,Crash L,Ride Bell | gabb clap off - q drop | Hard Lead,hard,0 | Supersaw,mel1,0,ch:Power:3 | rev .6 .35;dist .3 .5;sync .5 .35 | LD1 CP1 BS2 | LD tri32 cut .2;OH sqr16 gate;CP sqr32 gate-;BS tri64 cut .2
Bohrmaschine | 180 E phr | 0000 0000 | Gabber,Noise,Zap,Anvil,Dirty,Closed Dirty,Open Dirty,Crash L,Dark | gabb claps gabb anvil q cut | Hoover,off,0 | Hoover Lead,hoov1,0,mono | dist .45 .5;rev .4 .3;pha .5 .6 | LD2 PC1 CP2 | LD tri32 cut .25;PC sqr16 gate-;CY sqr32 gate-;BS sqr32 gate-
Dauerlauf | 152 A phr | 0000 0010 | Rumble,Dirty,Low,FM Zap,Tight,Closed Tight,Open Metal,Ride Bell,Crash S | drive tech drive ware acid snr2 | Pluck,rollb,0 | Acid Lead,acidl,0,mono | sync .25 .4;rev .55 .3;hpf .15 .3 | LD1 CP2 PC2 | LD tri64 cut .38;CY sqr16 gate-;PC sqr32 gate-;BS tri32 cut .2;CP sqr64 gate-
Goldregen | 148 D maj | 0534 0534 | 909,Crisp,High,Shaker,Bright,Closed Short,Open High,Splash,Crash L | four+ clap off16 - q roll | Trance,offup,0 | Supersaw,hold,0,arp:TranceGate:16:1:Sus2:3 | cho .15 .4;lpf .85 .15;rev .7 .35 | LD2 CP3 BS1 | LD tri64 cut .2;CP sqr32 gate-;OH sqr16 gate-;CH saw32 f3b .3;BS tri32 cut .12
Schrottpresse | 154 G phr | 0010 0010 | Distorted,Gated,Electro,Static,Dirty,Closed Metal,Open Dirty,Dark,Crash L | gabb both off8 stabp 3 drop | Growl,hard,0 | Sync Lead,hoov1,0,mono | ring .25 .5;dist .45 .5;rev .45 .3 | LD1 BS2 SD3 | LD tri16 cut .3;TM tri32 f1a .6;PC sqr16 gate-;SD sqr32 gate-;BS tri64 cut .25
@20
Savanne | 122 A min | 0053 0053 | Soft,Rim,Tribal,Conga,Low,Closed Tight,Open Soft,Ride Soft,Splash | four one afro conga 3 tom | Upright,log,0 | Marimba,hold,0,arp:UpDown:16T:2:Min7:4 | rev .65 .35;sync .55 .45;pha .1 .3 | LD2 PC1 CP1 | LD tri64 cut .2;TM sqr32 gate-;PC sqr16 gate;OH sqr32 gate-;BS tri32 cut .12
Lagerfeuer | 124 E dor | 0000 0000 | Triangle,Tight,Tribal,Bongo,Tight,Shaker,Open High,Ride Bell,Crash S | tribal late afro tribe sync tom3 | Rubber,tresi,0 | Flute,call,1,mono | rev .7 .35;short .65 .4;talk .2 .4 | LD1 PC2 TM1 | TM tri16 f1b .2;LD tri32 pan .6;PC sqr32 gate-;BS tri64 cut .2;CP sqr16 gate-
Limettenkiste | 126 D min | 0000 0033 | 909,Crisp,Mid,Cowbell,Classic,Closed Short,Open Short,Splash,Crash S | four tech gar rumba 3 clp | Pluck,log,0 | Saw,monta,0,ch:Min7:4 | rev .45 .3;sync .4 .35;lpf .8 .2 | LD1 PC2 CP1 CH3 | LD tri32 cut .25;PC sqr16 gate-;CH tri64 f3a .4;TM sqr32 gate-;OH sqr32 gate
Sandweg | 113 F min | 0053 0053 | Deep,Brush,Log,Shaker,Snap,Shaker,Open Soft,Ride Soft,Splash | slow one afro log2 off - | Log Bass,log,0 | Organ,deep1,0,ch:Min9:5 | rev .7 .35; deci .85 .3;sync .5 .35 | LD1 PC1 CP3 | LD tri64 cut .15;TM tri32 cut .15;PC sqr32 gate;BS tri16 cut .15;OH sqr16 gate-
Hafenmarkt | 138 G phr | 0000 0000 | Boom,Snappy,High,Wood,Bright,Closed Metal,Open Metal,Crash S,Splash | batida backc afro samba sync perc | Log Bass,bati,0 | Reed,riff3,1,mono | short .5 .4;rev .35 .25;dist .25 .5 | LD1 PC2 SD2 | LD sqr32 gate-;PC tri16 pan .6;TM sqr16 gate-;BS tri32 cut .2;CP tri64 f1a .3
@21
Mangofalter | 145 F phrd | 0000 0010 | Psy,Crisp,Zap,Bubble,Classic,Closed High,Open Short,Crash S,Splash | four clap psy poly3 q snr | Sync Bass,psy3,0 | Sync Lead,goa2,1,mono | sync .3 .5;pha .15 .6;rev .5 .3 | LD1 PC1 CP3 | LD tri32 cut .35;PC s&h1/8 pan .8;OH sqr16 gate;CP sqr32 gate-;BS tri64 cut .12
Windrad | 136 D min | 0000 0005 | Deep,Rim,Mid,Glass,Snap,Closed Soft,Open Soft,Ride Soft,Splash | four+ late off16 poly5 off perc | Psy Bass,psy2,0 | Lead Pluck,hold,0,arp:UpDown:16T:2:Sus2:4 | sync .6 .5;rev .8 .35;pha .05 .5 | LD1 PC2 | LD tri64 cut .38;PC sqr32 gate-;OH sqr16 gate-;CH tri16 pan .5;BS tri32 cut .12;CP sqr64 gate-
Kellerassel | 150 E phr | 0000 0000 | Psy,Noise,Low,Static,Dirty,Closed Ping,Open Sweep,Dark,Crash L | four none psy glit 3 tom | FM Bass,psy,0 | Noise Lead,trill,1,mono | grain .5 .6;ring .3 .5;rev .6 .35 | PC1 LD2 TM3 | LD s&h1/4 f2a .6;PC tri32 f1a .6;TM sqr16 gate-;BS s&h1/16 cut .15;OH sqr32 gate-;CH tri8 pan .8
Pilzring | 148 G phr | 0000 0000 | Click,Tight,Tribal,Wood,Low,Closed Lo-Fi,Open Dirty,Ride Ping,Dark | four rim psy bongo sync tom3 | Rolling,gallop,0 | Reed,goa,0,mono | mod .6 .7;rev .75 .35;talk .15 .5 | LD1 SD2 PC3 | LD tri16 cut .3;PC tri64 f3a .5;SD sqr32 gate-;TM sqr16 gate-;BS tri32 cut .18
Tautropfen | 142 A maj | 0000 0034 | Filtered,Snappy,High,Glass,Big,Closed Tight,Open Long,Ride Bell,Crash L | four clap disco sprk q roll | Pluck,roll,0 | FM Bell,hold,0,arp:DownUp:16:2:Sus2:4 | eq .55 .6;cho .12 .5;rev .7 .35 | LD1 CP3 PC1 | LD tri64 f1b .25;PC tri32 pan .8;OH sqr16 gate-;CP sqr32 gate-;BS tri32 cut .14;CH saw32 f3b .3
"""
