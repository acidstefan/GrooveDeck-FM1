/* GrooveDeck FM-1 - Klangerzeugung (Portierung von GrooveDeck Source/Dsp.h nach C99).
   Signalkette je Kanal wie im Plugin: Quelle -> Filter (SVF oder 303-Diode/Leiter) + Filter-EG -> Amp-EG
   -> Low Boost / Distortion / Overdrive -> Level/Pan -> Tube -> FX-Send. Summe -> FX 1-3 -> Soundgoodizer
   (Auto-Pegel) -> Master-Tube -> Master-Lautstaerke.
   Unterschiede zum Plugin: keine Samples (alle Werkspresets nutzen nur die Synth-Quellen), FX-Puffer in
   16 Bit und nur ein Hall- und ein Delay-Speicher fuer alle drei FX-Einheiten (siehe gd_config.h). */
#ifndef GD_DSP_H
#define GD_DSP_H
#include <stdint.h>
#include "gd_config.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { GD_PARTS = 16, GD_ACCENT = 13, GD_AUDIOIN = 12, GD_KBD1 = 14, GD_KBD2 = 15 };
static inline int gd_is_kbd(int p) { return p >= GD_KBD1; }

/* Parameter je Kanal (Rohwerte wie im Plugin). Reihenfolge: 20 ESX-Regler, 26 Extras, Quelle, Tube, 20 Arp-Werte */
enum {
    PF_START = 0, PF_REVERSE, PF_PITCH, PF_FTYPE, PF_CUTOFF, PF_RESO, PF_EGINT, PF_LEVEL, PF_PAN, PF_EGTIME,
    PF_AMPEG, PF_ROLL, PF_FXSEND, PF_FXSEL, PF_MODTYPE, PF_MODDEPTH, PF_MODSPEED, PF_MODDEST, PF_MODSYNC, PF_MOTION,
    PF_X0, /* Extras ab hier, Reihenfolge wie gdsp::ExtraCtl */
    PF_WAVE = PF_X0, PF_LOWBOOST, PF_MODNOISE, PF_OSC1, PF_OSC2, PF_OSC2P, PF_OSCMOD, PF_OSCBAL, PF_DIST,
    PF_PMTYPE, PF_PMDEPTH, PF_PMSPEED, PF_AMPDECAY,
    PF_FLTMODEL, PF_FLTTRACK, PF_FLTFM, PF_ACCDECAY, PF_ACCSWEEP, PF_SWEEPSPD, PF_OVERDRIVE, PF_MUFFLER,
    PF_MODSINE, PF_PMBAR, PF_PMLOOP, PF_MODBAR, PF_MODLOOP,
    PF_SRC, PF_TUBE,
    PF_A0, /* Arpeggiator / Chord (nur Keyboard 1/2), Reihenfolge wie garp::Key */
    PF_ARP_ON = PF_A0, PF_ARP_HOLD, PF_ARP_STYLE, PF_ARP_GRID, PF_ARP_OCT, PF_ARP_GATE, PF_ARP_SHUFFLE, PF_ARP_ACCENT,
    PF_CHORD_ON, PF_CHORD_FORM, PF_CHORD_VOICING, PF_CHORD_LEN, PF_SLOT0,
    PF_COUNT = PF_SLOT0 + 8
};
#define GD_KF_FADE 0.97f   /* Ueberlastschutz: Ausblenden je Sample, ~5 ms bei 44,1/48 kHz */
#define GD_MDEST_N 11   /* LFO-Ziele: PITCH (BS/LD: TRANSPOSE), CUTOFF, AMP, PAN, FX1 EDIT1/2, FX2 EDIT1/2, FX3 EDIT1/2, nur BS/LD: PULSBREITE */
#define GD_MDEST_PW 10
/* PULSBREITE (BS/LD, Welle SQR) auf der bei Keyboards ungenutzten Tonquelle: 0,05 .. 0,95, Standard 0,5 */
#define PF_PW PF_SRC
/* GLIDE ART auf dem frei gewordenen Platz PF_WAVE (Plugin-Wellenform, in keinem Preset gesetzt): 0 Zeit, 1 Intervall */
#define PF_GLIDEMODE PF_WAVE
/* MONO (BS/LD) auf dem bei Keyboards ungenutzten PF_REVERSE: neue Note blendet ausklingende Noten aus (wie die 303) */
#define PF_MONO PF_REVERSE
/* DUCKING auf dem in keinem Preset gesetzten PF_MOTION: so weit senkt die Bassdrum diesen Kanal ab, 0..1 = 0..24 dB bei
   GOODIZER 100 %, darunter anteilig; Standard 0 (aus) */
