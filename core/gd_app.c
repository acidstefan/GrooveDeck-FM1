/* GrooveDeck FM-1 - Bedienlogik: Seiten, Regler, Tastatur, Step-Eingabe, Live-Aufnahme, Speichern. */
#include "gd_app.h"
#include "gd_fmt.h"
#include "gd_ui_params.h"
#include "gd_math.h"
#include <string.h>

/* ------------------------------------------------------------ Ereignisse */
static void post(gd_app *a, int type, int x, int y)
{
    const unsigned w = a->qw, next = (w + 1u) % GD_EVQ;
    if (next == a->qr) return; /* voll: Ereignis verwerfen */
    a->q[w].type = (uint8_t)type;
    a->q[w].a = (uint8_t)x;
    a->q[w].b = (int16_t)y;
    a->qw = next;
}
void gd_app_post_key(gd_app *a, int key, int down) { post(a, EV_KEY, key, down); }
void gd_app_post_button(gd_app *a, int btn, int down) { post(a, EV_BTN, btn, down); }
void gd_app_post_encoder(gd_app *a, int enc, int delta) { post(a, EV_ENC, enc, delta); }
void gd_app_post_master(gd_app *a, float v01) { post(a, EV_MASTER, 0, gd_roundi(gd_clampf(v01, 0.0f, 1.0f) * 1000.0f)); }

GD_COLD static void message(gd_app *a, const char *m)
{
    strncpy(a->msg, m, sizeof a->msg - 1);
    a->msg[sizeof a->msg - 1] = 0;
    a->msgMs = 1500;
    ++a->uiStamp;   /* sonst erscheint die Meldung im Stillstand erst beim naechsten Neuzeichnen */
}

GD_COLD void gd_app_tick(gd_app *a, int ms)
{
    if (a->msgMs > 0) { a->msgMs -= ms; if (a->msgMs <= 0) { a->msgMs = 0; ++a->uiStamp; } }
}

#if defined(GD_PRESETS_MINI) && GD_PRESETS_MINI   /* Geraet: PRESETS blaettert durch U01-U16 */
#define GD_SLOT_BROWSE 1
#else
#define GD_SLOT_BROWSE 0
#endif
#if !GD_SLOT_BROWSE
static void load_preset(gd_app *a, int idx)
{
    char m[40];
    const int playing = a->seq.playing;
    if (idx < 0) idx = gd_preset_count() - 1;
    if (idx >= gd_preset_count()) idx = 0;
    a->preset = idx;
    a->presetSel = idx;
    gd_preset_load(&a->seq, idx);
    a->seq.playing = playing;
    memset(a->chanSel, 0xff, sizeof a->chanSel);
    a->stepPage = 0;
    a->dirty = 0;
    gd_snprintf(m, sizeof m, "%03d %s", idx + 1, gd_preset_meta_get(idx)->name);
    message(a, m);
}
#endif

GD_COLD void gd_app_init(gd_app *a, float sampleRate)
{
    int i;
    memset(a, 0, sizeof *a);
    gd_engine_init(&a->eng, sampleRate);
    gd_seq_init(&a->seq, &a->eng);
    for (i = 0; i < GD_KEYS; ++i) { a->keyNote[i] = -1; a->keyPart[i] = -1; }
    a->lastNote[0] = 36;
    a->lastNote[1] = 60;
    a->part = 0;
    a->stepMode = 1;
    a->heldStep = -1;
    a->battery = -1;
#if GD_SLOT_BROWSE
    gd_preset_free_lfo(&a->eng);
    a->presetSel = -1;   /* Stand kommt aus dem Speicher (project.c) */
#else
    load_preset(a, 0);
#endif
    a->msgMs = 0;
}

void gd_app_message(gd_app *a, const char *m) { message(a, m); }

GD_COLD int gd_app_load_user(gd_app *a, const uint8_t *data, int len)
{
    if (len <= 0 || len > (int)sizeof a->user) return -1;
    memcpy(a->user, data, (size_t)len);
    a->userLen = len;
    a->userValid = 1;
    return 0;
}

/* --------------------------------------------------------------- Parameter */
static int on_l2(const gd_app *a) { return a->page == PG_LFO && a->sub >= 2 && a->part != GD_ACCENT; }

GD_COLD float *gd_ui_q(const gd_app *a)
{
    static float t[PF_LFOTOP];   /* nur die Felder von LFO 1 (und bis dahin) werden auf diesen Seiten gelesen */
    const gd_part *P = &a->eng.parts[a->part];
    int i;
    if (!on_l2(a)) return (float *)P->p;
    for (i = 0; i < L2_COUNT; ++i) t[gd_l2_field[i]] = P->l2->q[i];
    return t;
}
/* auf den Seiten von LFO 2: geaenderte Werte zurueckschreiben */
GD_COLD static void l2_store(gd_app *a, const float *q)
{
    int i;
    if (on_l2(a)) for (i = 0; i < L2_COUNT; ++i) a->eng.parts[a->part].l2->q[i] = q[gd_l2_field[i]];
}

GD_COLD static float *pref(gd_app *a, const gd_pdesc *d)
{
    if (d->scope == SC_GLOBAL) return &a->eng.g[d->field];
    if (d->scope == SC_PART) return &gd_ui_q(a)[d->field];
    return 0;
}

