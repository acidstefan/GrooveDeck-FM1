/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * GrooveDeck FM-1 auf FM1 Open - Kanal-Presets und Klang-Satz von der Webseite im Nutzerspeicher.
 *
 * Die Firmware enthaelt keine Presets. Die Kanal-Presets schickt das Bedienfeld einmal ab GD_CHAN_OFF
 * (Aufbau: tools/gen_presets_pack.py, Befehl 17). Songs waehlt man im
 * Bedienfeld auf der Webseite (web/) und schickt den Stand mit "Klang aufs FM-1 senden". Aeltere Saetze enthalten
 * zusaetzlich vorgerechnete Drum-Stimmen (Kit); die werden nicht mehr benutzt, alle Drums rechnet das Geraet live.
 * Der Satz liegt ab GD_SET_BASE bis zum Ende des Nutzerspeichers (davor die Speicherplaetze, project.c).
 * Das fruehere Preset-Paket (presets.html) lag an derselben Stelle und wird nicht mehr gelesen.
 *
 *   F0 7D 47 44 11 n0..n4 F7            Beginn, Gesamtlaenge (5 x 7 Bit, niedrigstes zuerst)
 *   F0 7D 47 44 17 n0..n4 F7            Beginn der Kanal-Presets, sonst wie 11
 *   F0 7D 47 44 12 o0..o4 daten.. F7    Daten ab Offset o, je 7 Byte als 8 Byte (erst die oberen Bits)
 *   F0 7D 47 44 13 F7                   Ende: pruefen, Preset laden (auch als Benutzerstand sichern)
 *   F0 7D 47 44 14 F7                   Abfrage: Platz in Byte
 *   F0 7D 47 44 15 F7                   Stand vom Geraet holen: packen, Antwort w = Laenge (nur im Stopp)
 *   F0 7D 47 44 16 o0..o4 F7            Daten des Stands ab Offset o -> F0 7D 47 44 7E o0..o4 daten.. F7 (bis 96 Byte)
 *   Antwort: F0 7D 47 44 7F befehl status w0..w4 F7
 *            (status 0 ok, 1 Fehler, 2 anderer Offset erwartet: w, 3 nur im Stopp)
 *
 * Satz: Kopf (5 x u32: magic "GDS1", total, presetLen, kitOff, kitLen), Preset-Daten ab 20, Kit ab kitOff (kitLen jetzt 0).
 * fm1_app_sysex laeuft im Routing-Task und kopiert nur; Flash-Zugriffe macht gd_pack_poll im Control-Task. */
#include "gd_fm1open.h"
#include "fm1_device.h"
#include "gd/gd_preset.h"
#include "gd/gd_fmt.h"
#include <string.h>

#if !(defined(GD_EMU) && GD_EMU)

#define GD_SET_MAGIC 0x31534447u   /* "GDS1" */

static struct { uint8_t bytes[300]; volatile unsigned length; unsigned source; } in;
static uint32_t rx_total, rx_next, erased_to, dump_len, rx_base;
static int receiving, last_pct = -1;

static void barrier(void) { __asm__ volatile("csync" ::: "memory"); }
static uint32_t u35(const uint8_t *p) { uint32_t v = 0; int i; for (i = 4; i >= 0; --i) v = (v << 7) | (p[i] & 0x7Fu); return v; }

GD_COLD static uint32_t set_space(void)
{
    const uint32_t size = fm1_flash_size();
    return size > GD_SET_BASE + 4096u ? size - GD_SET_BASE : 0u;
}

/* Satz pruefen; apply 1 (empfangen) oder 2 (Start): auch das Preset laden */
GD_COLD static int set_open(int apply)
{
    const uint32_t space = set_space();
    const uint8_t *m;
    uint32_t h[5];
    if (!space || fm1_flash_read(GD_SET_BASE, h, sizeof h) != FM1_FLASH_OK) return -1;
    if (h[0] != GD_SET_MAGIC || h[1] > space || h[1] < 20u || h[2] > sizeof gd_state.user || 20u + h[2] > h[3]
        || h[3] + h[4] > h[1] || (h[3] & 3u)) return -1;
    m = fm1_flash_map(GD_SET_BASE, h[1]);
    if (!m) return -1;
    if (apply) {
        if (gd_app_load_user(&gd_state, m + 20, (int)h[2]) != 0 || gd_preset_load_data(&gd_state.seq, gd_state.user, (int)h[2]) != 0)
            return -1;
        gd_state.dirty = 0;
        if (apply == 1) gd_flash_note_last(2u, 0u);   /* beim naechsten Start wieder diesen Klang laden */
    }
    ++gd_state.uiStamp;
    return 0;
}

GD_COLD static int chan_open(void)
{
    return gd_chan_pack_open(set_space() ? (const uint8_t *)fm1_flash_map(GD_CHAN_OFF, GD_CHAN_MAX) : 0);
}

GD_COLD void gd_pack_init(void)
{
    (void)chan_open();
    in.length = 0;
    receiving = 0;
    if (gd_boot_set) (void)set_open(2);   /* nur, wenn zuletzt der Klang-Satz benutzt wurde */
}

/* ---------------------------------------------------------------- SysEx */
GD_COLD void gd_pack_sysex(const uint8_t *m, size_t n)
{
    if (!m || n < 6 || n > sizeof in.bytes || in.length) return;
    if (m[0] != 0xF0 || m[1] != 0x7D || m[2] != 0x47 || m[3] != 0x44 || m[n - 1] != 0xF7) return;
    in.source = fm1_midi_input_source();
    memcpy(in.bytes, m, n);
    barrier();
    in.length = (unsigned)n;
    fm1_control_request();
}

