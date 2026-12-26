/* GrooveDeck FM-1 - erzeugt den Demo-Song "Acid Techno 64" (64 Steps, alle Kanal-LFOs und PMODs im Einsatz)
   als Preset-Datensatz fuer das Bedienfeld (web/gd_demo.h). Von dort wird er mit "Klang aufs FM-1 senden" uebertragen.

   Bauen und erzeugen (vom Repo aus):
     cc -O1 -Icore -o /tmp/demo_acid tools/demo_acid.c (dazu alle .c aus core) -lm && /tmp/demo_acid > web/gd_demo.h

   Hinweis: braucht den Preset-Satz vor dem Umbau auf 110 Songs (Commit 7c9e3f7, Preset 76); web/gd_demo.h bleibt gueltig.

   Grundlage sind die Drum-Klaenge von "Hardfloor Rave" (Acid / Rave Acid); Pattern, Bass, Lead, LFOs und Effekte
   sind neu. */
#include "gd_preset.h"
#include "gd_seq.h"
#include <stdio.h>
#include <string.h>

static gd_engine eng;
static gd_seq seq;

enum { BD = 0, SD, TM, PC, CP, CH, OH, CY, C2, AC = GD_ACCENT, BS = GD_KBD1, LD = GD_KBD2 };

static void set(int p, int f, float v) { eng.parts[p].p[f] = v; }
static void steps(int p, const char *s)   /* 64 Zeichen: x = Step an */
{
    int i;
    for (i = 0; i < 64 && s[i]; ++i) if (s[i] == 'x') seq.pat.stepMask[p] |= (uint64_t)1 << i;
}
static void every(int p, int first, int step)
{
    int i;
    for (i = first; i < 64; i += step) seq.pat.stepMask[p] |= (uint64_t)1 << i;
}
/* LFO: Typ (0 Saege, 1 Rechteck, 2 Dreieck, 3 S&H, 4 Huelle, 5 = Sinus), Tiefe -1..1, Ziel (0..9),
   Takt-Laenge in Vierteln (0 = frei laufend mit tempo 0..1) */
static void lfo(int p, int type, float depth, int dest, int beats, float speed)
{
    static const int bl[7] = { 1, 2, 4, 8, 16, 32, 64 };
    int k = 0;
    set(p, PF_MODSINE, type == 5 ? 1.0f : 0.0f);
    set(p, PF_MODNOISE, 0.0f);
    set(p, PF_MODTYPE, (float)(type == 5 ? 0 : type));
    set(p, PF_MODDEPTH, 0.5f + 0.5f * depth);
    set(p, PF_MODDEST, (float)dest);
    set(p, PF_MODSYNC, 0.0f);
    if (beats) {
        while (k < 6 && bl[k] < beats) ++k;
        set(p, PF_MODSPEED, ((float)k + 0.5f) / 7.0f);
        set(p, PF_MODBAR, 1.0f); set(p, PF_MODLOOP, 1.0f);
    } else {
        set(p, PF_MODSPEED, speed);
        set(p, PF_MODBAR, 0.0f); set(p, PF_MODLOOP, 1.0f);
    }
}
/* PMOD (Tonhoehe): Typ 0 Saege, 1 Rechteck, 2 Dreieck, 3 S&H, 4 Huelle, 5 Zufall, 6 Sinus */
static void pmod(int p, int type, float depth, int beats, float speed)
{
    static const int bl[7] = { 1, 2, 4, 8, 16, 32, 64 };
    int k = 0;
    set(p, PF_PMTYPE, (float)type);
    set(p, PF_PMDEPTH, 0.5f + 0.5f * depth);
    if (beats) {
        while (k < 6 && bl[k] < beats) ++k;
        set(p, PF_PMSPEED, ((float)k + 0.5f) / 7.0f);
        set(p, PF_PMBAR, 1.0f); set(p, PF_PMLOOP, 1.0f);
    } else {
        set(p, PF_PMSPEED, speed);
        set(p, PF_PMBAR, 0.0f); set(p, PF_PMLOOP, 1.0f);
    }
}