GD_COLD float gd_param_value(const gd_app *a, const gd_pdesc *d)
{
    switch (d->scope) {
        case SC_GLOBAL: return a->eng.g[d->field];
        case SC_PART: return gd_ui_q(a)[d->field];
        case SC_PATLEN: return (float)a->seq.pat.patLen;
        case SC_CHAN: return (float)a->chanSel[a->part];
        case SC_TRANSP: return (float)a->transpose;
        case SC_MODE: {   /* LFO zusaetzlich 4/5: BPM SYNC (ohne TAKT) */
            const float *q = gd_ui_q(a);
            const int bar = q[d->field] > 0.5f, loop = q[d->field + 1] > 0.5f;
            return (float)(d->field == PF_MODBAR && !bar && q[PF_MODSYNC] > 0.5f ? 4 + loop : bar * 2 + loop);
        }
        case SC_LTYPE: {
            const float *q = gd_ui_q(a);
            return q[PF_MODNOISE] > 0.5f ? 5.0f : (q[PF_MODSINE] > 0.5f ? 6.0f : q[PF_MODTYPE]);
        }
        default: return 0.0f;
    }
}

GD_COLD static void param_change(gd_app *a, const gd_pdesc *d, int delta)
{
    float v = gd_param_value(a, d);
    a->dirty = 1;
    if (d->unit == U_MODSPD && d->field == PF_PMSPEED && !gd_mod_eg(gd_ui_q(a), 1)) {
        /* eine Folge aus Takten und Hz; schnelles Drehen haelt an der Grenze an, langsames geht hinueber */
        float *q = gd_ui_q(a);
        const int k = gd_pmod_step(q), bar = k <= GD_BARTOP;
        int n = gd_clampi(k + delta, 0, GD_BARTOP + 101);
        if ((n <= GD_BARTOP) != bar && (delta > 1 || delta < -1)) n = bar ? GD_BARTOP : GD_BARTOP + 1;
        q[PF_PMBAR] = n <= GD_BARTOP ? GD_BARMODE : 0.0f;
        if (n <= GD_BARTOP) v = (float)n / (float)GD_BARSTEPS;
        else if (bar) v = 0.0f;
        else v = gd_clampf(v + 0.01f * (float)(n - k), 0.0f, 1.0f);
    } else if (d->unit == U_MODSPD && gd_mod_bars(gd_ui_q(a), d->field == PF_PMSPEED))   /* Takte: eine Stufe je Raste */
        v = (float)gd_clampi(gd_bar_step(v) + delta, 0, GD_BARTOP) / (float)GD_BARSTEPS;
    else if (d->kind == PK_CONT || d->kind == PK_PCT)   /* in der Position der Reglerkurve schrittweise */
    {
        const float x = gd_param_pos(a, d, v);
        float hi = gd_maxf(1.0f, gd_pdesc_hi(d));   /* RESO geht bis 200 % */
        if (x < 0.995f && delta > 1) hi = 1.0f;     /* schnelles Drehen haelt bei 100 % an, erst danach pfeift der Filter */
        v = gd_clampf(gd_param_from_pos(a, d, gd_clampf(x + 0.01f * (float)delta, 0.0f, hi)), gd_pdesc_lo(d), gd_pdesc_hi(d));
    }
    else if (d->kind == PK_TEMPO) v = gd_clampf((float)gd_roundi(v) + (float)delta, (float)d->lo, (float)d->hi);
    else if (d->scope == SC_CHAN) v = (float)gd_clampi(gd_roundi(v) + delta, 0, gd_chan_preset_count(a->part) - 1);
    else {
        const int n = gd_clampi(gd_param_index(d, v) + delta, d->lo, d->hi);
        v = (float)(gd_param_order(d) ? gd_param_order(d)[n] : n);
    }
    if (d->field == PF_MODDEST && d->scope == SC_PART && !gd_is_kbd(a->part)) v = gd_minf(v, (float)(GD_MDEST_PW - 1));   /* PULSBREITE nur BS/LD */
    switch (d->scope) {
        case SC_GLOBAL:
        case SC_PART: {
            float *p = pref(a, d);
            *p = v;
            if (d->scope == SC_PART) l2_store(a, p - d->field);
            gd_fade_touch(&a->seq, on_l2(a) && d->field == PF_MODDEPTH ? &a->eng.parts[a->part].l2->q[L2_DEPTH] : p);
            if (d->scope == SC_PART && d->field == PF_CHORD_FORM && gd_roundi(v) < GA_FORMS) {
                const int8_t *sl = gd_arp_form_slots(gd_roundi(v));
                int i;
                for (i = 0; i < GA_SLOTS; ++i) gd_ui_q(a)[PF_SLOT0 + i] = (float)sl[i];
            }
            if (d->scope == SC_PART) gd_engine_update_part(&a->eng, a->part);   /* nur dieser Kanal: spart Kern 1 beim Drehen */
            else gd_engine_update(&a->eng);
            break;
        }
        case SC_PATLEN:
            a->seq.pat.patLen = gd_roundi(v);
            if (a->stepPage * 16 >= a->seq.pat.patLen) a->stepPage = (a->seq.pat.patLen - 1) / 16;
            break;
        case SC_CHAN: {
            const int i = gd_roundi(v), idx = gd_chan_preset_nth(a->part, i);
            if (idx >= 0) {
                a->chanSel[a->part] = i;
                gd_chan_preset_apply(&a->seq, a->part, idx);
                message(a, gd_chan_preset_name(idx));
            }
            break;
        }
        case SC_TRANSP:
            a->seq.transpose = a->transpose = gd_roundi(v);
            break;
        case SC_MODE: {   /* LFO/PMOD MODUS: TAKT und LOOP in einem Regler */
            float *q = gd_ui_q(a);
            const int m = gd_roundi(v);
            if ((m == 2 || m == 3) && q[d->field] < 0.5f && !gd_mod_eg(q, d->field == PF_PMBAR))   /* Wechsel zu TAKT: bei 1 Takt anfangen (Hz-Werte passen nicht) */
                q[d->field == PF_MODBAR ? PF_MODSPEED : PF_PMSPEED] = (float)GD_BAR1 / (float)GD_BARSTEPS;
            q[d->field] = m == 2 || m == 3 ? GD_BARMODE : 0.0f;
            q[d->field + 1] = (m & 1) ? 1.0f : 0.0f;
            if (d->field == PF_MODBAR) q[PF_MODSYNC] = m >= 4 ? 1.0f : 0.0f;
            l2_store(a, q);
            gd_engine_update_part(&a->eng, a->part);
            break;
        }
        case SC_LTYPE: {   /* LFO-Form: 0..4 wie bisher, 5 NOISE, 6 SINUS (intern weiter als Schalter gespeichert) */
            float *q = gd_ui_q(a);
            const int t = gd_roundi(v);
            q[PF_MODNOISE] = t == 5 ? 1.0f : 0.0f;
            q[PF_MODSINE] = t == 6 ? 1.0f : 0.0f;
            if (t < 5) q[PF_MODTYPE] = (float)t;
            l2_store(a, q);
            gd_engine_update_part(&a->eng, a->part);
            break;
        }
        default: break;
    }
}

