#!/usr/bin/env python3
"""Baut aus einer Transporter-Sicherung des FM-1 und einem FM1-Open-Paket (.fwsc) ein volles 1-MiB-Abbild
fuer `fm1_transporter_recover.py restore --image`: die Sicherung, nur ihr Firmware-Bereich 0x4000..0x72FFF
durch den des Pakets ersetzt. Bootkopf (0x0..0x3FFF) und Geraetedaten (ab 0x73000) bleiben wie gesichert.

Prueft vorher, dass der Bootkopf des Pakets genau dem des Geraets entspricht, und dass das Paket M-VAVEs
FM1-Open-Aufteilung hat. Aufruf (im Ordner MvaveFM1Unbricker, fm1_unbrick.py muss daneben liegen):

    python make_image.py SICHERUNG.bin PAKET.fwsc ABBILD.bin
"""
import hashlib
import sys

import fm1_unbrick as fu

HEAD_END, APP_START, FLASH_SIZE = 0x4000, 0x4000, 0x100000


def sha(b):
    return hashlib.sha256(b).hexdigest()


def flash_bin(path):
    ident, img = fu.parse_fwsc(open(path, "rb").read())
    hdr = fu._jl_enc(img[:0x40])
    if fu._crc16(hdr[2:0x40]) != fu._u16(hdr, 0):
        sys.exit("FEHLER: %s ist kein gueltiges Paket (Kopf-CRC)" % path)
    n = fu._u16(hdr, 8)
    if fu._crc16(img[0x40:0x40 + n * 0x50]) != fu._u16(hdr, 2):
        sys.exit("FEHLER: %s ist beschaedigt (Eintrags-CRC)" % path)
    for i in range(n):
        e = fu._jl_enc(img[0x40 + i * 0x50:0x90 + i * 0x50])
        if fu._u16(e, 0) == 0:
            off, ln = fu._u32(e, 8), fu._u32(e, 12)
            return ident, img[off:off + ln]
    sys.exit("FEHLER: %s enthaelt kein flash.bin" % path)


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    dump = open(sys.argv[1], "rb").read()
    if len(dump) != FLASH_SIZE:
        sys.exit("FEHLER: die Sicherung ist nicht genau 1 MiB")
    ident, fl = flash_bin(sys.argv[2])
    print("Paket        %s  Kennung %s  flash.bin 0x%X Byte" % (sys.argv[2], ident, len(fl)))
    if not ident.startswith("FM-1_8") or len(fl) % 0x1000 or not (0x10000 < len(fl) <= 0x93000):
        sys.exit("FEHLER: das ist kein FM1-Open-Paket (Kennung FM-1_8..., flash.bin bis 0x93000)")
    print("Bootkopf     Geraet %s\n             Paket  %s" % (sha(dump[:HEAD_END])[:16], sha(fl[:HEAD_END])[:16]))
    if dump[:HEAD_END] != fl[:HEAD_END]:
        sys.exit("FEHLER: Bootkopf des Pakets passt nicht zum Geraet - nichts erzeugt")
    end = len(fl)
    out = bytearray(dump)
    out[APP_START:end] = fl[APP_START:end]
    changed = sum(1 for a in range(APP_START, end, 0x1000) if out[a:a + 0x1000] != dump[a:a + 0x1000])
    open(sys.argv[3], "wb").write(out)
    print("Abbild       %s  (0x%X..0x%X aus dem Paket, %d Sektoren anders als die Sicherung)"
          % (sys.argv[3], APP_START, end - 1, changed))
    print("             sha256 %s" % sha(out))


if __name__ == "__main__":
    main()
