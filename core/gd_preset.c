/* GrooveDeck FM-1 - Preset-Decoder.
   Binaerformat je Preset (Datensaetze, beendet mit 0):
     1 lo hi          Tempo * 10
     2 n              Pattern-Laenge (1..64)
     3 part nb b...   Step-Maske (Bit i = Step i), nb Bytes
     4 kp n b...      Keyboard-Noten (kp 0/1)
     5 kp n b...      Keyboard-Laengen in 16teln
     6 idlo idhi vlo vhi   Parameter: id < 64 global (GP_*), sonst 64 + part*PF_COUNT + Feld
     7 feld vlo vhi   (nur Kanal-Presets) Feld des gewaehlten Parts
   Wert: Bit 15 gesetzt -> Ganzzahl (v & 0x7FFF) - 16384, sonst v / 10000. */
#include "gd_preset.h"
#include "gd_math.h"
#include <string.h>

GD_COLD static float dec_val(unsigned v)
{
    if (v & 0x8000u) return (float)((int)(v & 0x7FFFu) - 16384);
    return (float)v / 10000.0f;
}

GD_COLD static void set_field(gd_engine *e, int part, int f, float v)
{
    int i;
    if (part < 0 || part >= GD_PARTS || f < 0 || f >= (e->keepNotes ? PF_A0 : PF_COUNT)) return;
    e->parts[part].p[f] = v;
    if (f == PF_CHORD_FORM) { /* Akkordform laedt die acht Notenabstaende (wie im Plugin-Editor) */
        const int form = gd_roundi(v);
        if (form >= 0 && form < GA_FORMS) {
            const int8_t *sl = gd_arp_form_slots(form);
            for (i = 0; i < GA_SLOTS; ++i) e->parts[part].p[PF_SLOT0 + i] = (float)sl[i];
        }
    }
}

/* Byte lesen ueber eine nicht eingebettete Funktion: verhindert, dass der Compiler das Weiterschalten des
   Lesezeigers mit dem Laden verschmilzt (Byte-Laden mit Register-Schrittweite, Befehl EEDE). Diese Form
   kennt der fm1-emulator nicht; der Decoder ist nicht zeitkritisch. */
#if defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
static unsigned rd8(const uint8_t *base, unsigned pos) { return base[pos]; }

/* TAKT-Tempo aus Songs mit einer aelteren Einteilung (siehe GD_BARSTEPS) in die heutige, klingt gleich */
GD_COLD static void bars_convert(float *q, int pm)
{
    float *bar = &q[pm ? PF_PMBAR : PF_MODBAR], *speed = &q[pm ? PF_PMSPEED : PF_MODSPEED];
    const int b = gd_roundi(*bar);
    int k;
    if (b != 1 && b != 2) return;
    if (b == 1) {   /* 1, 2, 4 .. 64 Viertel */
        k = gd_clampi((int)(*speed * 7.0f), 0, 6);
        k = k < 2 ? 3 + k : 4 + (1 << (k - 2));
    } else k = gd_clampi(gd_roundi(*speed * 68.0f), 0, 68);   /* 1/32, 1/16 .. 1/2, 1, 2 .. 64 Takte */
    if (!gd_mod_eg(q, pm)) *speed = (float)(k < 5 ? 2 * k + 1 : k + 6) / (float)GD_BARSTEPS;
    *bar = GD_BARMODE;
}

