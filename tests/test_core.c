/* GrooveDeck FM-1 - Offline-Tests der hardwareunabhaengigen Teile (ohne Original-Plugin). */
#include "gd_app.h"
#include "gd_ui_params.h"
#include "gd_input.h"
#include "gd_math.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FEHLER: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++fails; } } while (0)

static gd_app app, app2;
static gd_input in;
static uint8_t rows[GD_SCAN_ROWS];

static void rows_idle(void) { memset(rows, 0xFF, sizeof rows); }
static void cell(uint8_t c, int closedc) { if (closedc) rows[c >> 4] &= (uint8_t)~(1u << (c & 15)); else rows[c >> 4] |= (uint8_t)(1u << (c & 15)); }
static void scan2(void) { gd_input_scan(&in, rows, &app); gd_input_scan(&in, rows, &app); }
static int drain(gd_evt *out, int max) { int n = 0; while (app.qr != app.qw && n < max) { out[n++] = app.q[app.qr]; app.qr = (app.qr + 1u) % GD_EVQ; } return n; }

static void test_math(void)
{
    float x, me = 0, ml = 0;
    for (x = -30.0f; x < 30.0f; x += 0.00731f) { const double r = exp2(x); const double e = fabs(gd_exp2(x) - r) / r; if (e > me) me = (float)e; }
    for (x = 1e-5f; x < 1e5f; x *= 1.0011f) { const double e = fabs(gd_log2(x) - log2(x)); if (e > ml) ml = (float)e; }
    CHECK(me < 5e-7f, "gd_exp2 zu ungenau");
    CHECK(ml < 3e-6f, "gd_log2 zu ungenau");
    CHECK(gd_exp2(0.0f) == 1.0f, "gd_exp2(0) != 1");
}

static void test_input(void)
{
    gd_evt ev[32];
    int n, i, sum;
    gd_input_init(&in);
    rows_idle();
    scan2();
    CHECK(drain(ev, 32) == 0, "Ruhezustand erzeugt Ereignisse");
    cell(0x44, 1); /* Slot 14 = erste Taste */
    gd_input_scan(&in, rows, &app);
    CHECK(drain(ev, 32) == 0, "Entprellung fehlt (Ereignis nach einer Abtastung)");
    gd_input_scan(&in, rows, &app);
    n = drain(ev, 32);
    CHECK(n == 1 && ev[0].type == EV_KEY && ev[0].a == 0 && ev[0].b == 1, "Taste 1 gedrueckt");
    cell(0x44, 0); scan2(); n = drain(ev, 32);
    CHECK(n == 1 && ev[0].type == EV_KEY && ev[0].b == 0, "Taste 1 losgelassen");
    cell(0x02, 1); scan2(); n = drain(ev, 32);
    CHECK(n == 1 && ev[0].type == EV_BTN && ev[0].a == GB_PLAY, "PLAY-Button");
    cell(0x02, 0); scan2(); drain(ev, 32);
    /* Drehgeber KNOB 1 drei Rastungen im Uhrzeigersinn: 00 01 11 10 00 */
    for (i = 0; i < 3; ++i) {
        cell(0xa1, 1); gd_input_scan(&in, rows, &app);
        cell(0x91, 1); gd_input_scan(&in, rows, &app);
        cell(0xa1, 0); gd_input_scan(&in, rows, &app);
        cell(0x91, 0); gd_input_scan(&in, rows, &app);
    }
    n = drain(ev, 32);
    sum = 0;
    for (i = 0; i < n; ++i) if (ev[i].type == EV_ENC && ev[i].a == GE_K1) sum += ev[i].b;
    CHECK(sum == 3, "Drehgeber rechts: +3 erwartet");
    for (i = 0; i < 2; ++i) {
        cell(0x91, 1); gd_input_scan(&in, rows, &app);
        cell(0xa1, 1); gd_input_scan(&in, rows, &app);
        cell(0x91, 0); gd_input_scan(&in, rows, &app);
        cell(0xa1, 0); gd_input_scan(&in, rows, &app);
    }
    n = drain(ev, 32);
    sum = 0;
    for (i = 0; i < n; ++i) if (ev[i].type == EV_ENC && ev[i].a == GE_K1) sum += ev[i].b;
    CHECK(sum == -2, "Drehgeber links: -2 erwartet");
}