/* ------------------------------------------------------------- MIDI-Ausgang */
static void mo_put(gd_app *a, int n, int b0, int b1, int b2)
{
    const uint8_t b[3] = { (uint8_t)b0, (uint8_t)b1, (uint8_t)b2 };
    int i;
    if ((unsigned)(a->moW - a->moR) + (unsigned)n > sizeof a->midiOut) return;   /* voll: verwerfen */
    for (i = 0; i < n; ++i) { a->midiOut[a->moW % sizeof a->midiOut] = b[i]; a->moW = a->moW + 1u; }
}

GD_COLD int gd_app_midi_out_read(gd_app *a, uint8_t *dst, int cap)
{
    int n = 0;
    while (n < cap && a->moR != a->moW) { dst[n++] = a->midiOut[a->moR % sizeof a->midiOut]; a->moR = a->moR + 1u; }
    return n;
}

/* Kanaele wie beim MIDI-Eingang: Drums Kanal 10 (GM-Noten), Bass Kanal 1, Lead Kanal 2 */
GD_COLD static void mo_note(gd_app *a, int part, int note, int vel, int on)
{
    static const uint8_t gm[9] = { 36, 38, 45, 37, 39, 42, 46, 49, 51 };
    int ch;
    if (part == GD_KBD1) ch = 0;
    else if (part == GD_KBD2) ch = 1;
    else if (part >= 0 && part < 9) { ch = 9; note = gm[part]; }
    else return;
    mo_put(a, 3, (on ? 0x90 : 0x80) | ch, note & 127, on ? (vel & 127) : 0);
}

/* nach jedem Audio-Block: Start/Stop und 24 Clocks je Viertel, solange intern getaktet wird */
GD_COLD static void mo_clock(gd_app *a, int n)
{
    if (a->extClock) { a->moPlaying = a->seq.playing; return; }
    if (a->seq.playing != a->moPlaying) {
        a->moPlaying = a->seq.playing;
        mo_put(a, 1, a->moPlaying ? 0xFA : 0xFC, 0, 0);
        a->moClock = a->moPlaying ? 1.0f : 0.0f;   /* erste Clock gleich nach Start */
    }
    if (!a->moPlaying) return;
    a->moClock += a->eng.bpm * 24.0f / (60.0f * a->eng.sr) * (float)n;
    while (a->moClock >= 1.0f) { mo_put(a, 1, 0xF8, 0, 0); a->moClock -= 1.0f; }
}

/* ------------------------------------------------------------- Tastatur */
static int is_ui_part(int p) { return p <= 8 || p == GD_ACCENT || p == GD_KBD1 || p == GD_KBD2; }

GD_COLD static void set_step(gd_app *a, int part, int step, int on, int note)
{
    gd_pattern *pt = &a->seq.pat;
    if (step < 0 || step >= GD_MAX_STEPS) return;
    a->dirty = 1;
    if (on) pt->stepMask[part] |= (uint64_t)1 << step;
    else pt->stepMask[part] &= ~((uint64_t)1 << step);
    if (on && gd_is_kbd(part)) { pt->kbdNote[part - GD_KBD1][step] = (uint8_t)note; pt->kbdLen[part - GD_KBD1][step] = 1; }
}

static void select_part(gd_app *a, int delta);