/* Bass: 4 Takte, je Step Note (MIDI) oder 0 = Pause, -1 = Haltebogen (verlaengert die vorige Note = Slide) */
static void bass(void)
{
    static const int n[64] = {
        33, 33, 45, 0,  33, 33, 36, 33,  0, 33, 40, 33,  31, 33, 36, 38,
        33, 33, 45, 0,  33, -1, 36, 33,  0, 33, 40, -1,  31, 33, 45, 43,
        29, 29, 41, 0,  29, 29, 33, 29,  0, 29, 36, 29,  28, 29, 33, 36,
        31, 31, 43, 0,  31, -1, 35, 31, 40, 0,  38, 40,  43, 45, 48, 45 };
    int i, last = -1;
    for (i = 0; i < 64; ++i) {
        if (n[i] > 0) {
            seq.pat.stepMask[BS] |= (uint64_t)1 << i;
            seq.pat.kbdNote[0][i] = (uint8_t)n[i];
            seq.pat.kbdLen[0][i] = 1;
            last = i;
        } else if (n[i] < 0 && last >= 0) ++seq.pat.kbdLen[0][last];
        else last = -1;
    }
}

/* Lead: Moll-Akkorde (CHORD) als Stabs, A3 / F3 / G3 */
static void lead(void)
{
    static const int pos[] = { 2, 7, 10, 14 };
    static const int root[4] = { 57, 57, 53, 55 };
    int bar, k;
    for (bar = 0; bar < 4; ++bar)
        for (k = 0; k < 4; ++k) {
            const int s = bar * 16 + pos[k];
            seq.pat.stepMask[LD] |= (uint64_t)1 << s;
            seq.pat.kbdNote[1][s] = (uint8_t)root[bar];
            seq.pat.kbdLen[1][s] = (uint8_t)(k == 3 ? 2 : 1);
        }
}

