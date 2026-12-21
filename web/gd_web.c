/* GrooveDeck FM-1 - Browser-Fassung des Bedienfelds (WebAssembly). Dieselbe Kern-Software wie gd_panel und
   die Firmware; Zeichnen und Bedienung aus host/gd_panel_draw.c. Die Webseite (web/index.template.html)
   ruft die exportierten Funktionen auf: Ton blockweise, Bild als ARGB-Puffer, Eingaben als Ereignisse. */
#include "gd_panel_draw.h"
#include "gd_preset.h"
#include <string.h>

#define EXPORT __attribute__((visibility("default")))

static float outL[4096], outR[4096];

EXPORT void web_init(float sampleRate) { gd_app_init(&app, sampleRate); layout(); gd_app_set_battery(&app, 100, 1); }
EXPORT uint32_t *web_pixels(void) { return px; }
EXPORT int web_width(void) { return PW; }
EXPORT int web_height(void) { return PH; }
EXPORT float *web_left(void) { return outL; }
EXPORT float *web_right(void) { return outR; }

/* n Stereo-Samples (<= 4096) in outL/outR rechnen; MIDI-Ausgang verwerfen */
EXPORT void web_audio(int n)
{
    uint8_t mo[64];
    int done = 0;
    if (n > 4096) n = 4096;
    while (done < n) {
        const int c = n - done < 64 ? n - done : 64;
        gd_app_audio(&app, outL + done, outR + done, c);
        done += c;
    }
    while (gd_app_midi_out_read(&app, mo, sizeof mo) > 0) { }
}
EXPORT void web_tick(int ms) { gd_app_tick(&app, ms); }
EXPORT void web_draw(void) { draw_panel(app.audioMs); }

/* Eingaben */
EXPORT int web_hit(int x, int y) { return hit(x, y); }
EXPORT int web_kind(int i) { return i >= 0 && i < nctl ? ctl[i].kind : -1; }
EXPORT int web_id(int i) { return i >= 0 && i < nctl ? ctl[i].id : -1; }
EXPORT void web_press(int i, int down) { if (i >= 0 && i < nctl) press(i, down); }
EXPORT void web_hold(int i, int down) { if (i >= 0 && i < nctl) pressed[i] = down; }   /* Regler: nur Optik */
EXPORT void web_turn(int enc, int delta) { turn(enc, delta); }
EXPORT float web_master(void) { return master; }
EXPORT void web_set_master(float v) { set_master(v); }
EXPORT int web_find_white(int n) { return find(C_KEY, gd_white_key(n)); }
EXPORT int web_find_black(int n) { return find(C_KEY, gd_black_key(n)); }
EXPORT int web_find_button(int b) { return find(C_BTN, b); }

/* MIDI vom Geraet: nicht zugeordnete Nachrichten (Clock, Start/Stop, Noten auf anderen Kanaelen) an den Kern */
static gd_midi midiIn;
EXPORT int web_find(int kind, int id) { return find(kind, id); }
EXPORT void web_midi_byte(int b) { gd_midi_byte(&midiIn, &app, (uint8_t)b); }

/* ---------------------------------------------------------------- Klang-Satz fuers Geraet
   Preset (wie SAVE) plus vorgerechnete Drum-Stimmen (gd_kit_build). Vorher wird das Preset hier neu geladen,
   damit die Parameter genau denen entsprechen, die das Geraet nach dem Laden hat (Schluessel des Kits).
   Format: 5 x u32 (magic "GDS1", total, presetLen, kitOff, kitLen), Preset ab 20, Kit ab kitOff. */