static void test_save_load(void)
{
    uint8_t buf[4096];
    int n, p, f, k, i, same = 1;
    float l[512], r[512];
    gd_app_init(&app2, 44100.0f);
    gd_preset_load(&app2.seq, 23);
    app2.eng.parts[GD_KBD2].p[PF_CUTOFF] = 0.3333f;
    app2.eng.g[GP_TEMPO] = 97.5f;
    app2.seq.pat.stepMask[3] = 0x8000000000000001ull;
    app2.seq.pat.patLen = 64;
    n = gd_preset_save(&app2.seq, buf, sizeof buf);
    CHECK(n > 0, "Sichern fehlgeschlagen");
    gd_app_init(&app, 44100.0f);
    CHECK(gd_preset_load_data(&app.seq, buf, n) == 0, "Laden fehlgeschlagen");
    for (p = 0; p < GD_PARTS; ++p)
        for (f = 0; f < PF_COUNT; ++f)
            if (fabsf(app.eng.parts[p].p[f] - app2.eng.parts[p].p[f]) > 1e-4f) { same = 0; printf("  Part %d Feld %d: %f / %f\n", p, f, app.eng.parts[p].p[f], app2.eng.parts[p].p[f]); }
    for (f = 0; f < GP_COUNT; ++f) if (f != GP_MASTERVOL && fabsf(app.eng.g[f] - app2.eng.g[f]) > 1e-4f) { same = 0; printf("  global %d\n", f); }
    for (p = 0; p < GD_PARTS; ++p) if (app.seq.pat.stepMask[p] != app2.seq.pat.stepMask[p]) same = 0;
    for (k = 0; k < 2; ++k) for (i = 0; i < 64; ++i)
        if (app.seq.pat.kbdNote[k][i] != app2.seq.pat.kbdNote[k][i] || app.seq.pat.kbdLen[k][i] != app2.seq.pat.kbdLen[k][i]) same = 0;
    CHECK(same && app.seq.pat.patLen == 64, "Gesicherter Stand weicht nach dem Laden ab");
    printf("  Benutzerstand: %d Byte\n", n);
    gd_app_audio(&app, l, r, 512);
}

static void test_seq_arp(void)
{
    /* Arp Up, 1/16, 1 Oktave, Akkord Dur auf einer Taste: 16 Noten pro Takt */
    gd_engine e;
    gd_seq s;
    float l[64], r[64];
    int i, notes = 0;
    unsigned seen = 0;
    gd_engine_init(&e, 44100.0f);
    gd_seq_init(&s, &e);
    e.parts[GD_KBD2].p[PF_ARP_ON] = 1;
    e.parts[GD_KBD2].p[PF_ARP_STYLE] = 0;
    e.parts[GD_KBD2].p[PF_ARP_GRID] = 3;
    e.parts[GD_KBD2].p[PF_ARP_OCT] = 0;
    e.parts[GD_KBD2].p[PF_CHORD_ON] = 1;
    e.parts[GD_KBD2].p[PF_CHORD_LEN] = 2; /* 3 Slots: 0, 4, 7 */
    {
        const int8_t *sl = gd_arp_form_slots(0);
        for (i = 0; i < 8; ++i) e.parts[GD_KBD2].p[PF_SLOT0 + i] = (float)sl[i];
    }
    e.g[GP_TEMPO] = 120.0f;
    gd_engine_update(&e);
    gd_seq_set_playing(&s, 1);
    gd_seq_key(&s, GD_KBD2, 60, 100, 1);
    for (i = 0; i < 44100 * 2 / 64; ++i) { /* 2 s = 1 Takt bei 120 BPM */
        int k;
        const unsigned before = e.parts[GD_KBD2].ageCtr;
        memset(l, 0, sizeof l); memset(r, 0, sizeof r);
        gd_seq_render(&s, l, r, 64);
        notes += (int)(e.parts[GD_KBD2].ageCtr - before);
        for (k = 0; k < GD_MAX_VOICES; ++k) if (e.parts[GD_KBD2].v[k].active && e.parts[GD_KBD2].v[k].held) seen |= 1u << (e.parts[GD_KBD2].v[k].note - 60);
    }
    CHECK(notes >= 15 && notes <= 17, "Arpeggiator: 16 Noten pro Takt erwartet");
    CHECK(seen == ((1u << 0) | (1u << 4) | (1u << 7)), "Arpeggiator: Toene C, E, G erwartet");
    printf("  Arp: %d Noten in einem Takt\n", notes);
}

/* Drum-Arp: einzelne Toene im Raster, LAENGE, Loslassen, normaler Schlag danach wieder auf PITCH */
static void test_drum_arp(void)
{
    static gd_engine e;
    static gd_seq s;
    float *q;
    int b, k, n;
    for (k = 0; k < 2; ++k) {
        unsigned last;
        float top = 0.0f;
        gd_engine_init(&e, 44100.0f);
        gd_seq_init(&s, &e);
        q = e.parts[2].p;
        q[PF_ARP_ON] = 1; q[PF_ARP_STYLE] = 0; q[PF_ARP_OCT] = 0; q[PF_ARP_LEN] = k ? 4.0f : 0.0f;
        s.pat.stepMask[2] = 1;
        gd_engine_update(&e);
        gd_seq_set_playing(&s, 1);
        last = e.parts[2].ageCtr;
        for (b = 0; b < 2750; ++b) {   /* 1 Takt bei 120 BPM */
            float l[32] = { 0 }, r[32] = { 0 };
            gd_seq_render(&s, l, r, 32);
            if (e.parts[2].arpX > top) top = e.parts[2].arpX;
        }
        n = (int)(e.parts[2].ageCtr - last);
        CHECK(n == (k ? 4 : 16), "Drum-Arp: Zahl der Schlaege");
        CHECK(fabsf(top - (k ? 0.7818f : 1.0f)) < 0.001f, "Drum-Arp: hoechster Ton");
    }
    for (k = 0; k < 8; ++k) {   /* alle Raster ueber 8 Durchlaeufe zu 4 Takten: genaue Zahl, kein Doppelschlag am Uebergang */
        unsigned last;
        gd_engine_init(&e, 44100.0f);
        gd_seq_init(&s, &e);
        q = e.parts[2].p;
        q[PF_ARP_ON] = 1; q[PF_ARP_GRID] = (float)k;
        s.pat.patLen = 64; s.pat.stepMask[2] = 1;
        gd_engine_update(&e);
        gd_seq_set_playing(&s, 1);
        last = e.parts[2].ageCtr;
        for (b = 0; b < 88190; ++b) gd_seq_advance(&s, 32);   /* knapp 128 Viertel bei 120 BPM */
        CHECK((int)(e.parts[2].ageCtr - last) == gd_roundi(128.0f / gd_arp_grid_beats(k)), "Drum-Arp: Raster ungenau");
    }
    q[PF_ARP_ON] = 0;
    gd_seq_key(&s, 2, 60, 100, 1);
    CHECK(e.parts[2].arpX == 0.0f, "Drum ohne Arp: Tonhoehe wie PITCH");
}