GD_COLD static void reply(unsigned port, uint8_t cmd, uint8_t st, uint32_t v)
{
    uint8_t r[13] = { 0xF0, 0x7D, 0x47, 0x44, 0x7F, 0, 0, 0, 0, 0, 0, 0, 0xF7 };
    int i;
    r[5] = cmd & 0x7Fu;
    r[6] = st;
    for (i = 0; i < 5; ++i) { r[7 + i] = (uint8_t)(v & 0x7Fu); v >>= 7; }
    (void)fm1_midi_send_port(port, r, sizeof r);
}

GD_COLD static int write_chunk(uint32_t off, const uint8_t *data, uint32_t len)
{
    const uint32_t end = rx_base + off + len;
    while (erased_to < end) {                             /* Sektoren erst beim Hineinschreiben loeschen */
        if (fm1_flash_erase(erased_to) != FM1_FLASH_OK) return -1;
        erased_to += FM1_FLASH_SECTOR_BYTES;
    }
    return fm1_flash_write(rx_base + off, data, len) == FM1_FLASH_OK ? 0 : -1;
}

GD_COLD static void handle(const uint8_t *m, unsigned n, unsigned port)
{
    const uint8_t cmd = m[4];
    if (cmd == 0x14) { reply(port, cmd, 0, set_space()); return; }
    if ((cmd == 0x11 || cmd == 0x17) && n >= 11) {
        const uint32_t total = u35(m + 5), base = cmd == 0x17 ? GD_CHAN_OFF : GD_SET_BASE, space = cmd == 0x17 && set_space() ? GD_CHAN_MAX : set_space();
        if (gd_state.seq.playing) { gd_app_message(&gd_state, "Erst STOP, dann senden"); reply(port, cmd, 3, 0); return; }
        if (total < 20u || total > space) { reply(port, cmd, 1, space); return; }
        if (cmd == 0x17) (void)gd_chan_pack_open(0);      /* wird gleich ueberschrieben */
        rx_total = total; rx_next = 0; rx_base = erased_to = base; receiving = 1; last_pct = -1;
        gd_app_message(&gd_state, "Klang empfangen...");
        reply(port, cmd, 0, 0);
        return;
    }
    if (cmd == 0x12 && n >= 11) {
        uint8_t raw[256];
        const uint32_t off = u35(m + 5);
        const unsigned enc = n - 11;                      /* zwischen Offset und F7 */
        unsigned i, k, len = 0;
        if (!receiving) { reply(port, cmd, 1, 0); return; }
        if (off != rx_next) { reply(port, cmd, 2, rx_next); return; }
        for (i = 0; i < enc; i += 8) {
            const uint8_t hi = m[10 + i];
            for (k = 1; k < 8 && i + k < enc && len < sizeof raw; ++k)
                raw[len++] = (uint8_t)(m[10 + i + k] | (((hi >> (k - 1)) & 1u) << 7));
        }
        if (!len || off + len > rx_total || write_chunk(off, raw, len)) { receiving = 0; reply(port, cmd, 1, off); return; }
        rx_next = off + len;
        {
            const int pct = (int)(rx_next / ((rx_total + 99u) / 100u));
            if (pct / 10 != last_pct / 10) {
                char t[32];
                gd_snprintf(t, sizeof t, "Klang %d %%", pct);
                gd_app_message(&gd_state, t);
                last_pct = pct;
            }
        }
        reply(port, cmd, 0, rx_next);
        return;
    }
    if (cmd == 0x13) {
        int k = -1;
        if (receiving && rx_next == rx_total) k = rx_base == GD_CHAN_OFF ? chan_open() : set_open(1);
        receiving = 0;
        gd_app_message(&gd_state, k < 0 ? "Klang defekt" : k ? "Presets geladen" : "Klang geladen");
        reply(port, cmd, k >= 0 ? 0 : 1, k >= 0 ? (uint32_t)k : 0u);
        return;
    }
    if (cmd == 0x15) {
        dump_len = 0;
        if (!gd_state.seq.playing && !gd_flash_busy()) {
            const int k = gd_preset_save(&gd_state.seq, gd_state.user, (int)sizeof gd_state.user);
            dump_len = k > 0 ? (uint32_t)k : 0u;
        }
        reply(port, cmd, dump_len ? 0 : 3, dump_len);
        return;
    }
    if (cmd == 0x16 && n >= 11) {
        uint8_t r[128] = { 0xF0, 0x7D, 0x47, 0x44, 0x7E };
        uint32_t off = u35(m + 5), end = off + 96u;
        unsigned k = 10;
        memcpy(r + 5, m + 5, 5);
        if (end > dump_len) end = dump_len;
        while (off < end) {
            const unsigned h = k++;
            unsigned b;
            for (b = 0; b < 7 && off < end; ++b, ++off) { r[h] |= (uint8_t)((gd_state.user[off] >> 7) << b); r[k++] = gd_state.user[off] & 0x7Fu; }
        }
        r[k++] = 0xF7;
        (void)fm1_midi_send_port(port, r, k);
        return;
    }
    if (cmd <= 0x04) reply(port, cmd, 1, 0);   /* altes Preset-Paket: nicht mehr unterstuetzt */
}

GD_COLD void gd_pack_poll(void)
{
    const unsigned n = in.length;
    if (!n) return;
    barrier();
    gd_render_hold(1);   /* aendert Presets und gd_state: Kern 1 kurz anhalten */
    handle(in.bytes, n, in.source);
    gd_render_hold(0);
    barrier();
    in.length = 0;
}
#else
/* Emulator: kein Nutzerspeicher - Empfang entfaellt (spart Platz fuer die Emulator-Umwege) */
void gd_pack_init(void) { }
void gd_pack_sysex(const uint8_t *m, size_t n) { (void)m; (void)n; }
void gd_pack_poll(void) { }
#endif