#define PF_DUCK PF_MOTION
/* Drums ohne Tonquelle belegen freie BS/LD-Felder: CP KLATSCHER (0..4 = 1..5) und ABSTAND (0..1 = 5..25 ms, Mitte 11 ms),
   CH/OH/CY/C2 Mischung Metall/Rauschen (Mitte = beide voll) */
#define PF_CLAPN PF_OSC1
#define PF_CLAPGAP PF_OSCBAL
#define PF_METALMIX PF_OSCBAL
/* Drum-Arp: LAENGE (0 = bis zum naechsten Schlag, sonst Steps) auf dem bei Drums ungenutzten Akkord-Voicing */
#define PF_ARP_LEN PF_CHORD_VOICING
float gd_cut_time(float x);    /* GATE: 10 ms bis 2 s, 0 = offen, ueber 1: Noise-Gate, -Schwelle (linear, -59 .. -6 dB) */
float gd_clap_gap(float x);   /* ABSTAND in Sekunden */
/* TEMPO von LFO/PMOD im TAKT-Modus (PF_MODBAR/PF_PMBAR = 3): Stufe 0..74, gespeichert als Stufe / 74:
   0..11 = 1/32T 1/32 1/16T 1/16 1/8T 1/8 1/4T 1/4 1/2T 1/2 1/1T 1/1 (T: Triole, 2/3 der Laenge), 12..74 = 2, 3 .. 64 Takte.
   Aeltere Einteilungen rechnet gd_preset.c beim Laden um: 1 = 7 Stufen (1..64 Viertel), 2 = 69 Stufen ohne Triolen */
#define GD_BARSTEPS 74
#define GD_BARTOP 80   /* 75..80: 2, 4 .. 64 Pattern (Wert k/74, also ueber 1) */
#define GD_BAR1 11          /* Stufe fuer 1 Takt */
#define GD_BARMODE 3.0f
int gd_bar_step(float speed);   /* Reglerwert -> Stufe */
extern float gd_pat_bars;       /* Pattern-Laenge in Takten, setzt der Sequencer */
float gd_bar_rate(int k);   /* Durchlaeufe je Takt */
/* LFO AN/AUS auf dem in keinem Preset gesetzten PF_START: 1 an (Standard), 0 aus; Tiefe und Tempo bleiben erhalten */
#define PF_LFOON PF_START
#define PF_LFOTOP (PF_MODLOOP + 1)   /* hoechstes Feld des LFOs + 1 */
/* Zaehlt TEMPO von LFO (pm 0) bzw. PMOD (pm 1) in Takten? Beim Typ EG ist es immer die Huellkurvenzeit */
float gd_powx(float b, float e);   /* b^e, log2(x): nicht eingesetzte Fassungen aus gd_dsp.c */
float gd_log2x(float x);
int gd_mod_eg(const float *q, int pm);
int gd_mod_bars(const float *q, int pm);