GD_COLD static int decode(gd_seq *s, const uint8_t *data, const uint8_t *end, int chanPart)
{
    gd_engine *e = s->eng;
    const unsigned len = (unsigned)(end - data);
    unsigned pos = 0;
    int i;
    while (pos < len && rd8(data, pos)) {
        const unsigned t = rd8(data, pos);
        const unsigned a = pos + 1 < len ? rd8(data, pos + 1) : 0;
        const unsigned b = pos + 2 < len ? rd8(data, pos + 2) : 0;
        switch (t) {
            case 1: if (!s->playing) e->g[GP_TEMPO] = (float)(a | (b << 8)) / 10.0f; pos += 3; break;
            case 2: if (!e->keepNotes) s->pat.patLen = gd_clampi((int)a, 1, GD_MAX_STEPS); pos += 2; break;
            case 3: {
                uint64_t m = 0;
                if (pos + 3 + b > len) return -1;
                for (i = 0; i < (int)b && i < 8; ++i) m |= (uint64_t)rd8(data, pos + 3 + (unsigned)i) << (8 * i);
                if (a < GD_PARTS && !e->keepNotes) s->pat.stepMask[a] = m;
                pos += 3 + b;
                break;
            }
            case 4:
            case 5: {
                const int kp = (int)(a & 1u);
                if (pos + 3 + b > len) return -1;
                for (i = 0; i < (int)b && i < GD_MAX_STEPS && !e->keepNotes; ++i) {
                    const uint8_t v = (uint8_t)rd8(data, pos + 3 + (unsigned)i);
                    if (t == 4) s->pat.kbdNote[kp][i] = v;
                    else s->pat.kbdLen[kp][i] = v;
                }
                pos += 3 + b;
                break;
            }
            case 6: {
                const int id = (int)(a | (b << 8));
                float v;
                if (pos + 5 > len) return -1;
                v = dec_val(rd8(data, pos + 3) | (rd8(data, pos + 4) << 8));
                if (id < GP_COUNT) { if (id < GP_DEVICE && id != GP_MASTERVOL) e->g[id] = v; }
                else if (id >= 64) set_field(e, (id - 64) / PF_COUNT, (id - 64) % PF_COUNT, v);
                pos += 5;
                break;
            }
            case 7:
                if (pos + 4 > len) return -1;
                set_field(e, chanPart, (int)a, dec_val(b | (rd8(data, pos + 3) << 8)));
                pos += 4;
                break;
            case 8: {   /* eigenes Arp-Muster: a = Kanal * 8 + Muster, b = Anzahl Steps, je 2 Byte */
                const int kp = (int)(a >> 3) & 1, st = (int)(a & 7u);
                if (pos + 3 + 2u * b > len) return -1;
                for (i = 0; i < (int)b && i < GA_STEPS && !e->keepNotes; ++i)
                    s->arp[kp].user[st][i] = (int16_t)(rd8(data, pos + 3 + 2u * (unsigned)i) | (rd8(data, pos + 4 + 2u * (unsigned)i) << 8));
                pos += 3 + 2u * b;
                break;
            }
            case 9:   /* Name: a = Laenge, dann die Zeichen */
                if (pos + 2 + a > len) return -1;
                for (i = 0; i < (int)a && i < (int)sizeof s->name - 1; ++i) s->name[i] = (char)rd8(data, pos + 2 + (unsigned)i);
                s->name[i] = 0;
                pos += 2 + a;
                break;
            case 10:  /* LFO 2: a = Kanal, b = Feld (L2_..), dann der Wert */
                if (pos + 5 > len) return -1;
                if (a < GD_PARTS && b < L2_COUNT) e->parts[a].l2->q[b] = dec_val(rd8(data, pos + 3) | (rd8(data, pos + 4) << 8));
                pos += 5;
                break;
            default: return -1; /* defekte Daten */
        }
    }
    for (i = 0; i < GD_PARTS; ++i) {
        bars_convert(e->parts[i].p, 0);
        bars_convert(e->parts[i].p, 1);
    }
    return 0;
}

/* ------------------------------------------------------------ Quellen */
#ifndef GD_PRESETS_MINI
#define GD_PRESETS_MINI 0
#endif
#if GD_PRESETS_MINI
#define GD_PRESET_MAX 128                     /* nur Kanal-Presets eingebaut */
#else
#define GD_PRESET_MAX 2048                     /* groesstes Song-Preset, gen_songs.py prueft das */
#endif
static uint8_t pbuf[GD_PRESET_MAX];
static const gd_preset_source *ext;
static int meta_idx = -1;
static gd_preset_meta meta_cache;