/* TEMPO in Pattern-Laengen: Stufe 75 + n = 2 << n Pattern, auch bei krummer Laenge und ueber das Zurueckstellen hinweg */
static void test_pattern_lfo(void)
{
    static gd_engine e;
    static gd_seq s;
    float *q;
    int b, wraps = 0;
    float last = 0.0f;
    gd_engine_init(&e, 44100.0f);
    gd_seq_init(&s, &e);
    s.pat.patLen = 7;
    q = e.parts[GD_KBD1].l2->q;
    q[L2_TYPE] = 0; q[L2_DEPTH] = 0.9f; q[L2_DEST] = 4; q[L2_SPEED] = 76.0f / (float)GD_BARSTEPS;   /* 4 Pattern = 7 Viertel */
    CHECK(gd_bar_step(q[L2_SPEED]) == 76, "Pattern-LFO: Stufe");
    gd_engine_update(&e);
    gd_seq_set_playing(&s, 1);
    for (b = 0; b < 44100 * 351 / 32; ++b) {   /* 702 Viertel bei 120 BPM */
        float l[32] = { 0 }, r[32] = { 0 };
        gd_seq_render(&s, l, r, 32);
        if (e.parts[GD_KBD1].l2->ph < last) ++wraps;
        last = e.parts[GD_KBD1].l2->ph;
    }
    CHECK(wraps == 100, "Pattern-LFO: Zahl der Durchlaeufe");
}

/* GATE: offen laeuft der Klang weiter, sonst ist er nach der Zeit zu (auch gehaltene Noten), der naechste Schlag klingt wieder */
static void test_gate(void)
{
    static const int part[3] = { 0, 7, GD_KBD2 };
    int i, open, b;
    for (i = 0; i < 6; ++i) {
        static gd_engine e;
        const int p = part[i % 3];
        open = i < 3;
        gd_engine_init(&e, 44100.0f);
        e.g[GP_CUT] = open ? 1.0f : 0.3f;   /* 50 ms */
        e.parts[p].p[PF_AMPDECAY] = 1.0f;
        gd_engine_update(&e);
        gd_engine_note_on(&e, p, 60, 100);
        for (b = 0; b < 4410 / 32; ++b) { float l[32] = { 0 }, r[32] = { 0 }; gd_engine_render(&e, l, r, 32); }
        CHECK(e.parts[p].v[0].active == open, "GATE: Klang nach 100 ms");
        gd_engine_note_on(&e, p, 60, 100);
        CHECK(e.parts[p].v[0].active, "GATE: naechster Schlag");
    }
}

/* Noise-Gate: der Ausklang endet, sobald er unter der Schwelle liegt; laute Schlaege kommen durch */
static void test_noise_gate(void)
{
    static const int part[4] = { 0, 1, 7, GD_KBD1 };
    int i, b, on[2];
    for (i = 0; i < 8; ++i) {
        static gd_engine e;
        const int p = part[i % 4];
        float pk = 0.0f;
        gd_engine_init(&e, 44100.0f);
        gd_preset_free_lfo(&e);
        e.g[GP_CUT] = i < 4 ? 1.0f : 1.25f;   /* -35 dB */
        e.parts[p].p[PF_AMPDECAY] = 0.8f; e.parts[p].p[PF_AMPEG] = 1.0f;
        gd_engine_update(&e);
        gd_engine_note_on(&e, p, 36, 100);
        for (b = on[0] = 0; b < 4 * 44100 / 32 && e.parts[p].v[0].active; ++b) {
            float l[32] = { 0 }, r[32] = { 0 };
            gd_engine_render(&e, l, r, 32);
            if (e.parts[p].meter > pk) pk = e.parts[p].meter;
        }
        on[1] = b;
        if (i < 4) printf("  Noise-Gate %d: offen %d ms", p, b * 32000 / 44100);
        else printf("  %d mit -35 dB: %d ms", p, b * 32000 / 44100);
        CHECK(pk > 0.02f, "Noise-Gate: Anschlag fehlt");
        CHECK(i < 4 || (on[1] > 50 && on[1] < 3 * 44100 / 32), "Noise-Gate: Dauer");
    }
    printf("\n");
}