/* globale Parameter */
enum {
    GP_TEMPO = 0, GP_GATE, GP_FXCHAIN, GP_TUBEMASTER, GP_GOODON, GP_GOODAMT, GP_GOODSTYLE, GP_GOODAUTO, GP_MASTERVOL,
    GP_FX1_TYPE, GP_FX1_E1, GP_FX1_E2, GP_FX2_TYPE, GP_FX2_E1, GP_FX2_E2, GP_FX3_TYPE, GP_FX3_E1, GP_FX3_E2,
    GP_LEVELMAX,   /* Kanalpegel 100 entspricht diesem Anteil (Headroom fuer Summe und Effekte), Standard 50 % */
    /* ab GP_MONO: Einstellungen des Geraets. Sie stehen nicht im Song; der FM-1 merkt sie sich selbst (project.c) */
    GP_MONO,       /* Ausgang: 0 stereo, 1 mono, 2 mono nur links, 3 mono nur rechts */
    GP_CUT,        /* GATE: jeder Klang wird nach dieser Zeit geschlossen (gd_cut_time), 1 = offen, darueber Noise-Gate */
    GP_FADE,       /* FADE: 0 aus, sonst Stufe + 1 wie gd_bar_rate */
    GP_AUTO,       /* Schleife ueber die Speicherplaetze: 0 aus, 1 = 2x FADE, 2.. = 1, 2, 4 .. 64 Pattern */
    GP_SOUND,      /* Preset-Wechsel bei PLAY: 0 komplett, 1 nur Klang (Noten, Laenge, Arp und Akkorde laufen weiter) */
    GP_COUNT,
    GP_DEVICE = GP_MONO, GP_DEVICES = GP_COUNT - GP_MONO
};

typedef struct {
    float ic1, ic2, a1, a2, a3, k;
} gd_svf;

typedef struct {
    float s[4];
    float g, k, comp, open;
} gd_ladder;

#define GD_CHORD_MAX 8
#if defined(GD_FM1OPEN) && GD_FM1OPEN
#define GD_OLD_PARTS 0
#define GD_KIT 0   /* vorgerechnete Drums: am Geraet seit 2026-12-22 nicht mehr benutzt (umgehen soft_edges, gelten nur bis zum ersten Reglerdreh) */
#else
#define GD_OLD_PARTS 1
#define GD_KIT 1
#endif
#define GD_POOL ((GD_OLD_PARTS ? GD_PARTS - 2 : 9) + 2 * GD_MAX_VOICES)   /* Drums eine Stimme, BS/LD je GD_MAX_VOICES */
typedef struct {
    uint8_t active, held, accent, stage;
    int note;
    float vel;
    unsigned age;
    float t;
    float ph1, ph2;
    uint32_t mph[3];   /* sechs Metall-Oszillatoren, je zwei 16-Bit-Phasen in einem Wort (oberstes Bit = Rechteck) */
    float kf;          /* >0: Stimme wird wegen Ueberlast schnell ausgeblendet (Faktor) */
    const int16_t *smp;   /* Drum-Sample aus dem Kit (statt Synthese), NULL: live */
    uint32_t spos, slen;
    float sg;
    float sfr;          /* Drum-Sample: Nachkommastelle der Leseposition (Tonhoehe per LFO/PMOD) */
    float amp, nat, fenv, menv, pmenv, semis, nlp, hpA, lbLp, lbLp2, o2, fmOut, mufLp, mufLp2;
    uint32_t rng;
    int fcnt;
    gd_svf svf;
    gd_ladder lad;
    float opG;         /* Ein-Pol-Koeffizient der Stufen ohne Resonanz (Zustand in lad.s) */
    /* Akkord (paraphon): weitere Noten derselben Stimme, nur eigene Oszillatoren; Filter, Verzerrung und Huellkurve
       rechnet die Stimme einmal fuer alle */
    float fOct, fRes, fBase;   /* Stand der Filterkoeffizienten: neu gerechnet wird nur bei hoerbarer Aenderung */
    int fKey;
    int mOk;                   /* Modulation am Ende des vorigen Blocks (vmod_setup) gueltig */
    float mB, pB, uB, lB, rB;
    float last, tail;          /* letzter Ausgabewert; Rest der abgeschnittenen vorigen Note, laeuft in ~2 ms aus (kein Knacks) */
    int nx;
    float xr[GD_CHORD_MAX - 1], xph1[GD_CHORD_MAX - 1], xph2[GD_CHORD_MAX - 1], xo2[GD_CHORD_MAX - 1];
} gd_voice;

typedef struct { float g, tb, is; } tube_k;   /* Roehrenstufe: Verstaerkung, Ruhelage, Ausgleich */