GD_COLD int gd_lz_extract(const uint8_t *src, unsigned srclen, unsigned off, unsigned len, uint8_t *dst)
{
    /* Format: Flagbyte (Bit 0 zuerst), je Bit 1 = Verweis 2 Byte ((Abstand-1)<<6 | (Laenge-3)), 0 = Literal */
    static uint8_t win[1024];
    unsigned in = 0, out = 0, flags = 0, nb = 0;
    const unsigned stop = off + len;
    while (out < stop) {
        if (!nb) { if (in >= srclen) return -1; flags = src[in++]; nb = 8; }
        if (flags & 1u) {
            unsigned v, d, l;
            if (in + 1 >= srclen) return -1;
            v = ((unsigned)src[in] << 8) | src[in + 1]; in += 2;
            d = (v >> 6) + 1; l = (v & 63u) + 3;
            if (d > out) return -1;
            while (l-- && out < stop) {
                const uint8_t c = win[(out - d) & 1023u];
                win[out & 1023u] = c;
                if (out >= off) dst[out - off] = c;
                ++out;
            }
        } else {
            uint8_t c;
            if (in >= srclen) return -1;
            c = src[in++];
            win[out & 1023u] = c;
            if (out >= off) dst[out - off] = c;
            ++out;
        }
        flags >>= 1; --nb;
    }
    return 0;
}

/* eingebaute Daten [off, end) nach pbuf; Laenge oder -1 */
GD_COLD static int builtin_bytes(unsigned off, unsigned end)
{
    unsigned i;
    if (end <= off || end > gd_preset_blob_size || end - off > GD_PRESET_MAX) return -1;
#if GD_PRESETS_MINI
    if (gd_lz_extract(gd_preset_blob, gd_preset_blob_packed, off, end - off, pbuf)) return -1;
#else
    for (i = 0; i < end - off; ++i) pbuf[i] = gd_preset_blob[off + i];
#endif
    (void)i;
    return (int)(end - off);
}

GD_COLD static unsigned song_end(int index)
{
    if (index + 1 < gd_num_presets) return gd_presets[index + 1].offset;
#if GD_PRESETS_MINI
    return 0;   /* keine Songs eingebaut */
#else
    return gd_num_chan_presets ? gd_chan_presets[0].offset : gd_preset_blob_size;
#endif
}

void gd_preset_set_external(const gd_preset_source *src) { ext = (src && src->count > 0) ? src : 0; meta_idx = -1; }
int gd_preset_external(void) { return ext != 0; }
int gd_preset_count(void) { return ext ? ext->count : gd_num_presets; }

GD_COLD const gd_preset_meta *gd_preset_meta_get(int index)
{
    int i;
    if (index == meta_idx) return &meta_cache;
    memset(&meta_cache, 0, sizeof meta_cache);
    meta_idx = -1;
    if (index < 0 || index >= gd_preset_count()) return &meta_cache;
    if (ext) {
        if (ext->meta(index, &meta_cache)) { memset(&meta_cache, 0, sizeof meta_cache); return &meta_cache; }
        meta_cache.name[sizeof meta_cache.name - 1] = 0;
    } else {
        meta_cache.genre = gd_presets[index].genre;
        meta_cache.sub = gd_presets[index].sub;
        for (i = 0; i < (int)sizeof meta_cache.name - 1 && gd_presets[index].name[i]; ++i) meta_cache.name[i] = gd_presets[index].name[i];
    }
    if (meta_cache.genre >= gd_num_genres) meta_cache.genre = 0;
    if (meta_cache.sub >= 5) meta_cache.sub = 0;
    meta_idx = index;
    return &meta_cache;
}

/* LFO-Ziel PITCH auf den freien PMOD legen (gleiche Raten und Tiefe, klingt gleich), der LFO wird frei:
   - Drums (kbd 0): Grundmodulation (Kick-/Tom-Huelle, Snare-Rauschen) steckte in aelteren Songs und in den
     Standardwerten der Datei im LFO
   - BS/LD (kbd 1, nur Werkspresets): war ein gleitendes Vibrato, seit es TRANSPOSE (Halbtonschritte) gibt PMOD */