static gd_engine bakeTmp;
static uint8_t setBuf[1u << 21];
EXPORT uint8_t *web_set_ptr(void) { return setBuf; }
EXPORT int web_set_build(int cap)
{
    uint32_t h[5];
    int plen, koff, klen = 0;
    if (cap > (int)sizeof setBuf) cap = (int)sizeof setBuf;
    plen = gd_preset_save(&app.seq, setBuf + 20, 4096);
    if (plen <= 0 || 20 + plen + 4 > cap) return -1;
    if (gd_preset_load_data(&app.seq, setBuf + 20, plen) != 0) return -2;
    gd_engine_update(&app.eng);
    koff = (20 + plen + 3) & ~3;
    if (app.eng.sr == 44100.0f) {   /* das Geraet rechnet mit 44,1 kHz */
        /* nur Parts und Anschlaege, die das Pattern spielt (Akzent-Spur), damit der Satz in den Nutzerspeicher passt */
        const gd_pattern *pt = &app.seq.pat;
        const int len = pt->patLen < 1 ? 1 : (pt->patLen > GD_MAX_STEPS ? GD_MAX_STEPS : pt->patLen);
        const uint64_t lm = len >= 64 ? ~(uint64_t)0 : (((uint64_t)1 << len) - 1u), acc = pt->stepMask[GD_ACCENT] & lm;
        uint32_t used = 0;
        int p;
        for (p = 0; p < 12; ++p) {
            const uint64_t st = pt->stepMask[p] & lm;
            if (st & ~acc) used |= 1u << (2 * p);
            if (st & acc) used |= 2u << (2 * p);
        }
        klen = gd_kit_build(&bakeTmp, &app.eng, setBuf + koff, cap - koff, used);
        if (klen < 0) klen = 0;
    }
    h[0] = 0x31534447u; h[1] = (uint32_t)(koff + klen); h[2] = (uint32_t)plen; h[3] = (uint32_t)koff; h[4] = (uint32_t)klen;
    memcpy(setBuf, h, sizeof h);
    return koff + klen;
}
EXPORT int web_set_kit_count(void) { const uint32_t *h = (const uint32_t *)setBuf; return h[4] ? (int)((const gd_kit_head *)(setBuf + h[3]))->count : 0; }

/* Stand als Datei bzw. vom Geraet geholt (SysEx 0x15/0x16): reine Preset-Daten in setBuf */
EXPORT int web_state_save(void) { return gd_preset_save(&app.seq, setBuf, 4096); }
EXPORT int web_state_load(int len)
{
    static uint8_t keep[4096];
    const int old = gd_preset_save(&app.seq, keep, (int)sizeof keep);
    int r = -1;
    if (len > 0 && len <= 4096) r = gd_preset_load_data(&app.seq, setBuf, len);
    if (r != 0 && old > 0) gd_preset_load_data(&app.seq, keep, old);   /* defekte Daten: bisherigen Stand behalten */
    gd_engine_update(&app.eng);
    app.dirty = 1;
    ++app.uiStamp;
    return r;
}
EXPORT const char *web_state_name(void) { return app.seq.name; }

/* ---------------------------------------------------------------- Demo-Songs (tools/demo_acid.c -> gd_demo.h) */
#include "gd_demo.h"
EXPORT int web_demo_count(void) { return (int)(sizeof gd_demo_len / sizeof gd_demo_len[0]); }
EXPORT int web_demo_load(int i)
{
    if (i < 0 || i >= web_demo_count()) return -1;
    if (gd_preset_load_data(&app.seq, gd_demo_data[i], (int)gd_demo_len[i]) != 0) return -2;
    gd_engine_update(&app.eng);
    app.dirty = 1;
    ++app.uiStamp;
    return 0;
}

/* ---------------------------------------------------------------- Editor fuer eigene Arp-Muster und Akkorde
   (werden mit "Klang aufs FM-1 senden" uebertragen: Muster als Preset-Datensatz 8, Akkord als Kanalwerte) */
EXPORT int web_arp_user_get(int kp, int st, int i) { return app.seq.arp[kp & 1].user[st & 7][i & 15]; }
EXPORT void web_arp_user_set(int kp, int st, int i, int code) { app.seq.arp[kp & 1].user[st & 7][i & 15] = (int16_t)code; app.dirty = 1; }
EXPORT float web_part_get(int part, int f) { return part >= 0 && part < GD_PARTS && f >= 0 && f < PF_COUNT ? app.eng.parts[part].p[f] : 0.0f; }
EXPORT void web_part_set(int part, int f, float v)
{
    if (part < 0 || part >= GD_PARTS || f < 0 || f >= PF_COUNT) return;
    app.eng.parts[part].p[f] = v;
    app.dirty = 1;
    gd_engine_update(&app.eng);
    ++app.uiStamp;
}
/* Konstanten fuer die Seite: 0 PF_SLOT0, 1 PF_CHORD_LEN, 2 PF_CHORD_FORM, 3 PF_ARP_STYLE, 4 GA_FORMS (= Eigen),
   5 GD_KBD1, 6 PF_ARP_ON, 7 PF_CHORD_ON, 8 GA_FACTORY (erstes User-Muster) */
EXPORT int web_const(int id)
{
    static const int c[9] = { PF_SLOT0, PF_CHORD_LEN, PF_CHORD_FORM, PF_ARP_STYLE, GA_FORMS, GD_KBD1, PF_ARP_ON, PF_CHORD_ON, GA_FACTORY };
    return id >= 0 && id < 9 ? c[id] : -1;
}