/* STEP-Modus: weisse Tasten = 16 Steps der aktuellen Seite, schwarze Tasten = Kanaele (OCT- + OCT+ halten: Mute) */
GD_COLD static void step_key(gd_app *a, int key)
{
    const int part = a->part, w = gd_key_white(key), bk = gd_key_black(key);
    if (w >= 0) {
        const int step = a->stepPage * 16 + w;
        if (step < a->seq.pat.patLen) {
            const int on = !((a->seq.pat.stepMask[part] >> step) & 1u);
            if (gd_is_kbd(part)) {
                /* BS/LD: Step halten = Ton (Knob 1) und Laenge (Knob 2) einstellen; ein gesetzter Step wird erst beim
                   Loslassen geloescht, und nur wenn nicht gedreht wurde */
                a->heldStep = step; a->heldWasOn = !on; a->heldEdited = 0;
                if (on) set_step(a, part, step, 1, a->lastNote[part - GD_KBD1]);
            } else set_step(a, part, step, on, 60);
        }
        return;
    }
    if (bk >= 0) {
        /* schwarze Tasten = Kanaele: Drums 1-9, Bass, Lead. OCT- und OCT+ gehalten: Kanal stumm/an */
        static const int chan[11] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, GD_KBD1, GD_KBD2 };
        const int p = chan[bk];
        if (a->btnDown[GB_OCTDN] != a->btnDown[GB_OCTUP]) {
            /* STEP: OCT- halten + Kanal = Mute, OCT+ halten + Kanal = Solo (beides umschalten) */
            char m[32];
            const int solo = a->btnDown[GB_OCTUP];
            gd_seq *s = &a->seq;
            const int had = s->soloMask != 0;
            /* ein gemeinsamer Zustand wie bei den Electribes: Solo hebt Mutes auf; bei aktivem Solo nehmen
               Solo UND Mute weitere Kanaele dazu bzw. heraus */
            if (solo || had) { s->muteMask = 0; s->soloMask ^= (uint16_t)(1u << p); }
            else s->muteMask ^= (uint16_t)(1u << p);
            a->comboUsed[solo ? GB_OCTUP : GB_OCTDN] = 1;
            gd_snprintf(m, sizeof m, "%s %s", gd_part_short(p),
                        !gd_seq_muted(s, p) ? (s->soloMask ? "SOLO" : "an") : "stumm");
            message(a, m);
        } else {
            a->part = p;
            if (a->page == PG_ARP && p == GD_ACCENT) a->page = PG_HOME;
            message(a, gd_part_short(p));
        }
    }
}

GD_COLD static void key_event(gd_app *a, int key, int down)
{
    const int part = a->part;
    if (key < 0 || key >= GD_KEYS) return;
    if (a->stepMode) {                                  /* STEP: Druecken setzt, Loslassen beendet das Halten */
        if (down) step_key(a, key);
        else if (a->heldStep >= 0 && gd_key_white(key) >= 0 && a->stepPage * 16 + gd_key_white(key) == a->heldStep) {
            if (a->heldWasOn && !a->heldEdited && gd_is_kbd(part)) set_step(a, part, a->heldStep, 0, 0);
            a->heldStep = -1;
        }
        return;
    }
    if (down) {
        int p = part, note;
        if (gd_is_kbd(part)) {
            note = gd_clampi(GD_KEY_BASE_NOTE + key + 12 * a->octave + a->transpose, 0, 127);
            a->lastNote[part - GD_KBD1] = note;
        } else note = 60;   /* Drum gewaehlt: jede Taste spielt diesen Kanal */
        if (p == GD_ACCENT) return;
        a->keyNote[key] = note;
        a->keyPart[key] = p;
        gd_seq_key(&a->seq, p, note, 100, 1);
        mo_note(a, p, note, 100, 1);
        if (a->rec && a->seq.playing) {                  /* Live-Aufnahme: auf den naechsten Step quantisieren */
            const int pl = a->seq.pat.patLen;
            int step = gd_roundi(a->seq.beat * 4.0f) % pl;
            if (step < 0) step += pl;
            set_step(a, p, step, 1, note);
        }
    } else if (a->keyPart[key] >= 0) {
        gd_seq_key(&a->seq, a->keyPart[key], a->keyNote[key], 0, 0);
        mo_note(a, a->keyPart[key], a->keyNote[key], 0, 0);
        a->keyPart[key] = -1;
    }
}

/* SELECT: Kanal waehlen. Auf Seiten, die nur fuer manche Kanaele gelten, werden die anderen uebersprungen
   (ARP-, Kanal-, LFO-Seiten: ohne Accent-Spur) - man bleibt im Menue. */
GD_COLD static void select_part(gd_app *a, int delta)
{
    static const int order[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, GD_ACCENT, GD_KBD1, GD_KBD2 };
    int i, cur = 0, step = delta > 0 ? 1 : -1, left = delta > 0 ? delta : -delta;
    for (i = 0; i < 12; ++i) if (order[i] == a->part) cur = i;
    while (left > 0) {
        int nx = cur + step, p;
        while (nx >= 0 && nx < 12) {
            p = order[nx];
            if ((a->page == PG_ARP || a->page == PG_SEL || a->page == PG_LFO) && p == GD_ACCENT) { nx += step; continue; }
            break;
        }
        if (nx < 0 || nx >= 12) break;
        cur = nx;
        --left;
    }
    a->part = order[cur];
}

#if defined(GD_FM1OPEN) && GD_FM1OPEN
/* Bei PLAY Gesichertes wartet in a->user auf STOP (gd_flash_poll). Bis dahin darf nichts anderes in den Puffer, sonst stuende
   der falsche Stand auf dem Platz; derselbe Platz darf erneut gesichert werden */
GD_COLD static int save_waits(gd_app *a, int slot)
{
    if (!a->save_hook || a->save_hook(slot, 0, 0) == 0) return 0;
    message(a, "Erst STOP: sichert");
    return 1;
}

/* FM-1: immer Speicherplaetze (project.c); ohne Nutzerspeicher (Emulator) nur eine Meldung */
GD_COLD static void do_save(gd_app *a)
{
    char m[32];
    int n;
    if (save_waits(a, a->slot)) return;
    n = gd_preset_save(&a->seq, a->user, 4064);   /* ein Flash-Sektor je Platz */
    if (n < 0) { message(a, "Speicher voll"); return; }
    a->dirty = 0;
    if (!a->save_hook || a->save_hook(a->slot, a->user, n) != 0) { message(a, "Flash-Fehler"); return; }
    gd_snprintf(m, sizeof m, "Gesichert auf U%02d", a->slot + 1);
    message(a, m);
}