GD_COLD static void pitch_lfo_to_pmod(gd_engine *e, int kbd)
{
    int p;
    for (p = kbd ? GD_KBD1 : 0; p <= (kbd ? GD_KBD2 : 8); ++p) {
        float *q = e->parts[p].p;
        const int t = gd_roundi(q[PF_MODTYPE]), noise = q[PF_MODNOISE] > 0.5f, sine = !noise && q[PF_MODSINE] > 0.5f;
        if (gd_roundi(q[PF_MODDEST]) != 0 || q[PF_MODSYNC] > 0.5f || gd_absf(q[PF_MODDEPTH] - 0.5f) <= 0.0005f || gd_absf(q[PF_PMDEPTH] - 0.5f) > 0.0005f) continue;
        if (!kbd && (q[PF_LFOON] < 0.5f || (!noise && (sine || t < 4) && q[PF_MODLOOP] < 0.5f))) continue;   /* aus bzw. einmaliger Verlauf */
        q[PF_PMTYPE] = sine ? 6.0f : (noise ? 5.0f : (float)(t > 4 ? 4 : t));
        q[PF_PMDEPTH] = q[PF_MODDEPTH]; q[PF_PMSPEED] = q[PF_MODSPEED];
        q[PF_PMBAR] = q[PF_MODBAR]; q[PF_PMLOOP] = q[PF_MODLOOP];
        q[PF_MODDEPTH] = 0.5f;
        if (!kbd) { q[PF_MODTYPE] = 2.0f; q[PF_MODNOISE] = q[PF_MODSINE] = 0.0f; }   /* freier LFO: TRI */
    }
}

GD_COLD void gd_preset_free_lfo(gd_engine *e) { pitch_lfo_to_pmod(e, 0); gd_engine_update(e); }

/* ------------------------------------------------------------ FADE */
/* Reihenfolge: die letzten beiden (Tiefe von LFO 1 und LFO 2) haengen vom Ziel ab, siehe fade_kind */
static const uint8_t fadeP[GD_FADE_N - 1] = {
    PF_PITCH, PF_CUTOFF, PF_RESO, PF_EGINT, PF_LEVEL, PF_PAN, PF_EGTIME, PF_DUCK, PF_LOWBOOST, PF_OSC2P, PF_OSCBAL, PF_AMPDECAY,
    PF_FLTTRACK, PF_FLTFM, PF_ACCDECAY, PF_ACCSWEEP, PF_OVERDRIVE, PF_TUBE, PF_ARP_GATE, PF_ARP_ACCENT, PF_PW, PF_PMDEPTH, PF_MODDEPTH };
static const uint8_t fadeG[] = { GP_TUBEMASTER, GP_GOODAMT, GP_LEVELMAX, GP_FX1_E1, GP_FX1_E2, GP_FX2_E1, GP_FX2_E2, GP_FX3_E1, GP_FX3_E2 };
#define FADE_GLOB (GD_FADE_ROWS - 1)
#define FADE_G1 3                /* ab hier Effektparameter */
#define FADE_K (GD_FADE_N - 2)   /* ab hier LFO-Tiefen */
#define FADE_PW (GD_FADE_N - 4)  /* bei Drums QUELLE: wechselt sofort */
#define FADE_FN __attribute__((noinline)) GD_COLD static