/* FADE: stetig, linear, fertig nach der eingestellten Zeit; nur bei PLAY; von Hand gestellte Werte bleiben */
static void test_fade(void)
{
    static uint8_t A[4096];
    float l[32], r[32], prev, maxd = 0.0f, mid = 0.0f;
    int n, b, dur;
    gd_app_init(&app, 44100.0f);
    app.eng.parts[0].p[PF_CUTOFF] = 0.9f; app.eng.parts[0].p[PF_LEVEL] = 0.2f; app.eng.g[GP_TEMPO] = 150.0f; app.seq.pat.patLen = 16;
    app.eng.parts[GD_KBD2].l2->q[L2_DEPTH] = 0.9f;
    n = gd_preset_save(&app.seq, A, sizeof A);
    app.eng.parts[0].p[PF_CUTOFF] = 0.1f; app.eng.parts[0].p[PF_LEVEL] = 0.8f; app.eng.g[GP_TEMPO] = 120.0f;
    app.eng.parts[GD_KBD2].l2->q[L2_DEPTH] = 0.5f; app.eng.parts[1].p[PF_CUTOFF] = 0.2f;
    app.eng.g[GP_FADE] = (float)(GD_BARSTEPS + 1 + 1);   /* 2 Pattern = 8 Viertel */
    gd_engine_update(&app.eng);
    gd_seq_set_playing(&app.seq, 1);
    gd_app_audio(&app, l, r, 32);
    CHECK(gd_preset_load_data(&app.seq, A, n) == 0, "FADE: Laden");
    CHECK(fabsf(app.eng.parts[0].p[PF_CUTOFF] - 0.1f) < 1e-3f && fabsf(app.eng.g[GP_TEMPO] - 120.0f) < 0.01f, "FADE: beginnt nicht beim alten Wert");
    CHECK(app.eng.g[GP_FADE] == (float)(GD_BARSTEPS + 2), "FADE: Einstellung bleibt");
    app.eng.parts[1].p[PF_CUTOFF] = 0.33f; gd_fade_touch(&app.seq, &app.eng.parts[1].p[PF_CUTOFF]);
    prev = app.eng.parts[0].p[PF_CUTOFF];
    for (b = 0; b < 44100 * 6 / 32 && app.seq.fadeOn; ++b) {
        float v;
        gd_app_audio(&app, l, r, 32);
        v = app.eng.parts[0].p[PF_CUTOFF];
        if (fabsf(v - prev) > maxd) maxd = fabsf(v - prev);
        prev = v;
        if (app.seq.fadeLeft > 4.0f) mid = v;
    }
    dur = b * 32000 / 44100;
    printf("  FADE 2 Pattern (120 BPM): %d ms, Mitte %.3f, groesster Schritt %.4f\n", dur, (double)mid, (double)maxd);
    CHECK(dur > 3950 && dur < 4100 && fabsf(mid - 0.5f) < 0.02f && maxd < 0.008f, "FADE: Verlauf");
    CHECK(app.eng.parts[0].p[PF_CUTOFF] == 0.9f && app.eng.parts[0].p[PF_LEVEL] == 0.2f && app.eng.g[GP_TEMPO] == 120.0f && app.eng.bpm == 120.0f
          && app.eng.parts[GD_KBD2].l2->q[L2_DEPTH] == 0.9f, "FADE: Endwerte");
    CHECK(fabsf(app.eng.parts[1].p[PF_CUTOFF] - 0.33f) < 1e-3f, "FADE: Handwert ueberschrieben");
    gd_seq_set_playing(&app.seq, 0);
    gd_app_audio(&app, l, r, 32);
    app.eng.parts[0].p[PF_CUTOFF] = 0.1f;
    gd_preset_load_data(&app.seq, A, n);
    CHECK(app.eng.g[GP_TEMPO] == 150.0f, "Laden bei STOP: Tempo des Songs");
    CHECK(app.eng.parts[0].p[PF_CUTOFF] == 0.9f && !app.seq.fadeOn, "FADE: bei STOP sofort");
    app.eng.g[GP_FADE] = 0.0f; app.eng.g[GP_TEMPO] = 133.0f;   /* ohne FADE ebenso */
    gd_seq_set_playing(&app.seq, 1);
    gd_app_audio(&app, l, r, 32);
    gd_preset_load_data(&app.seq, A, n);
    CHECK(app.eng.g[GP_TEMPO] == 133.0f && app.eng.bpm == 133.0f && app.eng.parts[0].p[PF_CUTOFF] == 0.9f, "Laden bei PLAY: Tempo bleibt");
}