/* SEL + SAVE: gewaehlten Speicherplatz laden */
GD_COLD static void do_load(gd_app *a, int slot)
{
    char m[32];
    int n;
    if (save_waits(a, -1)) return;
    a->slot = slot;
    n = a->slot_load ? a->slot_load(a->slot, a->user, (int)sizeof a->user) : -1;
    if (n <= 0) gd_snprintf(m, sizeof m, "U%02d ist leer", a->slot + 1);
    else {
        gd_preset_load_data(&a->seq, a->user, n); a->dirty = 0; gd_snprintf(m, sizeof m, "U%02d geladen", a->slot + 1);
        if (!a->seq.name[0] && a->slot_name) a->slot_name(a->slot, a->seq.name, 17);   /* aeltere Plaetze ohne Namen im Datensatz */
    }
    message(a, m);
}
#else
/* Bedienfeld/PC: ein Stand im Arbeitsspeicher (keine Speicherplaetze) */
GD_COLD static void do_save(gd_app *a)
{
    const int n = gd_preset_save(&a->seq, a->user, (int)sizeof a->user);
    if (n < 0) { message(a, "Speicher voll"); return; }
    a->userLen = n;
    a->userValid = 1;
    a->dirty = 0;
    if (a->save_hook && a->save_hook(a->slot, a->user, n) != 0) { message(a, "Flash-Fehler"); return; }
    message(a, "Gesichert");
}

GD_COLD static void do_load(gd_app *a, int slot)
{
    (void)slot;
    if (!a->userValid) { message(a, "Noch nichts gesichert"); return; }
    gd_preset_load_data(&a->seq, a->user, a->userLen);
    a->dirty = 0;
    message(a, "Benutzerstand geladen");
}
#endif

#define GD_HOLD_MS 800

GD_COLD static void button_event(gd_app *a, int b, int down)
{
    static const int pageOf[GB_COUNT] = { PG_FX, PG_SEL, PG_SEL, PG_LFO, -1, PG_GLO, PG_HOME, -1, PG_ARP, -1, -1, -1, -1, -1 };
    if (b < 0 || b >= GB_COUNT) return;
    a->btnDown[b] = down;
    if (down) { a->btnDownMs[b] = a->audioMs; a->holdDone[b] = 0; a->comboUsed[b] = 0; }
    if (pageOf[b] >= 0) {
        const int pg = pageOf[b], n = gd_page_count(pg, a->part);
        /* SEL blaettert zurueck (beim Loslassen, wegen SEL + SAVE), ENV vor; EDIT ist frei (EDIT + OCT: Step-Seite) */
        if (b == GB_SEL ? down || a->comboUsed[b] : !down) return;
        if (pg == PG_ARP && a->part == GD_ACCENT) { message(a, "KEIN ARP FUER AC"); return; }
        if (a->page == pg) a->sub = (a->sub + (b == GB_SEL ? n - 1 : 1)) % n;   /* erneut druecken: naechste Seite */
        else { a->page = pg; a->sub = pg == PG_SEL && a->selSub < n ? a->selSub : 0; }   /* SEL: zuletzt benutzte Seite */
        return;
    }
    switch (b) {
        case GB_PLAY:
            if (down) gd_seq_set_playing(&a->seq, !a->seq.playing);
            break;
        case GB_REC:
            if (down) { a->rec = !a->rec; message(a, a->rec ? "Aufnahme an" : "Aufnahme aus"); }
            break;
        case GB_SEQ:
            if (down) { a->stepMode = !a->stepMode; message(a, a->stepMode ? "STEP: Tasten = Steps" : "PLAY: Tasten = Noten"); }
            break;
        case GB_SAVE:   /* SAVE halten = sichern (wie die Werks-Firmware); SEL + SAVE = gesicherten Stand laden */
            if (down && a->btnDown[GB_SEL]) {
                a->holdDone[b] = a->comboUsed[GB_SEL] = 1;
#if GD_SLOT_BROWSE
                a->presetSel = a->slot; a->presetTurnMs = a->audioMs - 500u;   /* preset_switch */
#else
                do_load(a, a->slot);
#endif
            } else if (!down && !a->holdDone[b]) { a->page = PG_MEM; a->sub = 0; }   /* kurz: Speicherplaetze */
            break;
        case GB_OCTDN:
        case GB_OCTUP: {   /* wirkt beim Loslassen, damit OCT + ALGORITHM (Transpose) die Oktave nicht verstellt */
            const int d = b == GB_OCTUP ? 1 : -1;
            const int other = b == GB_OCTUP ? GB_OCTDN : GB_OCTUP;
            if (down && a->btnDown[GB_EDIT]) {   /* EDIT halten + OCT-/OCT+: Step-Seite */
                const int pages = (a->seq.pat.patLen + 15) / 16;
                char m[32];
                a->comboUsed[b] = 1;
                a->stepPage = gd_clampi(a->stepPage + d, 0, pages - 1);
                gd_snprintf(m, sizeof m, "Steps %d-%d", a->stepPage * 16 + 1, a->stepPage * 16 + 16);
                message(a, m);
                break;
            }
            if (down && a->btnDown[other]) {
                /* beide gehalten: im STEP-Modus schalten die schwarzen Tasten jetzt Mute; ohne Taste beim
                   Loslassen: Oktave und Transpose auf 0 */
                a->comboUsed[GB_OCTDN] = a->comboUsed[GB_OCTUP] = 1;
                a->octMuteUsed = 0;
                break;
            }
            if (!down && a->btnDown[other] && a->comboUsed[b]) {   /* erste der beiden losgelassen */
                if (!a->octMuteUsed) {
                    a->octave = 0; a->seq.transpose = a->transpose = 0; a->stepPage = 0;
                    message(a, "Oktave und Transpose 0");
                }
                a->octMuteUsed = 1;   /* nur einmal */
                break;
            }
            if (down || a->comboUsed[b]) break;
            if (a->stepMode) {
                if (d > 0 && (a->seq.soloMask || a->seq.muteMask)) {   /* Solo kurz: Solo und Mute aus */
                    a->seq.soloMask = a->seq.muteMask = 0;
                    message(a, "alle Kanaele an");
                }
            } else a->octave = gd_clampi(a->octave + d, -3, 3);
            break;
        }
        default: break;
    }
}