/* zweiter LFO je Kanal: rechnet je Block einen Wert fuer den ganzen Kanal (Anfang a, Ende b), Ziele wie LFO 1.
   q[]: Reglerwerte in dieser Reihenfolge, gespeichert als Preset-Datensatz 10 */
enum { L2_TYPE = 0, L2_DEPTH, L2_SPEED, L2_DEST, L2_SYNC, L2_NOISE, L2_SINE, L2_BAR, L2_LOOP, L2_ON, L2_COUNT };
extern const uint8_t gd_l2_field[L2_COUNT];   /* zugehoerige Felder von LFO 1 */
float gd_l2_default(int f);
typedef struct {
    float q[L2_COUNT];
    float ph, sh, sm, env, inc, envC, md, a, b, pLA, pRA;   /* pLA, pRA: Panorama am Blockanfang */
    int8_t dest, type;   /* dest -1: aus */
} gd_lfo2;

typedef struct {
    gd_voice *v;      /* Zeiger in gd_engine.pool (gd_engine_bind); nv Stimmen */
    int nv;
    gd_lfo2 *l2;      /* Zeiger in gd_engine.l2 */
    unsigned ageCtr;
    float p[PF_COUNT];
    /* abgeleitete Koeffizienten (gd_part_update) */
    float sweep, sweepCoef, accCoef, mufA, decayCoef, natCoef, glideCoef, glideRate, mufTwo, menvCoef, ampCoef, pmCoef, lbA, lbG;
    float lfoRate, plfoRate, cutBase, erBase, osc2Ratio, pitchRatio;
    float mixT, mixN;   /* CLAP: Abstand und Ende der Klatscher (s); HH/CY: Anteil Metall und Rauschen (1 = voll);
                           BS/LD: Pulsbreite samt LFOs am Anfang und Ende des Blocks */
    float arpX;         /* Drum-Arp: Tonhoehenfaktor - 1 (0 = PITCH) */
    float clapCoef;     /* CLAP: Ausklang waehrend der Klatscher */
    float lfoPh, plfoPh, lfoSh, plfoSh, lfoSm;
    uint32_t rng;
    uint8_t rolling;
    uint16_t quietN;    /* Noise-Gate: Samples unter der Schwelle */
    int rollNote;
    float rollVel, rollCnt, lastNote;
    float rollVel0;   /* Anschlag der ausloesenden Note (ECHO/FLAM) */
    float meter;      /* Spitzenpegel des Kanals (Mixer-Anzeige), faellt je Block ab */
    int rollIdx;      /* Wiederholungen seit der Note (SCHNELLER/LANGSAMER/ECHO/FLAM) */
    float xl, yl, xr, yr;
    float se[4];      /* soft_edges: Zustand links/rechts */
    tube_k tk;
    float lfoInc, plfoInc;   /* LFO-Phasenschritt je Sample */
    float menvC, pmC; /* Huellkurven-Faktor (LFO, PMOD) fuer einen ganzen Block */
    float fxEnv;      /* Huellkurven-LFO fuer Effekt-Ziele (je Part, nicht je Stimme) */
    int smpPm;        /* Drum-Sample: Tonhoehe beim Abspielen (1 LFO, 2 PMOD), aus gd_part_update */
    int lfoLag;       /* Samples, um die der Effekt-LFO nachhinkt (laeuft ohne Stimme nur jeden vierten Block) */
    float fxVal;      /* letzter Wert des Effekt-LFO */
    int fxd;          /* Effekt-Ziel des LFO (0..5, 6 = PULSBREITE) oder -1, aus gd_part_update */
    float md, mdT;    /* wirksame LFO-Tiefe (PF_MODDEPTH, bei LFO AUS 0,5) und ihr Ziel; Umschalten in ~10 ms, knackfrei */
    int lfoOn;        /* 2 an, 1 aus, 0 noch nie berechnet */
    int need;         /* LFO/PMOD laufen (lfo_needed), aus gd_part_update */
    int lean;         /* Drum ohne LFO auf Pegel/Pan: kurzer Rechenweg drum_lean, aus part_update */
    int fopen;        /* Tiefpass ganz offen, nichts moduliert ihn: Filter entfaellt */
    float gl, gr;     /* Pegel links/rechts = gm * panL/panR */
    float gm, panL, panR;   /* Drums (kurzer Weg): Roehre rechnet mono mit gm, danach Panorama */
    int chordMask;    /* Tonstufen (Bit 0..11) fuer LFO-TRANSPOSE bei BS/LD; 0xFFF = Halbtoene */
} gd_part;