/* AUTO: Wechsel genau am Pattern-Anfang (auch bei verschiedenen Laengen), gleichmaessig; NUR KLANG laesst die Noten stehen */
static void test_auto(void)
{
    float l[32], r[32];
    int b, last = 0, n = 0, bad = 0, old, len;
    gd_pattern pat;
    gd_app_init(&app, 44100.0f);
    app.eng.g[GP_AUTO] = 3.0f;   /* 2 Pattern */
    gd_seq_set_playing(&app.seq, 1);
    old = app.preset; len = app.seq.pat.patLen;
    for (b = 0; b < 44100 * 100 / 32; ++b) {
        gd_app_audio(&app, l, r, 32);
        if (app.preset != old) {
            const float want = 2.0f * (float)len * 15.0f * 44100.0f / app.eng.bpm / 32.0f;
            if (app.seq.currentStep != 0 || fabsf((float)(b - last) - want) > 1.01f) ++bad;
            last = b; old = app.preset; ++n;
            len = app.seq.pat.patLen;
        }
    }
    printf("  AUTO: %d Wechsel in 100 s, falsch %d\n", n, bad);
    CHECK(n > 5 && bad == 0, "AUTO: Wechselpunkt");
    app.eng.g[GP_AUTO] = 1.0f; app.eng.g[GP_FADE] = 0.0f; old = app.preset;
    for (b = 0; b < 44100 * 20 / 32; ++b) gd_app_audio(&app, l, r, 32);
    CHECK(app.preset == old, "AUTO 2x FADE ohne FADE: kein Wechsel");
    app.eng.g[GP_SOUND] = 1.0f; app.eng.parts[GD_KBD1].p[PF_ARP_ON] = 1.0f; app.eng.parts[GD_KBD1].p[PF_SLOT0 + 2] = 9.0f;
    pat = app.seq.pat;
    gd_preset_load(&app.seq, (old + 5) % 110);
    CHECK(memcmp(&pat, &app.seq.pat, sizeof pat) == 0 && app.eng.parts[GD_KBD1].p[PF_ARP_ON] == 1.0f && app.eng.parts[GD_KBD1].p[PF_SLOT0 + 2] == 9.0f, "NUR KLANG: Noten geaendert");
    CHECK(app.eng.g[GP_SOUND] == 1.0f, "NUR KLANG: Einstellung bleibt");
    gd_app_init(&app2, 44100.0f);
    gd_preset_load(&app2.seq, (old + 5) % 110);
    for (b = 0; b < PF_A0; ++b) if (app.eng.parts[GD_KBD1].p[b] != app2.eng.parts[GD_KBD1].p[b]) { CHECK(0, "NUR KLANG: Klang nicht uebernommen"); break; }
}

/* AUSGANG, GATE, FADE, AUTO, INHALT gehoeren dem Geraet: nicht im Song, Laden laesst sie stehen; KANAL 100 gehoert zum Song */
static void test_device_settings(void)
{
    static uint8_t A[4096], B[4096];
    int n, m, k;
    gd_app_init(&app, 44100.0f);
    CHECK(app.eng.g[GP_CUT] == 1.0f && app.eng.cutT == 0.0f, "Geraet: GATE ab Werk offen");
    n = gd_preset_save(&app.seq, A, sizeof A);
    for (k = 0; k < GP_DEVICES; ++k) app.eng.g[GP_DEVICE + k] = 1.25f;
    m = gd_preset_save(&app.seq, B, sizeof B);
    CHECK(n == m && memcmp(A, B, (size_t)n) == 0, "Geraet: Einstellung im Song");
    app.eng.g[GP_LEVELMAX] = 0.7f;
    m = gd_preset_save(&app.seq, B, sizeof B);
    gd_preset_load_data(&app.seq, A, n);
    CHECK(app.eng.g[GP_LEVELMAX] == 0.5f, "KANAL 100 kommt vom Song");
    gd_preset_load_data(&app.seq, B, m);
    CHECK(fabsf(app.eng.g[GP_LEVELMAX] - 0.7f) < 1e-4f, "KANAL 100 im Song");
    for (k = 0; k < GP_DEVICES; ++k) CHECK(app.eng.g[GP_DEVICE + k] == 1.25f, "Geraet: Laden aendert Einstellung");
    B[0] = 6; B[1] = GP_MONO; B[2] = 0; B[3] = 3; B[4] = 0; B[5] = 0;   /* alter Song mit AUSGANG */
    gd_preset_load_data(&app.seq, B, 6);
    CHECK(app.eng.g[GP_MONO] == 1.25f, "Geraet: alter Song aendert AUSGANG");
}