/* Halte-Funktionen, im Audio-Task je Block geprueft */
GD_COLD static void check_holds(gd_app *a)
{
    if (a->btnDown[GB_SAVE] && !a->holdDone[GB_SAVE] && a->audioMs - a->btnDownMs[GB_SAVE] >= GD_HOLD_MS) {
        a->holdDone[GB_SAVE] = 1;
        do_save(a);
    }
    if (a->btnDown[GB_HOME] && !a->holdDone[GB_HOME] && a->audioMs - a->btnDownMs[GB_HOME] >= GD_HOLD_MS) {
        a->holdDone[GB_HOME] = 1;
        message(a, "Bluetooth: nicht genutzt (B2)");
    }
}

/* ---------------------------------------------------------------- MIDI */
/* Kanal 10: Drums nach GM-Notennummern; Kanal 1: Bass; Kanal 2: Lead; sonst: gewaehlter Kanal */
GD_COLD static int midi_drum_part(int note)
{
    switch (note) {
        case 35: case 36: return 0;            /* Bass Drum */
        case 38: case 40: return 1;            /* Snare */
        case 41: case 43: case 45: case 47: case 48: case 50: return 2; /* Toms */
        case 37: case 56: case 75: case 76: case 77: return 3; /* Rim/Cowbell/Perc */
        case 39: return 4;                     /* Clap */
        case 42: case 44: return 5;            /* Hat zu */
        case 46: return 6;                     /* Hat offen */
        case 49: case 57: return 7;            /* Crash */
        case 51: case 52: case 53: case 55: case 59: return 8; /* Ride/China/Splash */
        default: return -1;
    }
}

GD_COLD static void midi_event(gd_app *a, int status, int d1, int d2)
{
    const int ch = status & 15, type = status & 0xF0;
    int part;
    if (status >= 0xF8) {
        switch (status) {
            case 0xF8: { /* Clock: 24 je Viertel; Tempo ueber 24 Takte gemittelt */
                const uint32_t now = a->audioMs;
                if (!a->extClock || now - a->lastClockMs > 500u) { a->extClock = 1; a->clockCount = 0; a->clockT0Ms = now; }
                a->lastClockMs = now;
                if (++a->clockCount >= 24) {
                    const uint32_t dt = now - a->clockT0Ms;
                    if (dt > 100u && dt < 4000u) {
                        const float bpm = 60000.0f / (float)dt;
                        a->eng.g[GP_TEMPO] += 0.5f * (bpm - a->eng.g[GP_TEMPO]);
                        gd_engine_update(&a->eng);
                    }
                    a->clockCount = 0;
                    a->clockT0Ms = now;
                }
                break;
            }
            case 0xFA: a->seq.beat = 0.0f; gd_seq_set_playing(&a->seq, 1); break;   /* Start */
            case 0xFB: gd_seq_set_playing(&a->seq, 1); break;                       /* Continue */
            case 0xFC: gd_seq_set_playing(&a->seq, 0); break;                       /* Stop */
            default: break;
        }
        return;
    }
    if (type == 0x90 || type == 0x80) {
        const int on = type == 0x90 && d2 > 0;
        int note = d1;
        if (ch == 9) { part = midi_drum_part(d1); if (part < 0) return; note = 60; }
        else if (ch == 0) part = GD_KBD1;
        else if (ch == 1) part = GD_KBD2;
        else { part = a->part; if (!gd_is_kbd(part)) note = 60; }
        if (part == GD_ACCENT) return;
        gd_seq_key(&a->seq, part, note, on ? d2 : 0, on);
        if (on && a->rec && a->seq.playing) {
            const int pl = a->seq.pat.patLen;
            int step = gd_roundi(a->seq.beat * 4.0f) % pl;
            if (step < 0) step += pl;
            set_step(a, part, step, 1, note);
        }
        return;
    }
    if (type == 0xB0) {
        part = ch == 0 ? GD_KBD1 : ch == 1 ? GD_KBD2 : a->part;
        switch (d1) {
            case 7: a->eng.g[GP_MASTERVOL] = (float)d2 / 127.0f; break;
            case 71:
            case 74: {
                float *p = &a->eng.parts[part].p[d1 == 71 ? PF_RESO : PF_CUTOFF];
                *p = (float)d2 / 127.0f;
                gd_fade_touch(&a->seq, p);
                break;
            }
            case 120: case 123: gd_seq_panic(&a->seq); break;
            default: return;
        }
        gd_engine_update(&a->eng);
    }
}

GD_COLD void gd_midi_byte(gd_midi *m, gd_app *a, uint8_t b)
{
    if (b >= 0xF8) { post(a, EV_MIDI, b, 0); return; }          /* Echtzeit: sofort, ohne Running Status */
    if (b == 0xF0) { m->sysex = 1; return; }
    if (m->sysex) { if (b == 0xF7 || (b & 0x80)) m->sysex = 0; if (b == 0xF7 || !(b & 0x80)) return; }
    if (b & 0x80) {
        m->status = (b >= 0xF0) ? 0 : b;                        /* Systemmeldungen ignorieren */
        m->n = 0;
        return;
    }
    if (!m->status) return;
    {
        const int need = ((m->status & 0xF0) == 0xC0 || (m->status & 0xF0) == 0xD0) ? 1 : 2;
        if (m->n == 0) { m->d0 = b; m->n = 1; if (need == 2) return; }
        post(a, EV_MIDI, m->status, need == 2 ? (m->d0 | (b << 7)) : m->d0);
        m->n = 0;                                               /* Running Status bleibt */
    }
}