static int build(int live, uint8_t *buf, int cap)
{
    int i, n;
    gd_engine_init(&eng, 44100.0f);
    gd_seq_init(&seq, &eng);
    if (gd_preset_load(&seq, 76) != 0) { fprintf(stderr, "Preset 76 fehlt\n"); return -1; }
    memset(&seq.pat.stepMask, 0, sizeof seq.pat.stepMask);
    for (i = 0; i < GD_MAX_STEPS; ++i) { seq.pat.kbdNote[0][i] = seq.pat.kbdNote[1][i] = 60; seq.pat.kbdLen[0][i] = seq.pat.kbdLen[1][i] = 1; }
    seq.pat.patLen = 64;

    /* ---------------------------------------------------------------- global */
    eng.g[GP_TEMPO] = 140.0f;
    eng.g[GP_GATE] = 0.45f;
    eng.g[GP_FXCHAIN] = 0.0f;
    eng.g[GP_TUBEMASTER] = 0.35f;
    eng.g[GP_FX1_TYPE] = 0.0f;  eng.g[GP_FX1_E1] = 0.45f; eng.g[GP_FX1_E2] = 0.30f;   /* REVERB: Raum, Mix */
    eng.g[GP_FX2_TYPE] = 3.0f;  eng.g[GP_FX2_E1] = 0.45f; eng.g[GP_FX2_E2] = 0.45f;   /* MOD DELAY: Zeit, Tiefe */
    eng.g[GP_FX3_TYPE] = 11.0f; eng.g[GP_FX3_E1] = 0.30f; eng.g[GP_FX3_E2] = 0.55f;   /* DISTORTION: Drive, Pegel */

    /* ---------------------------------------------------------------- Pattern */
    every(BD, 0, 4);
    steps(BD, "..............................................................x.");
    steps(SD, "...............................x........................xxxxxxxx");
    steps(TM, "..............................................xx...........x.x.x");
    steps(PC, "...x.......x..x....x.......x..x....x.......x..x....x.......x..x.");
    every(CP, 4, 8);
    steps(CH, ".xxx.xxx.xxx.xxx.xxx.xxx.xxx.xxx.xxx.xxx.xxx.xxx.xxx.xxx.xxx.x.x");
    every(OH, 2, 4);
    steps(CY, "x...............................x...............................");
    every(C2, 34, 4);
    steps(AC, "..x...x...x...x...x...x...x..xx...x...x...x...x...x...x.x.x.xxxx");
    bass();
    lead();

    /* ---------------------------------------------------------------- Kanaele, LFO und PMOD
       Drums: PMOD als Tonhoehen-Huelle (je Schlag gleich), damit die Webseite die Drums vorrechnen kann und das
       Geraet sie nur abspielt. Fassung "live" (Lasttest): freilaufende PMODs (Drift, S&H, Saege, Sinus) - dann
       rechnet das Geraet alle Drums selbst. */
    /* BD: LFO Huelle auf die Tonhoehe (Kick-Sweep), PMOD kurzer Klick nach oben */
    lfo(BD, 4, 0.56f, 0, 0, 0.35f);
    if (live) pmod(BD, 2, 0.03f, 16, 0); else pmod(BD, 4, 0.03f, 0, 0.3f);
    /* SD: Rolls im vierten Takt; LFO bleibt Rauschen auf die Tonhoehe (Teil des Snare-Klangs),
       PMOD kurzer Tonhoehen-Schnapp */
    set(SD, PF_ROLL, 1.0f);
    set(SD, PF_FXSEND, 1.0f); set(SD, PF_FXSEL, 0.0f);
    if (live) pmod(SD, 0, 0.12f, 4, 0); else pmod(SD, 4, 0.08f, 0, 0.35f);
    /* TM: LFO Huelle auf die Tonhoehe, PMOD laengere Huelle (tiefer Fall im Fill) */
    lfo(TM, 4, 0.4f, 0, 0, 0.45f);
    if (live) pmod(TM, 3, 0.1f, 1, 0); else pmod(TM, 4, 0.1f, 0, 0.5f);
    set(TM, PF_FXSEND, 1.0f); set(TM, PF_FXSEL, 1.0f);
    /* PC: LFO Dreieck ueber 4 Takte auf FX3 PEGEL (gegenlaeufig zum Drive), PMOD Huelle von unten */
    lfo(PC, 2, -0.35f, 9, 16, 0);
    if (live) pmod(PC, 3, 0.08f, 1, 0); else pmod(PC, 4, -0.06f, 0, 0.3f);
    set(PC, PF_PAN, 0.35f);
    /* CP: LFO Dreieck ueber 4 Takte auf FX1 RAUM, PMOD Huelle */
    lfo(CP, 2, 0.7f, 4, 16, 0);
    if (live) pmod(CP, 2, 0.02f, 8, 0); else pmod(CP, 4, 0.04f, 0, 0.3f);
    set(CP, PF_FXSEND, 1.0f); set(CP, PF_FXSEL, 0.0f);
    /* CH: LFO Dreieck ueber 2 Takte auf FX3 DRIVE (Acid-Verzerrung atmet), PMOD kurze Huelle */
    lfo(CH, 2, 0.7f, 8, 8, 0);
    if (live) pmod(CH, 6, 0.02f, 0, 0.55f); else pmod(CH, 4, 0.05f, 0, 0.2f);
    /* OH: LFO Saege je Takt auf FX2 TIEFE, PMOD Huelle */
    lfo(OH, 0, 0.6f, 7, 4, 0);
    if (live) pmod(OH, 2, 0.02f, 16, 0); else pmod(OH, 4, 0.03f, 0, 0.4f);
    set(OH, PF_FXSEND, 1.0f); set(OH, PF_FXSEL, 1.0f);
    /* CY: LFO Dreieck ueber 2 Takte auf FX1 MIX, PMOD Huelle von unten */
    lfo(CY, 2, 0.5f, 5, 8, 0);
    if (live) pmod(CY, 0, -0.04f, 16, 0); else pmod(CY, 4, -0.04f, 0, 0.5f);
    set(CY, PF_FXSEND, 1.0f); set(CY, PF_FXSEL, 0.0f);
    /* C2 (Ride, Takt 3-4): LFO Sinus ueber 4 Takte auf FX2 ZEIT (Flanger-Fahrt), PMOD Huelle */
    lfo(C2, 5, 0.8f, 6, 16, 0);
    if (live) pmod(C2, 2, 0.02f, 4, 0); else pmod(C2, 4, 0.03f, 0, 0.4f);
    set(C2, PF_FXSEND, 1.0f); set(C2, PF_FXSEL, 1.0f);
    set(C2, PF_PAN, 0.65f);

    /* BS: 303, LFO Dreieck ueber 4 Takte auf CUTOFF (der klassische Acid-Bogen), PMOD Dreieck fein (Analog-Drift),
       ueber FX3 DISTORTION */
    set(BS, PF_PITCH, 0.08f);      /* Glide */
    set(BS, PF_CUTOFF, 0.24f); set(BS, PF_RESO, 0.88f); set(BS, PF_EGINT, 0.85f); set(BS, PF_EGTIME, 0.24f);
    set(BS, PF_ACCSWEEP, 0.9f); set(BS, PF_OVERDRIVE, 0.55f);
    set(BS, PF_LEVEL, 0.68f);
    set(BS, PF_FXSEND, 1.0f); set(BS, PF_FXSEL, 2.0f);
    set(BS, PF_MONO, 1.0f);   /* wie die 303: eine Stimme */
    lfo(BS, 2, 0.55f, 1, 16, 0);
    pmod(BS, 2, 0.01f, 8, 0);
    /* LD: Moll-Akkord, LFO S&H je Takt auf TRANSPOSE (springt in Akkordstufen, bis +-12), PMOD Sinus-Vibrato,
       ueber FX2 MOD DELAY */
    set(LD, PF_CHORD_ON, 1.0f); set(LD, PF_CHORD_FORM, 1.0f); set(LD, PF_CHORD_LEN, 2.0f);
    set(LD, PF_CUTOFF, 0.55f); set(LD, PF_RESO, 0.35f); set(LD, PF_EGINT, 0.7f); set(LD, PF_EGTIME, 0.12f);
    set(LD, PF_LEVEL, 0.5f); set(LD, PF_PAN, 0.55f);
    set(LD, PF_FXSEND, 1.0f); set(LD, PF_FXSEL, 1.0f);
    lfo(LD, 3, 0.5f, 0, 4, 0);
    pmod(LD, 6, 0.012f, 0, 0.55f);

    strcpy(seq.name, live ? "Acid Techno 64 Last" : "Acid Techno 64");
    gd_engine_update(&eng);
    n = gd_preset_save(&seq, buf, cap);
    if (n <= 0) { fprintf(stderr, "Speichern fehlgeschlagen\n"); return -1; }
    return n;
}

int main(void)
{
    static uint8_t buf[2][4096];
    int n[2], k, i;
    for (k = 0; k < 2; ++k) if ((n[k] = build(k, buf[k], (int)sizeof buf[k])) <= 0) return 1;
    printf("/* AUTOMATISCH ERZEUGT von tools/demo_acid.c - nicht von Hand aendern. */\n");
    printf("static const char *const gd_demo_names[] = { \"Acid Techno 64\", \"Acid Techno 64 Lasttest\" };\n");
    printf("static const unsigned gd_demo_len[] = { %d, %d };\n", n[0], n[1]);
    for (k = 0; k < 2; ++k) {
        printf("static const unsigned char gd_demo_%d[] = {", k);
        for (i = 0; i < n[k]; ++i) printf("%s%d,", i % 24 ? "" : "\n    ", buf[k][i]);
        printf("\n};\n");
    }
    printf("static const unsigned char *const gd_demo_data[] = { gd_demo_0, gd_demo_1 };\n");
    return 0;
}