/* PULSBREITE: bei 1/3 fehlt der dritte Oberton, kein Gleichanteil; LFO 1 und 2 erreichen sie; Drums haben das Ziel nicht */
static void test_pulse_width(void)
{
    static gd_engine e;
    int m, b, i;
    for (m = 0; m < 3; ++m) {
        double c3 = 0.0, s3 = 0.0, c1 = 0.0, s1 = 0.0, dc = 0.0;
        float *q = e.parts[GD_KBD2].p, lo = 1.0f, hi = 0.0f;
        long n = 0;
        gd_engine_init(&e, 44100.0f);
        q[PF_OSC1] = 1.0f; q[PF_OSCBAL] = 0.0f; q[PF_CUTOFF] = 1.0f; q[PF_RESO] = 0.0f; q[PF_EGINT] = 0.5f; q[PF_AMPEG] = 0.0f;
        q[PF_MODDEPTH] = 0.5f; q[PF_PW] = m ? 0.5f : 1.0f / 3.0f;
        if (m == 1) { q[PF_MODDEST] = GD_MDEST_PW; q[PF_MODDEPTH] = 1.0f; q[PF_MODSPEED] = 0.5f; q[PF_MODTYPE] = 2.0f; q[PF_MODBAR] = 0.0f; }
        if (m == 2) { float *z = e.parts[GD_KBD2].l2->q; z[L2_DEST] = GD_MDEST_PW; z[L2_DEPTH] = 1.0f; z[L2_SPEED] = 0.5f; z[L2_TYPE] = 2.0f; z[L2_BAR] = 0.0f; }
        gd_engine_update(&e);
        gd_engine_note_on(&e, GD_KBD2, 57, 100);   /* 220 Hz */
        for (b = 0; b < 2 * 44100 / 32; ++b) {
            float l[32] = { 0 }, r[32] = { 0 };
            gd_engine_render(&e, l, r, 32);
            if (e.parts[GD_KBD2].mixN < lo) lo = e.parts[GD_KBD2].mixN;
            if (e.parts[GD_KBD2].mixN > hi) hi = e.parts[GD_KBD2].mixN;
            for (i = 0; i < 32 && b >= 44100 / 32; ++i, ++n) {
                const double w = 2.0 * 3.14159265358979 * 220.0 * (double)n / 44100.0;
                c1 += l[i] * cos(w); s1 += l[i] * sin(w); c3 += l[i] * cos(3.0 * w); s3 += l[i] * sin(3.0 * w); dc += l[i];
            }
        }
        if (!m) {
            const double h1 = sqrt(c1 * c1 + s1 * s1), h3 = sqrt(c3 * c3 + s3 * s3);
            CHECK(h1 > 100.0 && h3 < 0.03 * h1 && fabs(dc) < 0.02 * h1, "PULSBREITE: Obertoene");
        } else CHECK(lo < 0.06f && hi > 0.94f, "PULSBREITE: LFO");
    }
    gd_app_init(&app, 44100.0f);
    app.part = 0; app.page = PG_LFO; app.sub = 0;
    for (i = 0; i < 20; ++i) { float l[32] = { 0 }, r[32] = { 0 }; gd_app_post_encoder(&app, GE_K1 + 3, 1); gd_app_audio(&app, l, r, 32); }
    CHECK(app.eng.parts[0].p[PF_MODDEST] == (float)(GD_MDEST_PW - 1), "PULSBREITE: bei Drums waehlbar");
}

/* LFO 2: ab Werk still, Bedienung auf den LFO-Seiten 3 und 4 aendert nur ihn, Sichern und Laden */
static void test_lfo2(void)
{
    uint8_t buf[4096];
    float old[PF_COUNT];
    const gd_pdesc *d;
    float l[64] = { 0 }, r[64] = { 0 };
    int n;
    gd_app_init(&app, 44100.0f);
    app.part = GD_KBD1; app.page = PG_LFO; app.sub = 2;
    CHECK(gd_page_count(PG_LFO, GD_KBD1) == 4, "LFO: vier Seiten");
    memcpy(old, app.eng.parts[GD_KBD1].p, sizeof old);
    d = gd_page_param(PG_LFO, 2, GD_KBD1, 1);
    CHECK(d && fabsf(gd_param_value(&app, d) - 0.5f) < 1e-6f, "LFO 2: Tiefe ab Werk 0");
    gd_app_post_encoder(&app, GE_K1 + 1, 20);
    gd_app_audio(&app, l, r, 64);
    CHECK(app.eng.parts[GD_KBD1].l2->q[L2_DEPTH] > 0.5f, "LFO 2: Regler TIEFE wirkt nicht");
    CHECK(memcmp(old, app.eng.parts[GD_KBD1].p, sizeof old) == 0, "LFO 2: Regler hat LFO 1 geaendert");
    n = gd_preset_save(&app.seq, buf, sizeof buf);
    gd_app_init(&app2, 44100.0f);
    CHECK(n > 0 && gd_preset_load_data(&app2.seq, buf, n) == 0, "LFO 2: Laden");
    CHECK(fabsf(app2.eng.parts[GD_KBD1].l2->q[L2_DEPTH] - app.eng.parts[GD_KBD1].l2->q[L2_DEPTH]) < 1e-4f, "LFO 2: nicht gesichert");
}

/* Startzustand ohne gespeicherten Song: Grundmodulation auf dem PMOD, abgeleitete Werte passen dazu */
static void test_free_lfo(void)
{
    gd_engine e;
    int p, bad = 0;
    gd_engine_init(&e, 44100.0f);
    gd_preset_free_lfo(&e);
    for (p = 0; p <= 8; ++p) if (e.parts[p].p[PF_MODDEPTH] != 0.5f || e.parts[p].md != 0.5f || e.parts[p].mdT != 0.5f) ++bad;
    CHECK(bad == 0 && e.parts[0].p[PF_PMDEPTH] > 0.7f, "Startzustand: LFO der Drums nicht frei");
}