FADE_FN int fade_part(int row) { return row < 9 ? row : row + 5; }
FADE_FN float *fade_ptr(gd_engine *e, int row, int i)
{
    gd_part *P = &e->parts[fade_part(row)];
    if (row == FADE_GLOB) return i < (int)sizeof fadeG ? &e->g[fadeG[i]] : 0;
    return i > FADE_K ? &P->l2->q[L2_DEPTH] : &P->p[fadeP[i]];
}
FADE_FN void fade_put(gd_seq *s, int row, int i)
{
    const float *p = fade_ptr(s->eng, row, i);
    if (p) s->fadeT[row][i] = (uint16_t)gd_roundi(*p * 10000.0f);
}
/* Wovon die Bedeutung des Werts abhaengt: Effekttyp, LFO-Ziel (0: nichts) */
FADE_FN int fade_kind(const gd_engine *e, int row, int i)
{
    const gd_part *P = &e->parts[fade_part(row)];
    if (row == FADE_GLOB) return i < FADE_G1 ? 0 : (int)e->g[GP_FX1_TYPE + 3 * ((i - FADE_G1) >> 1)];
    return i < FADE_K ? 0 : (int)(i > FADE_K ? P->l2->q[L2_DEST] : P->p[PF_MODDEST]);
}

/* vor dem Laden: bisherige Werte merken (Zeilen a..b). 0: keine Blende */
FADE_FN int fade_save(gd_seq *s, int a, int b)
{
    int i;
    if (!s->playing || s->eng->g[GP_FADE] < 0.5f) return 0;
    if (!s->fadeOn) { a = 0; b = FADE_GLOB; }
    for (; a <= b; ++a)
        for (i = 0; i < GD_FADE_N; ++i) {
            fade_put(s, a, i);
            if (a < FADE_GLOB || i < (int)sizeof fadeG) s->fadeK[a][i] = (uint8_t)fade_kind(s->eng, a, i);
        }
    return 1;
}

/* nach dem Laden: neue Werte werden Ziele, die gemerkten wieder aktuell */
FADE_FN void fade_start(gd_seq *s, int a, int b)
{
    gd_engine *e = s->eng;
    int i;
    for (; a <= b; ++a)
        for (i = 0; i < GD_FADE_N; ++i) {
            float *p = fade_ptr(e, a, i), old;
            int now;
            if (!p) break;
            old = (float)s->fadeT[a][i] / 10000.0f;
            now = fade_kind(e, a, i);
            fade_put(s, a, i);
            if (a == FADE_GLOB) { if (now != s->fadeK[a][i]) continue; }          /* anderer Effekt: gleich der neue Wert */
            else if (i == FADE_PW && a < 9) continue;
            else if (i >= FADE_K) {
                if (a > 8 && !now) continue;                                      /* TRANSPOSE: keine falschen Toene unterwegs */
                if (now != s->fadeK[a][i]) old = 0.5f;                            /* anderes LFO-Ziel: von 0 an einblenden */
            }
            *p = old;
        }
    gd_pat_bars = (float)s->pat.patLen * 0.0625f;
    s->fadeLeft = 4.0f / gd_bar_rate(gd_roundi(e->g[GP_FADE]) - 1);
    s->fadeOn = 1;
}

GD_COLD void gd_fade_touch(gd_seq *s, const float *p)
{
    int r, i;
    for (r = 0; r < GD_FADE_ROWS; ++r)
        for (i = 0; i < GD_FADE_N; ++i) if (fade_ptr(s->eng, r, i) == p) fade_put(s, r, i);
}

/* jeden zweiten Block eine Zeile, alle nach 24 Bloecken (17 ms): Schritt = Anteil der verstrichenen an der restlichen Zeit */
GD_COLD void gd_fade_tick(gd_seq *s, float inc)
{
    const float dt = 2.0f * (float)GD_FADE_ROWS * inc;
    const int row = s->fadePos >> 1;
    float f = 1.0f;
    int i;
    if (!s->playing && s->fadeLeft > 0.0f) s->fadeLeft = 0.0f;   /* STOP: gleich fertig */
    if (s->fadeLeft > 0.0f) f = dt / (s->fadeLeft + dt);
    s->fadeLeft -= inc;
    if (++s->fadePos >= 2 * GD_FADE_ROWS) s->fadePos = 0;
    if (s->fadePos & 1) return;
    for (i = 0; i < GD_FADE_N; ++i) {
        float *p = fade_ptr(s->eng, row, i), t;
        if (!p) break;
        t = (float)s->fadeT[row][i] / 10000.0f;
        *p = f < 1.0f ? *p + f * (t - *p) : t;
    }
    if (row == FADE_GLOB) gd_engine_update_global(s->eng);
    else gd_engine_update_part(s->eng, fade_part(row));
    if (s->fadeLeft < -dt) s->fadeOn = 0;
}