GD_COLD void gd_app_set_battery(gd_app *a, int percent, int charging)
{
    const int was = a->battery;
    a->battery = percent < 0 ? -1 : gd_clampi(percent, 0, 100);
    a->charging = charging ? 1 : 0;
    if (a->battery >= 0 && a->battery < 5 && !a->charging && (was < 0 || was >= 5)) message(a, "AKKU FAST LEER");
    ++a->uiStamp;
}

GD_COLD static void encoder_event(gd_app *a, int enc, int delta)
{
    if (a->page == PG_MEM && (enc == GE_SELECT || enc == GE_K1)) {   /* Speicherplatz waehlen */
        a->slot = ((a->slot + delta) % GD_SLOTS + GD_SLOTS) % GD_SLOTS;
        return;
    }
    if (enc == GE_SELECT) { select_part(a, delta); return; }
    if (enc == GE_PRESETS) {
#if GD_SLOT_BROWSE
        /* Speicherplaetze U01-U16 durchblaettern: erst anzeigen, geladen wird 0,5 s nach der letzten Drehung */
        char m[44], nm[20];
        const int sel = (((a->presetSel >= 0 ? a->presetSel : a->slot) + delta) % GD_SLOTS + GD_SLOTS) % GD_SLOTS;
        a->presetSel = sel;
        a->presetTurnMs = a->audioMs;
        if (!a->slot_name || !a->slot_name(sel, nm, sizeof nm)) gd_snprintf(nm, sizeof nm, "leer");
        gd_snprintf(m, sizeof m, "> U%02d %s", sel + 1, nm);
        message(a, m);
        return;
#else
        /* Blaettern: zuerst nur anzeigen, geladen wird 0,5 s nach der letzten Drehung. Schnelles Drehen
           (unter 60 ms je Rastung) springt in Zehnerschritten. */
        char m[44];
        int sel = a->presetSel;
        if (a->audioMs - a->presetTurnMs < 60u) delta *= 10;
        sel = (sel + delta) % gd_preset_count();
        if (sel < 0) sel += gd_preset_count();
        a->presetSel = sel;
        a->presetTurnMs = a->audioMs;
        gd_snprintf(m, sizeof m, "> %03d %s", sel + 1, gd_preset_meta_get(sel)->name);
        message(a, m);
        return;
#endif
    }
    if (enc == GE_ALGO && (a->btnDown[GB_OCTDN] || a->btnDown[GB_OCTUP])) { /* OCT halten + ALGORITHM: Transpose */
        char m[32];
        a->seq.transpose = a->transpose = gd_clampi(a->transpose + delta, -36, 36);
        a->comboUsed[GB_OCTDN] = a->comboUsed[GB_OCTUP] = 1;
        gd_snprintf(m, sizeof m, "Transpose %+d", a->transpose);
        message(a, m);
        return;
    }
    if (enc == GE_ALGO) { /* Tempo, schnell drehen = groessere Schritte */
        const uint32_t dt = a->audioMs - a->encMs[enc];
        a->encMs[enc] = a->audioMs;
        delta *= dt < 25u ? 5 : (dt < 60u ? 2 : 1);
        a->eng.g[GP_TEMPO] = gd_clampf((float)gd_roundi(a->eng.g[GP_TEMPO]) + (float)delta, 20.0f, 300.0f);
        gd_engine_update(&a->eng);
        return;
    }
    if (a->stepMode && a->heldStep >= 0 && gd_is_kbd(a->part) && (enc == GE_K1 || enc == GE_K2)) {
        /* gehaltener Step: Knob 1 = Ton, Knob 2 = Laenge in Steps */
        static const char *const nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int kp = a->part - GD_KBD1, st = a->heldStep;
        char m[32];
        uint8_t *note = &a->seq.pat.kbdNote[kp][st], *len = &a->seq.pat.kbdLen[kp][st];
        if (enc == GE_K1) { *note = (uint8_t)gd_clampi(*note + delta, 0, 127); a->lastNote[kp] = *note; }
        else *len = (uint8_t)gd_clampi(*len + delta, 1, 16);
        a->heldEdited = 1; a->dirty = 1;
        gd_snprintf(m, sizeof m, "Step %d: %s%d, %d Step%s", st + 1, nn[*note % 12], *note / 12 - 1, *len, *len > 1 ? "s" : "");
        message(a, m);
        return;
    }
    if (enc >= GE_K1 && enc <= GE_K4) {
        const gd_pdesc *d = gd_page_param(a->page, a->sub, a->part, enc - GE_K1);
        if (d) {
            /* schnell drehen = groessere Schritte (nur stufenlose Werte, Tempo, Laenge) */
            const uint32_t dt = a->audioMs - a->encMs[enc];
            a->encMs[enc] = a->audioMs;
            if (d->kind == PK_CONT || d->kind == PK_PCT || d->kind == PK_TEMPO || d->scope == SC_PATLEN)
                delta *= dt < 25u ? 5 : (dt < 60u ? 2 : 1);
            param_change(a, d, delta);
        }
    }
}