static void test_presets_load(void)
{
    int i, bad = 0;
    for (i = 0; i < gd_num_presets; ++i) {
        int p;
        if (gd_preset_load(&app.seq, i) != 0) ++bad;
        if (app.seq.pat.patLen != 64 || app.eng.g[GP_TEMPO] < 20.0f) ++bad;
        for (p = 0; p <= 8; ++p)   /* Drums: Tonhoehe macht der PMOD, nicht der LFO */
            if (fabsf(app.eng.parts[p].p[PF_MODDEPTH] - 0.5f) > 0.001f && app.eng.parts[p].p[PF_MODDEST] < 0.5f) ++bad;
    }
    for (i = 0; i < gd_num_chan_presets; ++i) {
        const int c = gd_chan_presets[i].part;
        if (gd_chan_preset_apply(&app.seq, c, i) != 0 || (c <= 8 && app.eng.parts[c].p[PF_MODDEPTH] != 0.5f)) ++bad;
    }
    CHECK(bad == 0, "Werkspresets nicht ladbar");
    CHECK(gd_num_presets == 110, "110 Werkspresets erwartet");
    for (i = 0; i < 16; ++i) if (i != GD_ACCENT && i <= 8) CHECK(gd_chan_preset_count(i) > 0 || i == 8, "Kanal-Presets fehlen");
}

static void run_audio(gd_app *x, int blocks)
{
    float l[64], r[64];
    int i;
    for (i = 0; i < blocks; ++i) gd_app_audio(x, l, r, 64);
}

static void test_midi_leds(void)
{
    gd_midi m;
    uint8_t keys[GD_KEYS], btn[GB_COUNT], green;
    int i, k;
    memset(&m, 0, sizeof m);
    gd_app_init(&app, 44100.0f);
    run_audio(&app, 2);
    /* Kanal 10, Note 36 = Bass Drum; Running Status fuer die zweite Note */
    gd_midi_byte(&m, &app, 0x99); gd_midi_byte(&m, &app, 36); gd_midi_byte(&m, &app, 100);
    gd_midi_byte(&m, &app, 42); gd_midi_byte(&m, &app, 90);
    gd_app_audio(&app, (float[64]){0}, (float[64]){0}, 64);
    CHECK(app.flashMs[0] > 0 && app.flashMs[5] > 0, "MIDI: BD und Hat ueber Kanal 10 nicht ausgeloest");
    /* SysEx dazwischen darf nichts ausloesen */
    gd_midi_byte(&m, &app, 0xF0); gd_midi_byte(&m, &app, 0x43); gd_midi_byte(&m, &app, 0x10); gd_midi_byte(&m, &app, 0xF7);
    /* Clock 100 BPM: 24 Takte je 600 ms -> alle 25 ms */
    gd_midi_byte(&m, &app, 0xFA);
    for (i = 0; i < 24 * 8; ++i) {
        gd_midi_byte(&m, &app, 0xF8);
        run_audio(&app, 17);   /* 17 x 64 Samples = 24,7 ms */
    }
    CHECK(app.seq.playing && app.extClock, "MIDI: Start/Clock nicht erkannt");
    CHECK(fabsf(app.eng.g[GP_TEMPO] - 101.2f) < 3.0f, "MIDI: Tempo aus der Clock falsch");
    printf("  MIDI-Clock: Tempo %.1f (Soll ca. 101)\n", (double)app.eng.g[GP_TEMPO]);
    gd_midi_byte(&m, &app, 0xFC);
    run_audio(&app, 1);
    CHECK(!app.seq.playing, "MIDI: Stop nicht erkannt");
    /* LEDs im STEP-Modus = Steps des gewaehlten Kanals */
    gd_leds_compute(&app, 0, keys, btn, &green);
    for (k = 0; k < 16; ++k) {
        const int on = (int)((app.seq.pat.stepMask[app.part] >> k) & 1u);
        CHECK((keys[gd_white_key(k)] == 255) == on, "LED: Step-Anzeige stimmt nicht");
    }
    CHECK(btn[GB_SEQ] == 255 && btn[GB_PLAY] == 255 && green == 0 && btn[GB_HOME] == 255, "LED: Buttons im Stopp-Zustand");
    /* SAVE halten speichert erst nach 0,8 s */
    gd_app_post_button(&app, GB_SAVE, 1);
    run_audio(&app, 200);              /* 0,29 s */
    CHECK(!app.userValid, "SAVE: zu frueh gesichert");
    run_audio(&app, 500);              /* + 0,73 s */
    CHECK(app.userValid, "SAVE halten: nicht gesichert");
    gd_app_post_button(&app, GB_SAVE, 0);
    /* OCT halten + ALGORITHM = Transpose, Oktave bleibt */
    gd_app_post_button(&app, GB_OCTUP, 1);
    gd_app_post_encoder(&app, GE_ALGO, 3);
    gd_app_post_button(&app, GB_OCTUP, 0);
    run_audio(&app, 1);
    CHECK(app.transpose == 3 && app.octave == 0 && app.stepPage == 0, "Transpose-Kombination");
}