GD_COLD static int load_begin(gd_seq *s)
{
    gd_engine *e = s->eng;
    const float bpm = e->g[GP_TEMPO];
    const int fd = fade_save(s, 0, FADE_GLOB);
    e->keepNotes = s->playing && e->g[GP_SOUND] > 0.5f;
    if (!fd) {
        s->fadeOn = 0;
        if (!e->keepNotes) gd_seq_panic(s);   /* mit FADE klingen die Noten weiter */
    }
    gd_engine_reset_patch(e);
    if (s->playing) e->g[GP_TEMPO] = bpm;     /* bei PLAY bleibt das Tempo */
    if (!e->keepNotes) { gd_pattern_clear(&s->pat); gd_seq_arp_user_reset(s); }
    return fd;
}

GD_COLD static void load_end(gd_seq *s, int fd)
{
    s->eng->keepNotes = 0;
    if (fd) fade_start(s, 0, FADE_GLOB);
    gd_engine_update(s->eng);
}

GD_COLD int gd_preset_load(gd_seq *s, int index)
{
    int r, n, fd;
    if (index < 0 || index >= gd_preset_count()) return -1;
    n = ext ? ext->read(index, pbuf, GD_PRESET_MAX) : builtin_bytes(gd_presets[index].offset, song_end(index));
    if (n <= 0) return -1;
    fd = load_begin(s);
    r = decode(s, pbuf, pbuf + n, -1);
    strncpy(s->name, gd_preset_meta_get(index)->name, sizeof s->name - 1);
    s->name[sizeof s->name - 1] = 0;
    pitch_lfo_to_pmod(s->eng, 0);
    pitch_lfo_to_pmod(s->eng, 1);
    load_end(s, fd);
    return r;
}

GD_COLD int gd_chan_preset_cat(int part)
{
    if (part == 8) return 7;   /* Drum7B: Becken */
    return part;
}

GD_COLD const char *gd_chan_preset_name(int index)
{
#if GD_PRESETS_MINI
    const char *p = gd_chan_names;
    while (index-- > 0) while (*p++) {}
    return p;
#else
    return gd_chan_presets[index].name;
#endif
}

#if GD_PRESETS_MINI
GD_COLD int gd_chan_preset_count(int part) { return gd_num_chan_presets ? gd_chan_counts[gd_chan_preset_cat(part)] : 0; }

GD_COLD int gd_chan_preset_nth(int part, int n)
{
    int c = gd_chan_preset_cat(part);
    if (n < 0 || n >= gd_chan_preset_count(part)) return -1;
    while (--c >= 0) n += gd_chan_counts[c];
    return n;
}
#else
GD_COLD int gd_chan_preset_count(int part)
{
    const int cat = gd_chan_preset_cat(part);
    int i, n = 0;
    for (i = 0; i < gd_num_chan_presets; ++i) if (gd_chan_presets[i].part == cat) ++n;
    return n;
}

GD_COLD int gd_chan_preset_nth(int part, int n)
{
    const int cat = gd_chan_preset_cat(part);
    int i;
    for (i = 0; i < gd_num_chan_presets; ++i)
        if (gd_chan_presets[i].part == cat && n-- == 0) return i;
    return -1;
}
#endif

