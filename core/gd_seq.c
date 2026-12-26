/* GrooveDeck FM-1 - Sequencer und Arpeggiator-Laufzeit (Portierung aus GrooveDeck PluginProcessor.cpp). */
#include "gd_seq.h"
#include "gd_preset.h"
#include "gd_math.h"
#include <string.h>
#include <math.h>

#define GD_CHUNK 16 /* Ereignisse werden auf 16 Samples genau ausgeloest (0,36 ms bei 44,1 kHz) */

static int clampi(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

GD_COLD void gd_pattern_clear(gd_pattern *p)
{
    int k, i;
    memset(p->stepMask, 0, sizeof p->stepMask);
    for (k = 0; k < 2; ++k)
        for (i = 0; i < GD_MAX_STEPS; ++i) { p->kbdNote[k][i] = 60; p->kbdLen[k][i] = 1; }
    p->patLen = 16;
}

GD_COLD void gd_seq_init(gd_seq *s, gd_engine *e)
{
    int k;
    memset(s, 0, sizeof *s);
    s->eng = e;
    s->seqOn = 1;
    s->currentStep = -1;
    gd_pattern_clear(&s->pat);
    for (k = 0; k < 2; ++k) {
        s->arp[k].rng = 0x1234567u + (uint32_t)k;
        s->arp[k].lastVel = 100;
    }
    gd_seq_arp_user_reset(s);
}

/* eigene Arp-Muster (User 1-8 je BS/LD) auf die Voreinstellung "Rise" */
GD_COLD void gd_seq_arp_user_reset(gd_seq *s)
{
    int k, u, i;
    for (k = 0; k < 2; ++k)
        for (u = 0; u < GA_USER_STYLES; ++u)
            for (i = 0; i < GA_STEPS; ++i) s->arp[k].user[u][i] = (int16_t)gd_arp_style_code(12, i);
}

GD_COLD void gd_seq_read_arp(const gd_seq *s, int part, gd_arp_params *P)
{
    const float *q = s->eng->parts[part].p;
    const int kbd = gd_is_kbd(part), kp = kbd ? part - GD_KBD1 : 0;
    int i;
    P->arpOn = q[PF_ARP_ON] > 0.5f;
    P->hold = gd_roundi(q[PF_ARP_HOLD]) == 1;          /* ARP AUF: 0 Tasten, 1 Halten, 2 Steps */
    P->stepLatch = gd_roundi(q[PF_ARP_HOLD]) == 2;
    P->style = clampi(gd_roundi(q[PF_ARP_STYLE]), 0, (kbd ? GA_STYLES : GA_FACTORY) - 1);
    P->grid = clampi(gd_roundi(q[PF_ARP_GRID]), 0, GA_GRIDS - 1);
    P->octs = clampi(gd_roundi(q[PF_ARP_OCT]) + 1, 1, 4);
    P->gate = gd_clampf(q[PF_ARP_GATE], 0.05f, 1.0f);
    P->shuffle = gd_clampf(q[PF_ARP_SHUFFLE], 0.0f, 1.0f);
    P->accent = gd_clampf(q[PF_ARP_ACCENT], 0.0f, 1.0f);
    P->chordOn = !kbd || q[PF_CHORD_ON] > 0.5f;   /* Drums: TOENE nacheinander, nie zugleich */
    P->voicing = kbd ? clampi(gd_roundi(q[PF_CHORD_VOICING]), 0, GA_VOICINGS - 1) : 0;
    P->slotLen = clampi(gd_roundi(q[PF_CHORD_LEN]) + 1, 1, GA_SLOTS);
    for (i = 0; i < GA_SLOTS; ++i) P->slots[i] = clampi(gd_roundi(q[PF_SLOT0 + i]), -12, 24);
    for (i = 0; i < GA_STEPS; ++i)
        P->user[i] = P->style >= GA_FACTORY ? s->arp[kp].user[P->style - GA_FACTORY][i] : 0;
}

GD_COLD int gd_seq_muted(const gd_seq *s, int part)
{
    if ((s->muteMask >> part) & 1u) return 1;
    return s->soloMask && part != GD_ACCENT && !((s->soloMask >> part) & 1u);
}
static int is_muted(const gd_seq *s, int part) { return gd_seq_muted(s, part); }

GD_COLD static void emit(gd_seq *s, int part, int note, int vel, int on)
{
    if (on) gd_engine_note_on(s->eng, part, note, vel);
    else gd_engine_note_off(s->eng, part, note);
}

/* ---------------------------------------------------------------- Drum-Arp (einstimmig) */
static int drum_arp_on(const gd_seq *s, int part) { return part <= 8 && s->eng->parts[part].p[PF_ARP_ON] > 0.5f; }

/* Lauf ab Zeit t0 starten; live: von Hand gespielt, endet ohne LAENGE beim Loslassen */
GD_COLD static void drum_arp_start(gd_seq *s, int part, int vel, float t0, int live)
{
    gd_drum_arp *D = &s->drum[part];
    const int len = clampi(gd_roundi(s->eng->parts[part].p[PF_ARP_LEN]), 0, 16);
    D->next = t0;
    D->end = len ? t0 + 0.25f * (float)len - 0.001f : -1.0f;
    D->on = 1; D->vel = (uint8_t)vel; D->live = (uint8_t)live; D->k = 0;
}

GD_COLD static void drum_arp_run(gd_seq *s, float b1)
{
    int p;
    for (p = 0; p < 9; ++p) {
        gd_drum_arp *D = &s->drum[p];
        gd_arp_params A;
        gd_arp_pool pool;
        float g;
        if (!D->on) continue;
        if (!drum_arp_on(s, p) || is_muted(s, p) || (D->end >= 0.0f && D->next >= D->end)) { D->on = 0; continue; }
        if (D->next >= b1) continue;   /* der haeufigste Fall: nichts faellig */
        gd_seq_read_arp(s, p, &A);
        g = gd_arp_grid_beats(A.grid);
        {
            const uint8_t root = 48;   /* TOENE auch unter dem Grundton moeglich */
            gd_arp_out o;
            int i, n = 0;
            gd_arp_build_pool(&A, &root, 1, &pool, 1);
            for (i = 0; i < pool.n; ++i) if (!n || pool.note[i] != pool.note[n - 1]) pool.note[n++] = pool.note[i];   /* Oktavton nicht doppelt */
            pool.n = n;
            o = gd_arp_pick(D->k, &pool, &A, &s->arp[1].rng);
            if (o.n > 0) {
                /* Styles mit ganzen Akkorden (Chord, Offbeat, Trance Gate): deren Toene der Reihe nach */
                const int note = o.n > 1 ? pool.note[D->k % pool.n] : o.notes[0];
                const float v = o.acc ? (float)D->vel + A.accent * (127.0f - (float)D->vel) : (float)D->vel * (1.0f - 0.35f * A.accent);
                gd_engine_arp_hit(s->eng, p, note - root, clampi(gd_roundi(v), 1, 127));
            }
        }
        /* SHUFFLE verschiebt jeden zweiten Ton */
        D->next += g + ((D->k & 1) ? -0.5f : 0.5f) * A.shuffle * g;
        {   /* Triolen treffen die Steps nur gerundet: genau darauf legen, sonst klingt ein Ton knapp vor dem naechsten Schlag doppelt */
            const float r = 0.25f * (float)gd_roundi(D->next * 4.0f);
            if (gd_absf(D->next - r) < 0.002f) D->next = r;
        }
        ++D->k;
    }
}

GD_COLD static void add_pending(gd_seq *s, int part, int note, float offBeat)
{
    if (s->nPending >= (int)(sizeof s->pending / sizeof s->pending[0])) return;
    s->pending[s->nPending].part = (uint8_t)part;
    s->pending[s->nPending].note = (uint8_t)note;
    s->pending[s->nPending].offBeat = offBeat;
    ++s->nPending;
}

GD_COLD static void release_route(gd_seq *s, gd_arp_rt *R, int part, int note)
{
    const int rt = R->route[note];
    R->route[note] = 0;
    if (rt == 1 || rt == 2) emit(s, part, note, 0, 0);
    else if (rt == 3) emit(s, part, R->cn[note], 0, 0);
}

GD_COLD static void kbd_in(gd_seq *s, int part, int note, int vel, int on, int fromSeq)
{
    gd_arp_rt *R;
    gd_arp_params A;
    int i, j;
    if (!gd_is_kbd(part)) return;
    note = clampi(note, 0, 127);
    vel = clampi(vel, 1, 127);
    R = &s->arp[part - GD_KBD1];
    gd_seq_read_arp(s, part, &A);
    if (A.arpOn && A.stepLatch && fromSeq) {
        /* gesetzte Note: ersetzt den gehaltenen Satz und klingt als Arpeggio weiter, bis die naechste gesetzte Note
           kommt (Note-aus der Steps wird ignoriert); STOP beendet es */
        if (!on || is_muted(s, part)) return;
        if (!R->seqLatch || R->down == 0) { R->nHeld = 0; R->seqLatch = 1; }
        for (i = 0; i < R->nHeld; ++i) if (R->held[i] == note) return;
        if (R->nHeld >= 16) return;
        R->held[R->nHeld++] = note;
        R->lastVel = vel;
        return;
    }
    if (on && A.arpOn && A.stepLatch && R->seqLatch) { R->nHeld = 0; R->seqLatch = 0; }   /* Taste: Steps abloesen */
    if (on) {
        int fresh;
        if (is_muted(s, part)) return;
        if (R->route[note] != 0) release_route(s, R, part, note);
        fresh = !R->phys[note];
        if (fresh) { R->phys[note] = 1; ++R->down; }
        if (A.arpOn) {
            int have = 0;
            if (fresh && A.hold && R->down == 1) R->nHeld = 0;
            for (i = 0; i < R->nHeld; ++i) if (R->held[i] == note) have = 1;
            if (!have && R->nHeld < 16) R->held[R->nHeld++] = note;
            R->lastVel = vel;
            R->route[note] = 4;
        } else if (A.chordOn) {
            int tmp[GA_MAXPOOL];
            const int cnt = gd_arp_chord_notes(&A, note, tmp, 0);
            if (cnt > 0) gd_engine_notes_on(s->eng, part, tmp, cnt, vel);   /* paraphon: eine Stimme */
            R->cn[note] = (uint8_t)(cnt > 0 ? tmp[0] : note);
            R->route[note] = 3;
        } else {
            emit(s, part, note, vel, 1);
            R->route[note] = 1;
        }
    } else {
        if (R->phys[note]) { R->phys[note] = 0; R->down = R->down > 0 ? R->down - 1 : 0; }
        if (R->route[note] == 4) {
            R->route[note] = 0;
            if (!A.hold)
                for (i = 0; i < R->nHeld; ++i)
                    if (R->held[i] == note) { for (j = i; j < R->nHeld - 1; ++j) R->held[j] = R->held[j + 1]; --R->nHeld; break; }
        } else release_route(s, R, part, note);
    }
}

GD_COLD void gd_seq_key(gd_seq *s, int part, int note, int vel, int on)
{
    if (part < 0 || part >= GD_PARTS || part == GD_ACCENT) return;
    if (gd_is_kbd(part)) kbd_in(s, part, note, vel, on, 0);
    else if (on) {
        if (is_muted(s, part)) return;
        if (drum_arp_on(s, part)) {   /* laeuft der Song, auf das naechste Raster */
            const float g = gd_arp_grid_beats(gd_roundi(s->eng->parts[part].p[PF_ARP_GRID]));
            drum_arp_start(s, part, vel, s->playing ? (float)gd_ceill(s->beat / g) * g : s->arpFree, 1);
        } else emit(s, part, note, vel, 1);
    }
    else if (part <= 8 && s->drum[part].on && s->drum[part].live) { if (s->drum[part].end < 0.0f) s->drum[part].on = 0; }
    else emit(s, part, note, 0, 0);
}

GD_COLD static void fire_off(gd_seq *s, const gd_pending *p)
{
    if (gd_is_kbd(p->part)) kbd_in(s, p->part, p->note, 0, 0, 1);
    else emit(s, p->part, p->note, 0, 0);
}

GD_COLD void gd_seq_panic(gd_seq *s)
{
    int k;
    s->nPending = 0;
    memset(s->drum, 0, sizeof s->drum);
    for (k = 0; k < 2; ++k) {
        gd_arp_rt *R = &s->arp[k];
        R->nHeld = 0; R->down = 0; R->nOffs = 0; R->wasOn = 0; R->seqLatch = 0;
        memset(R->phys, 0, sizeof R->phys);
        memset(R->route, 0, sizeof R->route);
    }
    gd_engine_all_off(s->eng);
}

GD_COLD void gd_seq_set_playing(gd_seq *s, int on)
{
    s->playing = on ? 1 : 0;
}

GD_COLD static void process_arp(gd_seq *s, float b0, float b1)
{
    int kp, i, j;
    for (kp = 0; kp < 2; ++kp) {
        const int part = GD_KBD1 + kp;
        gd_arp_rt *R = &s->arp[kp];
        gd_arp_params A;
        gd_seq_read_arp(s, part, &A);
        if (!A.arpOn) {
            if (R->wasOn) {
                for (i = 0; i < R->nOffs; ++i) emit(s, part, R->offs[i].note, 0, 0);
                R->nOffs = 0;
                R->nHeld = 0;
                for (i = 0; i < 128; ++i) if (R->route[i] == 4) R->route[i] = 0;
                R->wasOn = 0;
            }
            continue;
        }
        R->wasOn = 1;
        if (!s->playing && R->seqLatch) { R->nHeld = 0; R->seqLatch = 0; }   /* STOP beendet gehaltene Steps */
        if (!A.hold && !R->seqLatch && R->down == 0) R->nHeld = 0;
        if (R->nHeld > 0 && !is_muted(s, part)) {
            gd_arp_pool pool;
            const float g = gd_arp_grid_beats(A.grid);
            long k, k0, k1;
            int built = 0;
            k0 = gd_floorl(b0 / g) - 1;
            k1 = gd_ceill(b1 / g) + 1;
            for (k = k0; k <= k1; ++k) {
                const float t = (float)k * g + ((k & 1) ? A.shuffle * g * 0.5f : 0.0f);
                gd_arp_out o;
                float base, v;
                int vel;
                if (t < b0 || t >= b1) continue;
                /* erst wenn eine Note faellig ist (je Block gerechnet kostete das ~10 % von Kern 1) */
                if (!built) { gd_arp_build_pool(&A, R->held, R->nHeld, &pool, A.style != 5); built = 1; }
                o = gd_arp_pick(k, &pool, &A, &R->rng);
                if (o.n == 0) continue;
                base = (float)R->lastVel;
                v = o.acc ? base + A.accent * (127.0f - base) : base * (1.0f - 0.35f * A.accent);
                vel = clampi(gd_roundi(v), 1, 127);
                {   /* mehrere Noten zugleich (Muster A): paraphon als eine Stimme */
                    const int note = o.notes[0];
                    for (j = 0; j < R->nOffs; ++j)
                        if (R->offs[j].note == note) {
                            emit(s, part, note, 0, 0);
                            R->offs[j] = R->offs[--R->nOffs];
                            break;
                        }
                    gd_engine_notes_on(s->eng, part, o.notes, o.n, vel);
                    if (R->nOffs < (int)(sizeof R->offs / sizeof R->offs[0])) { R->offs[R->nOffs].note = note; R->offs[R->nOffs].offBeat = t + A.gate * g; ++R->nOffs; }
                }
            }
        }
        for (i = 0; i < R->nOffs;) {
            if (R->offs[i].offBeat < b1) { emit(s, part, R->offs[i].note, 0, 0); R->offs[i] = R->offs[--R->nOffs]; }
            else ++i;
        }
    }
}

GD_COLD static void due_offs(gd_seq *s, float b1)
{
    int i;
    for (i = 0; i < s->nPending;) {
        if (s->pending[i].offBeat < b1) {
            const gd_pending p = s->pending[i];
            s->pending[i] = s->pending[--s->nPending];
            fire_off(s, &p);
        } else ++i;
    }
}

/* Uhr weiterstellen, der Rundungsrest geht in den naechsten Schritt (Kahan). Ein Block sind nur ~0,0008 Viertel; bei
   Position 2048 ist ein float auf 0,00024 genau - ohne Rest lief ein 140-BPM-Song nach 15 Minuten mit 121 BPM. */
GD_COLD static float clock_add(float t, float inc, float *err)
{
    const float y = inc + *err, r = t + y;
    *err = y - (r - t);
    return r;
}

GD_COLD void gd_seq_tick(gd_seq *s, float b0, float b1)
{
    const gd_engine *e = s->eng;
    const float gate = gd_clampf(e->g[GP_GATE], 0.05f, 0.95f);
    int i;
    if (s->playing != s->wasPlaying) memset(s->drum, 0, sizeof s->drum);   /* PLAY/STOP: Drum-Arps enden */
    if (s->playing) {
        long st;
        if (!s->wasPlaying) s->nPending = 0;
        due_offs(s, b1);
        for (st = gd_ceill(b0 * 4.0f - 1e-6f); (float)st / 4.0f < b1; ++st) {
            const int pl = clampi(s->pat.patLen, 1, GD_MAX_STEPS);
            const int step = (int)(((st % pl) + pl) % pl);
            const float stepBeat = (float)st / 4.0f;
            int accent, vel, p;
            s->currentStep = step;
            if (!s->seqOn) continue;
            accent = (int)((s->pat.stepMask[GD_ACCENT] >> step) & 1u);
            vel = accent ? 127 : 100;
            for (p = 0; p < GD_PARTS; ++p) {
                int note = 60;
                float lenSteps = 1.0f;
                if (p == GD_ACCENT || is_muted(s, p) || !((s->pat.stepMask[p] >> step) & 1u)) continue;
                if (gd_is_kbd(p)) {
                    note = clampi(s->pat.kbdNote[p - GD_KBD1][step] + s->transpose, 0, 127);
                    lenSteps = (float)clampi(s->pat.kbdLen[p - GD_KBD1][step], 1, 16);
                    kbd_in(s, p, note, vel, 1, 1);
                } else if (drum_arp_on(s, p)) { drum_arp_start(s, p, vel, stepBeat, 0); continue; }
                else emit(s, p, note, vel, 1);
                add_pending(s, p, note, stepBeat + ((lenSteps - 1.0f) + gate) * 0.25f);
            }
        }
        due_offs(s, b1);
    } else if (s->wasPlaying) {
        for (i = 0; i < s->nPending; ++i) fire_off(s, &s->pending[i]);
        s->nPending = 0;
        s->currentStep = -1;
    }
    s->wasPlaying = s->playing;
    if (s->playing) { process_arp(s, b0, b1); drum_arp_run(s, b1); s->arpFree = b1; }
    else { const float a0 = s->arpFree; s->arpFree = clock_add(a0, b1 - b0, &s->arpErr); process_arp(s, a0, s->arpFree); drum_arp_run(s, s->arpFree); }
}

GD_COLD static void drum_arp_shift(gd_seq *s, float w)
{
    int p;
    for (p = 0; p < 9; ++p) { s->drum[p].next -= w; if (s->drum[p].end >= 0.0f) s->drum[p].end -= w; }
}

GD_COLD void gd_seq_shift(gd_seq *s, float w)
{
    int i, k;
    s->beat -= w;
    s->bars += (int)w / 4;
    for (i = 0; i < s->nPending; ++i) s->pending[i].offBeat -= w;
    drum_arp_shift(s, w);
    for (k = 0; k < 2; ++k) for (i = 0; i < s->arp[k].nOffs; ++i) s->arp[k].offs[i].offBeat -= w;
    s->arpFree -= w;
}

/* rechnet genau wie gd_seq_advance/gd_seq_tick, damit beide denselben Block meinen */
GD_COLD long gd_seq_pattern_start(const gd_seq *s, int n)
{
    float err = s->beatErr;
    const float b1 = clock_add(s->beat, s->eng->bpm / (60.0f * s->eng->sr) * (float)n, &err);
    const long st = gd_ceill(s->beat * 4.0f - 1e-6f);
    return (float)st / 4.0f < b1 && st % clampi(s->pat.patLen, 1, GD_MAX_STEPS) == 0 ? st : -1;
}

GD_COLD void gd_seq_wrap(gd_seq *s)
{
    /* Laufzeit begrenzen (float-Genauigkeit): um ganze Pattern- und 64-Viertel-Vielfache zurueckstellen */
    const float W = 64.0f * (float)clampi(s->pat.patLen, 1, GD_MAX_STEPS);
    int i, k;
    if (s->beat >= W)
        gd_seq_shift(s, W);
    if (!s->playing && s->arpFree >= 1024.0f) {
        s->arpFree -= 1024.0f;
        drum_arp_shift(s, 1024.0f);
        for (k = 0; k < 2; ++k) for (i = 0; i < s->arp[k].nOffs; ++i) s->arp[k].offs[i].offBeat -= 1024.0f;
    }
}

GD_COLD void gd_seq_advance(gd_seq *s, int n)
{
    gd_engine *e = s->eng;
    const float b0 = s->beat, inc = e->bpm / (60.0f * e->sr) * (float)n;
    float b1;
    gd_pat_bars = (float)clampi(s->pat.patLen, 1, GD_MAX_STEPS) * 0.0625f;
    if (!s->playing) s->beatErr = 0.0f;
    b1 = clock_add(b0, inc, &s->beatErr);
    if (s->fadeOn) gd_fade_tick(s, inc);
    gd_seq_tick(s, b0, b1);
    if (s->playing) { e->beatPos = b0; e->barBase = s->bars; s->beat = b1; } else { s->beat = 0.0f; s->bars = 0; }
    gd_seq_wrap(s);
}

void gd_seq_render(gd_seq *s, float *l, float *r, int n)
{
    gd_engine *e = s->eng;
    int done = 0;
    while (done < n) {
        const int c = (n - done) < GD_CHUNK ? (n - done) : GD_CHUNK;
        gd_seq_advance(s, c);
        gd_engine_render(e, l + done, r + done, c);
        done += c;
    }
}