static void test_step_keys(void)
{
    int k, w = 0, b = 0;
    for (k = 0; k < GD_KEYS; ++k) {
        if (gd_key_white(k) >= 0) { CHECK(gd_white_key(gd_key_white(k)) == k, "Tasten: weiss falsch"); ++w; }
        if (gd_key_black(k) >= 0) { CHECK(gd_black_key(gd_key_black(k)) == k, "Tasten: schwarz falsch"); ++b; }
    }
    CHECK(w == 16 && b == 11, "Tasten: 16 weisse / 11 schwarze erwartet");
    gd_app_init(&app, 44100.0f);
    run_audio(&app, 1);
    CHECK(app.stepMode == 1, "STEP-Modus ist nicht Standard");
    app.part = 0;
    {
        const uint64_t before = app.seq.pat.stepMask[0];
        gd_app_post_key(&app, gd_white_key(5), 1); gd_app_post_key(&app, gd_white_key(5), 0);
        gd_app_post_key(&app, gd_black_key(0), 1); gd_app_post_key(&app, gd_black_key(0), 0);  /* Seite 1: keine Aenderung */
        run_audio(&app, 1);
        CHECK(app.seq.pat.stepMask[0] == (before ^ ((uint64_t)1 << 5)), "STEP: weisse Taste 6 schaltet Step 6 nicht");
    }
    /* schwarze Taste 10 = Bass waehlen; OCT- gehalten + schwarze Taste 1 = BD stumm; OCT+ + Taste 2 = SD solo */
    gd_app_post_key(&app, gd_black_key(9), 1);
    gd_app_post_button(&app, GB_OCTDN, 1);
    gd_app_post_key(&app, gd_black_key(0), 1);
    gd_app_post_button(&app, GB_OCTDN, 0);
    gd_app_post_button(&app, GB_OCTUP, 1);
    gd_app_post_key(&app, gd_black_key(1), 1);
    gd_app_post_button(&app, GB_OCTUP, 0);
    run_audio(&app, 1);
    CHECK(app.part == GD_KBD1, "STEP: schwarze Taste 10 waehlt Bass nicht");
    CHECK(app.seq.muteMask == 0 && gd_seq_muted(&app.seq, 0), "STEP: Solo hebt Mutes auf, BD schweigt durch das Solo");
    CHECK(app.seq.soloMask == 2u && gd_seq_muted(&app.seq, GD_KBD1) && !gd_seq_muted(&app.seq, 1), "STEP: OCT+ + schwarze Taste 2 setzt SD nicht solo");
    CHECK(app.octave == 0 && app.stepPage == 0 && app.part == GD_KBD1, "STEP: Mute/Solo-Kombination hat anderes veraendert");
    gd_app_post_button(&app, GB_OCTUP, 1);   /* Solo kurz: alles wieder an */
    gd_app_post_button(&app, GB_OCTUP, 0);
    run_audio(&app, 1);
    CHECK(app.seq.soloMask == 0 && app.seq.muteMask == 0 && app.stepPage == 0, "STEP: OCT+ kurz hebt Solo/Mute nicht auf");
    app.seq.soloMask = 0; app.seq.muteMask = 0;
}

/* Zwei-Kern-Pfad (Stimmen in 16er-Bus-Bloecken, Master getrennt) muss genau gd_app_audio entsprechen */
static void test_pipeline(void)
{
    enum { NB = 2000 };
    static float ref[NB][64];
    float l[64], r[64];
    gd_bus bus;
    int pass, blk, i, k, same = 1;
    for (pass = 0; pass < 2; ++pass) {
        gd_app_init(&app, 44100.0f);
        gd_app_post_button(&app, GB_PLAY, 1); gd_app_post_button(&app, GB_PLAY, 0);
        for (blk = 0; blk < NB; ++blk) {
            if (pass == 0) gd_app_audio(&app, l, r, 64);
            else for (k = 0; k < 64; k += 16) {
                for (i = 0; i < 16; ++i) l[k + i] = r[k + i] = 0.0f;
                gd_app_audio_voices(&app, &bus, 16);
                gd_engine_render_master(&app.eng, &bus, l + k, r + k);
            }
            for (i = 0; i < 64; ++i) {
                if (pass == 0) ref[blk][i] = l[i] + r[i];
                else if (ref[blk][i] != l[i] + r[i]) same = 0;
            }
        }
    }
    CHECK(same, "Zwei-Kern-Pfad weicht von gd_app_audio ab");
}

int main(void)
{
    test_math();
    test_input();
    test_save_load();
    test_seq_arp();
    test_free_lfo();
    test_lfo2();
    test_gate();
    test_pattern_lfo();
    test_noise_gate();
    test_fade();
    test_auto();
    test_device_settings();
    test_pulse_width();
    test_drum_arp();
    test_presets_load();
    test_midi_leds();
    test_step_keys();
    test_pipeline();
    if (fails) { printf("%d Test(s) fehlgeschlagen\n", fails); return 1; }
    printf("Alle Tests bestanden\n");
    return 0;
}