GD_COLD int gd_chan_preset_apply(gd_seq *s, int part, int index)
{
    /* Karten 1-5 auf Standard: Regler ohne Level/Pan/FX/Roll/Motion, alle Extras ausser Low Boost, Quelle */
    static const int ctl[] = { PF_START, PF_REVERSE, PF_PITCH, PF_FTYPE, PF_CUTOFF, PF_RESO, PF_EGINT, PF_EGTIME,
                               PF_AMPEG, PF_MODTYPE, PF_MODDEPTH, PF_MODSPEED, PF_MODDEST, PF_MODSYNC };
    gd_engine *e = s->eng;
    const int row = part > 8 ? part - 5 : part;
    unsigned i;
    int r, fd;
    if (index < 0 || index >= gd_num_chan_presets || part < 0 || part >= GD_PARTS || part == GD_ACCENT) return -1;
    fd = fade_save(s, row, row);
    for (i = 0; i < sizeof ctl / sizeof ctl[0]; ++i) e->parts[part].p[ctl[i]] = gd_part_default(part, ctl[i]);
    for (i = PF_X0; i < PF_SRC; ++i) if ((int)i != PF_LOWBOOST) e->parts[part].p[i] = gd_part_default(part, (int)i);
    e->parts[part].p[PF_SRC] = gd_part_default(part, PF_SRC);
    for (i = 0; i < L2_COUNT; ++i) e->parts[part].l2->q[i] = gd_l2_default((int)i);
    pitch_lfo_to_pmod(e, 0);   /* Grundmodulation auf dem PMOD; das Preset aendert nur, was abweicht */
    {
#if GD_PRESETS_MINI
        unsigned end = 0;
        int n;
        for (i = 0; (int)i <= index; ++i) end += gd_chan_presets[i].len;
        n = builtin_bytes(end - gd_chan_presets[index].len, end);
#else
        const unsigned end = index + 1 < gd_num_chan_presets ? gd_chan_presets[index + 1].offset : gd_preset_blob_size;
        const int n = builtin_bytes(gd_chan_presets[index].offset, end);
#endif
        if (n <= 0) return -1;
        r = decode(s, pbuf, pbuf + n, part);
    }
    pitch_lfo_to_pmod(e, 1);
    if (fd) fade_start(s, row, row);
    gd_engine_update(e);
    return r;
}

/* ------------------------------------------------------------ Sichern */
GD_COLD static int put(uint8_t *buf, int cap, int *n, const uint8_t *src, int len)
{
    int i;
    if (*n + len > cap) return -1;
    for (i = 0; i < len; ++i) buf[*n + i] = src[i];
    *n += len;
    return 0;
}

GD_COLD static unsigned enc_val(float v)
{
    const int iv = gd_roundi(v);
    if ((float)iv == v && iv >= -16384 && iv <= 16383) return 0x8000u | (unsigned)(iv + 16384);
    return (unsigned)gd_clampi(gd_roundi(v * 10000.0f), 0, 0x7FFF);
}

GD_COLD static int put_val(uint8_t *buf, int cap, int *n, int type, int id, float v)
{
    const unsigned e = enc_val(v);
    uint8_t r[5];
    r[0] = (uint8_t)type; r[1] = (uint8_t)(id & 255); r[2] = (uint8_t)(id >> 8); r[3] = (uint8_t)(e & 255); r[4] = (uint8_t)(e >> 8);
    return put(buf, cap, n, r, 5);
}

GD_COLD static int put_param(uint8_t *buf, int cap, int *n, int id, float v) { return put_val(buf, cap, n, 6, id, v); }

