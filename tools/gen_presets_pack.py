#!/usr/bin/env python3
"""Erzeugt aus core/gd_presets_data.c (alle Werkspresets) die Preset-Dateien fuer das FM-1 (FM1 Open):

  core/gd_presets_mini.c          Firmware (GD_PRESETS_MINI): leer, alle Presets liegen im Nutzerspeicher
  web/gd_chanpack.h               Kanal-Presets, das Bedienfeld schickt sie aufs FM-1
  fm1open/uploader/presets.bin    Preset-Paket fuer den Nutzerspeicher des FM-1 (alle Song-Presets)
  fm1open/uploader/index.html     Webseite zum Aufspielen des Pakets per USB-MIDI (Paket eingebettet)

Aufruf:  python tools/gen_presets_pack.py

Paket (Little Endian), liegt im Nutzerspeicher ab 8192 (davor der Benutzerstand):
  0  "GDP1"   4 Anzahl   8 Gesamtlaenge   12 FNV-1a ueber [16, Gesamtlaenge)   16 Meta-Offset   20 Daten-Offset
  Meta je Preset 32 Byte: u32 Offset in Daten, u16 Laenge, u8 Richtung, u8 Untergruppe, char Name[24]"""
import base64
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def parse(path):
    s = path.read_text(encoding="ascii")
    genres = re.findall(r'"((?:[^"\\]|\\.)*)"', s[s.index("gd_genre_names[]"):s.index("gd_sub_names")])
    subs_part = s[s.index("gd_sub_names"):s.index("const int gd_num_presets")]
    subs = [re.findall(r'"((?:[^"\\]|\\.)*)"', row) for row in re.findall(r"\{([^{}]*)\}", subs_part)]
    ent = r'\{\s*(\d+),\s*(?:(\d+),\s*)?"((?:[^"\\]|\\.)*)",\s*(\d+)\s*\}'
    pres = [(int(g), int(sb), n.replace('\\"', '"').replace("\\\\", "\\"), int(o))
            for g, sb, n, o in re.findall(ent, s[s.index("gd_presets[]"):s.index("const int gd_num_chan_presets")])]
    chans = [(int(c), n.replace('\\"', '"').replace("\\\\", "\\"), int(o))
             for c, _, n, o in re.findall(ent, s[s.index("gd_chan_presets[]"):s.index("gd_preset_blob_size")])]
    size = int(re.search(r"gd_preset_blob_size = (\d+);", s).group(1))
    i = s.index("gd_preset_blob[] = {")
    blob = bytes(int(x) for x in re.findall(r"\d+", s[i + 20:s.index("};", i)]))
    assert len(blob) == size
    return genres, subs, pres, chans, blob


def fnv(b):
    h = 0x811C9DC5
    for x in b:
        h = ((h ^ x) * 0x01000193) & 0xFFFFFFFF
    return h


def main():
    genres, subs, pres, chans, blob = parse(ROOT / "core" / "gd_presets_data.c")
    song_end = chans[0][2] if chans else len(blob)
    ends = [p[3] for p in pres[1:]] + [song_end]

    # ---- Firmware: keine Presets eingebaut (Platz im FM1-Abbild)
    L = ["/* AUTOMATISCH ERZEUGT von tools/gen_presets_pack.py. Nicht von Hand aendern.",
         "   FM-1 (GD_PRESETS_MINI): keine Song-Presets; die Kanal-Presets liegen im Nutzerspeicher (gd_chan_pack_open) */",
         '#include "gd_preset.h"', "#if GD_PRESETS_MINI", "const int gd_num_genres = 0;",
         'const char *const gd_genre_names[] = { "" };', 'const char *const gd_sub_names[][5] = { { "", "", "", "", "" } };',
         "const int gd_num_presets = 0;", 'const gd_preset_entry gd_presets[] = { { 0, 0, "", 0 } };', "#endif"]
    (ROOT / "core" / "gd_presets_mini.c").write_text("\n".join(L) + "\n", encoding="ascii")

    # ---- Kanal-Presets fuer den Nutzerspeicher, das Bedienfeld schickt sie (web/gd_web.c): u32 "GDK1", Laenge, Pruefsumme
    # (FNV-1a ab Byte 12); 16 x Anzahl je Kanal; je Preset die Laenge; Namen (0-getrennt); Daten hintereinander
    cats = [c for c, n, o in chans]
    assert cats == sorted(cats)
    lens = [b - a for a, b in zip([c[2] for c in chans], [c[2] for c in chans[1:]] + [len(blob)])]
    assert max(lens) < 256
    body = bytes(cats.count(c) for c in range(16)) + bytes(lens) + b"".join(n.encode("ascii") + b"\0" for c, n, o in chans) + blob[song_end:]
    body += bytes(-len(body) % 4)
    chan = b"GDK1" + struct.pack("<II", 12 + len(body), fnv(body)) + body
    assert len(chan) <= 8192   # GD_CHAN_MAX
    L = ["/* AUTOMATISCH ERZEUGT von tools/gen_presets_pack.py. Nicht von Hand aendern. Kanal-Presets fuer den Nutzerspeicher des FM-1 */",
         "static const unsigned char gd_chanpack[%d] = {" % len(chan)]
    L += ["    " + ",".join(str(b) for b in chan[i:i + 24]) + "," for i in range(0, len(chan), 24)] + ["};"]
    (ROOT / "web" / "gd_chanpack.h").write_text("\n".join(L) + "\n", encoding="ascii")

    # ---- Paket fuer den Nutzerspeicher
    meta = bytearray()
    data = bytearray()
    for k, (g, sb, n, o) in enumerate(pres):
        rec = blob[o:ends[k]]
        name = n.encode("ascii")[:23]
        meta += struct.pack("<IHBB24s", len(data), len(rec), g, sb, name)
        data += rec
    meta_off = 32
    blob_off = meta_off + len(meta)
    total = blob_off + len(data)
    body = struct.pack("<II8x", meta_off, blob_off) + meta + data
    pack = b"GDP1" + struct.pack("<III", len(pres), total, fnv(body)) + body
    assert len(pack) == total
    up = ROOT / "fm1open" / "uploader"
    up.mkdir(parents=True, exist_ok=True)
    (up / "presets.bin").write_bytes(pack)
    tpl = (up / "index.template.html").read_text(encoding="utf-8")
    html = tpl.replace("@@PACK_B64@@", base64.b64encode(pack).decode("ascii")).replace("@@COUNT@@", str(len(pres)))
    # index.html ist seit dem Klang-Satz nur noch ein Hinweis auf das Bedienfeld (nicht mehr erzeugen)
    print("Kanal-Presets: %d, %d Byte; Paket: %d Presets, %d Byte" % (len(chans), len(chan), len(pres), total))


if __name__ == "__main__":
    main()