typedef struct gd_fx gd_fx;
struct gd_fx {
    int type, fcnt, decCnt, delayRes, revRes, wp;
    int ci[2][8], ai[2][4];
    float clp[2][8];
    float e1, e2, env, decL, decR, eqE1, eqE2;
    float lfo, grainPh, psPh, grainOff[2];
    int modded;   /* EDIT1/2 werden gerade von LFOs moduliert (Master glaettet, fx_set setzt nicht hart) */
    uint32_t rng;
    float phZ[2][4], phFb[2];
    float bq[5], bqZ[2][2];
    gd_svf formA, formB, filt, filt2, svfA[2], svfB[2], svfF[2], svfF2[2];   /* LPF/HPF: zwei Stufen = 24 dB */
};

typedef struct {
    uint8_t on, autoLvl, half;
    float prevM;
    float amt;
    int style, cnt;
    float pIn, pOut, pC, ga;
    gd_svf bp[12];
    float e[12], eC, aLow, aHigh, lpL[2], lpH[2], env, gr, gLo, gHi, kLo, kHi, makeup, satD, satK;
    float bands[12]; /* Analyseanzeige 0..1 */
} gd_good;

typedef struct {
    float sr, bpm, beatPos, relCoef;
    int barBase;      /* Takte, um die beatPos seit PLAY zurueckgestellt wurde (gd_seq_wrap); fuer LFO im TAKT-Modus */
    /* Drum-Kit: von der Webseite vorgerechnete Drum-Stimmen (gd_kit.h); werden abgespielt, solange die Part-Parameter
       exakt dem gerenderten Stand entsprechen (Schluessel), sonst wird live synthetisiert */
    const struct gd_kit_entry *kitE;
    const int16_t *kitPcm;
    int kitN, baking;
    int keepNotes;  /* waehrend des Ladens: Arp- und Akkordwerte behalten (GP_SOUND) */
    int rollTrig;   /* intern: note_on kommt aus einer Roll-Wiederholung */
    int shed;   /* Ueberlaststufe (0 aus, 1: Release-Fahnen kuerzen, 2: zusaetzlich alte Stimmen/Drum-Fahnen), von aussen gesetzt */
    float g[GP_COUNT];
    float cutT;        /* GATE in s, 0 = offen, < 0: -Schwelle des Noise-Gates */
    gd_part parts[GD_PARTS];
    gd_voice pool[GD_POOL];
    gd_lfo2 l2[12];   /* BD..C2, BS, LD; der letzte fuer Kanaele ohne LFO 2 (immer aus) */
    gd_fx fx[3];
    gd_good good;
    float mGain, mxl, myl, mxr, myr;
    float meterL, meterR;
    uint32_t prof[3];  /* Geraet: Rechenzeit Drums, BS, LD (Timer-Takte, Anzeige beim Spielen) */
#if defined(GD_MESS) && GD_MESS
    uint32_t mt[3], mn[3];   /* Messfassung: Zeit und Stimmen-Bloecke je Rechenweg der Drums (kurz, voll, Sample) */
#endif
    float fxMod[6];   /* LFO-Modulation der FX-Parameter (FX1 E1, FX1 E2, ...), Mittel aller zugreifenden LFOs */
    float duckT, duckD;   /* Absenkung durch die Bassdrum: restliche Samples, aktuelle Absenkung in Oktaven (6 dB) */
    int quiet;         /* Samples ohne Eingang und mit stummem Ausgang (Master wird dann uebersprungen) */
    uint32_t activity; /* Bit je Part: Note seit letztem Abholen */
} gd_engine;