GD_COLD static void apply_events(gd_app *a)
{
    while (a->qr != a->qw) {
        const gd_evt e = a->q[a->qr];
        const int k0 = gd_is_kbd(a->part), sub0 = a->sub;
        a->qr = (a->qr + 1u) % GD_EVQ;
        switch (e.type) {
            case EV_KEY: key_event(a, e.a, e.b); break;
            case EV_BTN: button_event(a, e.a, e.b); break;
            case EV_ENC: encoder_event(a, e.a, e.b); break;
            case EV_MASTER: a->eng.g[GP_MASTERVOL] = (float)e.b / 1000.0f; break;
            case EV_MIDI: midi_event(a, e.a, e.b & 127, (e.b >> 7) & 127); break;
            default: break;
        }
        if (a->page == PG_SEL) {   /* Kanalwechsel Drums <-> BS/LD: auf derselben Funktion bleiben (dort ab PMOD eine Seite weiter) */
            const int k1 = gd_is_kbd(a->part);
            if (k0 != k1 && a->sub == sub0) a->sub = k1 ? (sub0 ? sub0 + 1 : 0) : gd_clampi(sub0 - 1, 0, 5);
            a->selSub = a->sub;
        }
        ++a->uiStamp;
    }
    if (!is_ui_part(a->part)) a->part = 0;
    if (a->page == PG_ARP && a->part == GD_ACCENT) { a->page = PG_HOME; a->sub = 0; }
    if (a->sub >= gd_page_count(a->page, a->part)) a->sub = 0;
}

GD_COLD static void advance(gd_app *a, int n)
{
    static uint32_t frac; /* Rest in Sample*1000 */
    uint32_t act;
    int p, ms;
    frac += (uint32_t)n * 1000u;
    ms = (int)(frac / (uint32_t)a->eng.sr);
    frac -= (uint32_t)ms * (uint32_t)a->eng.sr;
    a->audioMs += (uint32_t)ms;
    act = a->eng.activity;
    a->eng.activity = 0;
    for (p = 0; p < GD_PARTS; ++p) {
        if ((act >> p) & 1u) a->flashMs[p] = 90;
        else if (a->flashMs[p] > 0) a->flashMs[p] -= ms;
    }
    if (a->extClock && a->audioMs - a->lastClockMs > 1000u) a->extClock = 0;
    check_holds(a);
}

/* naechster belegter Platz fuer AUTO; nach dem letzten zurueck zum Anfang der Gruppe (leere Plaetze trennen) */
GD_COLD static int next_preset(gd_app *a)
{
#if GD_SLOT_BROWSE
    char nm[20];
    int k = a->slot + 1;
    if (!a->slot_name) return a->slot;
    if (k < GD_SLOTS && a->slot_name(k, nm, sizeof nm)) return k;
    for (k = a->slot; k > 0 && a->slot_name(k - 1, nm, sizeof nm); --k) {}
    return k;
#else
    return (a->preset + 1) % gd_preset_count();
#endif
}

/* vor jedem Block: angewaehltes Preset laden, bei PLAY erst am Pattern-Anfang; AUTO waehlt selbst */
GD_COLD static void preset_switch(gd_app *a, int n)
{
    gd_seq *s = &a->seq;
#if GD_SLOT_BROWSE
    int sel = a->presetSel;
#else
    int sel = a->presetSel != a->preset ? a->presetSel : -1;
#endif
    const int turned = sel >= 0;
    long st = 0;
    if (a->audioMs - a->presetTurnMs < 500u) sel = -1;
    if (s->playing) {
        const int g = gd_roundi(a->eng.g[GP_AUTO]), f = gd_roundi(a->eng.g[GP_FADE]);
        st = gd_seq_pattern_start(s, n);
        if (st < 0) return;
        if (!s->wasPlaying) a->autoSteps = 0;
        else a->autoSteps += s->pat.patLen;
        if (!turned && a->autoSteps &&
            (g > 1 ? a->autoSteps >= s->pat.patLen << (g - 2) : g && f && (float)a->autoSteps + 0.01f >= 32.0f / gd_bar_rate(f - 1)))
            sel = next_preset(a);
    }
    if (sel < 0) return;
    a->autoSteps = 0;
#if GD_SLOT_BROWSE
    a->presetSel = -1;
    do_load(a, sel);
#else
    load_preset(a, sel);
#endif
    /* andere Laenge: das neue Pattern beginnt trotzdem auf Step 1 */
    if (st % s->pat.patLen) gd_seq_shift(s, 0.25f * (float)(st - s->pat.patLen));
}

void gd_app_audio(gd_app *a, float *l, float *r, int n)
{
    int i;
    const int step = a->seq.currentStep;
    apply_events(a);
    preset_switch(a, n);
    for (i = 0; i < n; ++i) l[i] = r[i] = 0.0f;
    gd_seq_render(&a->seq, l, r, n);
    mo_clock(a, n);
    advance(a, n);
    if (a->seq.currentStep != step) ++a->uiStamp;
}

GD_COLD void gd_app_audio_voices(gd_app *a, gd_bus *bus, int n)
{
    /* Sequencer-Ereignisse fuer diesen Block, dann nur die Stimmen (Master/FX rechnet der zweite Kern).
       bus = 0: nur die Uhr weiterstellen (Zeit eines Aussetzers nachholen, beliebig viele Samples) */
    gd_seq *s = &a->seq;
    const int step = s->currentStep;
    apply_events(a);
    if (bus && n > GD_BLK) n = GD_BLK;
    preset_switch(a, n);
    gd_seq_advance(s, n);
    if (bus) gd_engine_render_voices(&a->eng, bus, n);
    mo_clock(a, n);
    advance(a, n);
    if (s->currentStep != step) ++a->uiStamp;
}