GD_COLD int gd_preset_save(const gd_seq *s, uint8_t *buf, int cap)
{
    const gd_engine *e = s->eng;
    int n = 0, p, f, i, k;
    uint8_t r[3 + GD_MAX_STEPS];
    const int t = gd_roundi(e->g[GP_TEMPO] * 10.0f);
    r[0] = 1; r[1] = (uint8_t)(t & 255); r[2] = (uint8_t)(t >> 8);
    if (put(buf, cap, &n, r, 3)) return -1;
    r[0] = 2; r[1] = (uint8_t)s->pat.patLen;
    if (put(buf, cap, &n, r, 2)) return -1;
    for (p = 0; p < GD_PARTS; ++p) {
        if (!s->pat.stepMask[p]) continue;
        r[0] = 3; r[1] = (uint8_t)p; r[2] = 8;
        for (i = 0; i < 8; ++i) r[3 + i] = (uint8_t)(s->pat.stepMask[p] >> (8 * i));
        if (put(buf, cap, &n, r, 11)) return -1;
    }
    for (k = 0; k < 2; ++k) {
        const int pl = s->pat.patLen;
        r[0] = 4; r[1] = (uint8_t)k; r[2] = (uint8_t)pl;
        for (i = 0; i < pl; ++i) r[3 + i] = s->pat.kbdNote[k][i];
        if (put(buf, cap, &n, r, 3 + pl)) return -1;
        r[0] = 5;
        for (i = 0; i < pl; ++i) r[3 + i] = s->pat.kbdLen[k][i];
        if (put(buf, cap, &n, r, 3 + pl)) return -1;
    }
    for (f = 1; f < GP_DEVICE; ++f)
        if (f != GP_MASTERVOL && e->g[f] != gd_global_default(f) && put_param(buf, cap, &n, f, e->g[f])) return -1;
    for (p = 0; p < GD_PARTS; ++p)
        for (f = 0; f < PF_COUNT; ++f) {
            if (f == PF_CHORD_FORM) continue;    /* Form zuletzt: setzt sonst die Slots zurueck */
            if (e->parts[p].p[f] != gd_part_default(p, f) && put_param(buf, cap, &n, 64 + p * PF_COUNT + f, e->parts[p].p[f])) return -1;
        }
    for (p = 0; p <= GD_KBD2; ++p) { /* Form vor den Slots wiederherstellen: erst Form, dann Slots erneut */
        const int f = PF_CHORD_FORM;
        if (e->parts[p].p[f] != gd_part_default(p, f)) {
            if (put_param(buf, cap, &n, 64 + p * PF_COUNT + f, e->parts[p].p[f])) return -1;
            for (i = 0; i < 8; ++i)
                if (put_param(buf, cap, &n, 64 + p * PF_COUNT + PF_SLOT0 + i, e->parts[p].p[PF_SLOT0 + i])) return -1;
        }
    }
    for (p = 0; p <= GD_KBD2; ++p)   /* LFO 2 */
        for (f = 0; f < L2_COUNT && (p <= 8 || gd_is_kbd(p)); ++f)
            if (e->parts[p].l2->q[f] != gd_l2_default(f) && put_val(buf, cap, &n, 10, p | (f << 8), e->parts[p].l2->q[f])) return -1;
    for (k = 0; k < 2; ++k) {   /* eigene Arp-Muster, nur wenn von der Voreinstellung abweichend */
        int u;
        for (u = 0; u < GA_USER_STYLES; ++u) {
            int diff = 0;
            for (i = 0; i < GA_STEPS; ++i) if (s->arp[k].user[u][i] != gd_arp_style_code(12, i)) diff = 1;
            if (!diff) continue;
            r[0] = 8; r[1] = (uint8_t)(k * 8 + u); r[2] = GA_STEPS;
            for (i = 0; i < GA_STEPS; ++i) { r[3 + 2 * i] = (uint8_t)(s->arp[k].user[u][i] & 255); r[4 + 2 * i] = (uint8_t)((uint16_t)s->arp[k].user[u][i] >> 8); }
            if (put(buf, cap, &n, r, 3 + 2 * GA_STEPS)) return -1;
        }
    }
    if (s->name[0]) {   /* Name */
        const int nl = (int)strlen(s->name);
        r[0] = 9; r[1] = (uint8_t)nl;
        memcpy(r + 2, s->name, (size_t)nl);
        if (put(buf, cap, &n, r, 2 + nl)) return -1;
    }
    if (n + 1 > cap) return -1;
    buf[n++] = 0;
    return n;
}

GD_COLD int gd_preset_load_data(gd_seq *s, const uint8_t *data, int len)
{
    int r, fd;
    if (!data || len <= 0) return -1;
    fd = load_begin(s);
    s->name[0] = 0;
    r = decode(s, data, data + len, -1);
    pitch_lfo_to_pmod(s->eng, 0);
    load_end(s, fd);
    return r;
}