/* Rechenblock: am Geraet auch das Sequencer-Raster (0,73 ms). 16 Samples kosteten dort je Haeppchen zu viel Verwaltung
   (fester Anteil ~13 % fuer die Drums und ~16 % fuer Sequencer/Bedienung von Kern 1) */
#ifndef GD_BLK
#define GD_BLK 32
#endif
typedef struct { float b[4][2][GD_BLK]; int c; } gd_bus;

/* ---------------------------------------------------------------- Drum-Kit (vorgerechnete Drum-Stimmen)
   Kit im Speicher: gd_kit_head, dann count Eintraege, dann int16-Samples (Skala 2.0 = 32768, mono, vor Pan/Level).
   Erstellt von gd_kit_build (Webseite), geprueft und benutzt von gd_engine_set_kit (Geraet). */
#define GD_KIT_MAGIC 0x3154494Bu   /* "KIT1" */
#define GD_KIT_MAX 24
#define GD_KIT_SECONDS 2
typedef struct gd_kit_entry { uint32_t key, off, len; uint8_t part, vel, pad[2]; } gd_kit_entry;
typedef struct { uint32_t magic, count, bytes, sum; } gd_kit_head;
uint32_t gd_part_bake_key(const gd_engine *e, int part);
int gd_part_bakeable(const gd_engine *e, int part);
/* rendert eine Drum-Stimme (Part 0..11, Anschlag vel127) nach out; tmp: Arbeitskopie der Engine.
   Rueckgabe: Laenge in Samples, 0 nicht vorrechenbar oder zu lang */
int gd_engine_bake(gd_engine *tmp, const gd_engine *src, int part, int vel127, int16_t *out, int maxLen);
/* baut ein Kit fuer die vorrechenbaren Drum-Parts in buf; used: Bit 2*part (Anschlag 100) / 2*part+1 (Akzent 127).
   Reicht cap nicht, bleiben die billigsten Stimmen live. Rueckgabe Bytes, <0 Fehler */
int gd_kit_build(gd_engine *tmp, const gd_engine *src, uint8_t *buf, int cap, uint32_t used);
/* prueft ein Kit (Kopf, Pruefsumme) und haengt es an die Engine; NULL/ungueltig: Kit aus. Rueckgabe Eintraege */
int gd_engine_set_kit(gd_engine *e, const uint8_t *kit, uint32_t bytes);
uint32_t gd_kit_sum(const uint8_t *p, uint32_t n); /* Bus 0 trocken, 1-3 FX-Sends */

/* Standardwerte wie GrooveDeckProcessor::resetPatch (masterVol bleibt erhalten) */
void gd_engine_init(gd_engine *e, float sampleRate);
void gd_engine_reset_patch(gd_engine *e);
float gd_part_default(int part, int field);
float gd_global_default(int id);
void gd_engine_update(gd_engine *e);
void gd_engine_update_global(gd_engine *e);           /* nur Tempo, GATE, Goodizer und Effekte */
void gd_engine_update_part(gd_engine *e, int part);   /* nach Aenderung von Parametern nur eines Kanals */ /* nach Parameteraenderungen aufrufen (pro Block genuegt) */
/* mehrere Noten als eine Stimme (BS/LD: Akkord); Note-aus mit note[0] */
void gd_engine_notes_on(gd_engine *e, int part, const int *note, int n, int vel127);
void gd_engine_note_on(gd_engine *e, int part, int note, int vel127);
void gd_engine_arp_hit(gd_engine *e, int part, int semi, int vel127);   /* Drum-Arp: ein Schlag, Halbtoene ueber PITCH */
void gd_engine_note_off(gd_engine *e, int part, int note);
void gd_engine_all_off(gd_engine *e);
/* addiert n Stereo-Samples auf l/r */
void gd_engine_render(gd_engine *e, float *l, float *r, int n);
/* dasselbe in zwei Haelften (fuer zwei Kerne): Stimmen -> Busse, Busse -> FX/Master */
void gd_engine_render_voices(gd_engine *e, gd_bus *bus, int c);
void gd_engine_render_master(gd_engine *e, const gd_bus *bus, float *l, float *r);
float gd_master_gain(float v);

#ifdef __cplusplus
}
#endif
#endif
