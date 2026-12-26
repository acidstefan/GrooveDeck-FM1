/* GrooveDeck FM-1 - Step-Sequencer (16-64 Steps), Keyboard-Routing, Arpeggiator/Chord-Laufzeit.
   Entspricht dem Sequencer-Teil von GrooveDeckProcessor::processBlock / kbdIn / processArp. */
#ifndef GD_SEQ_H
#define GD_SEQ_H
#include <stdint.h>
#include "gd_dsp.h"
#include "gd_arp.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint64_t stepMask[GD_PARTS];
    uint8_t kbdNote[2][GD_MAX_STEPS];
    uint8_t kbdLen[2][GD_MAX_STEPS];
    int patLen;
} gd_pattern;

typedef struct { float offBeat; uint8_t part, note; } gd_pending;
typedef struct { float offBeat; uint8_t note; } gd_arp_off;

typedef struct {
    uint8_t phys[128], route[128];
    uint8_t cn[128];      /* CHORD: erste Note des Akkords je Taste (der Akkord ist eine Stimme) */
    uint8_t held[16];
    int nHeld, down, lastVel, wasOn;
    int seqLatch;    /* held[] stammt aus gesetzten Noten (ARP AUF = STEPS) */
    uint32_t rng;
    gd_arp_off offs[4];    /* je Rasterschritt eine Note, GATE hoechstens ein Schritt: selten mehr als zwei */
    int nOffs;
    int16_t user[GA_USER_STYLES][GA_STEPS];
} gd_arp_rt;

/* Drum-Arp: laufender Lauf eines Drum-Kanals (Zeiten in Vierteln; end < 0: bis zum naechsten Schlag) */
typedef struct { float next, end; uint8_t on, vel, live; uint16_t k; } gd_drum_arp;

#define GD_FADE_ROWS 12   /* BD..C2, BS, LD, global */
#define GD_FADE_N 23
typedef struct {
    gd_engine *eng;
    gd_pattern pat;
    int playing, wasPlaying, seqOn, currentStep;
    float beat, arpFree;
    int bars;                /* Takte, um die beat seit PLAY zurueckgestellt wurde */
    float beatErr, arpErr;   /* Rundungsrest der beiden Uhren (gd_seq_advance): ohne ihn driftet das Tempo */
    uint16_t muteMask;
    uint16_t soloMask;   /* gesetzt: nur diese Kanaele (und die Accent-Spur) klingen */
    int transpose;       /* TRANSPOSE (Halbtoene) fuer die gesetzten BS/LD-Noten beim Abspielen */
    gd_pending pending[48];   /* 9 Drums und je bis 16 ausklingende Noten BS/LD */
    int nPending;
    gd_arp_rt arp[2];
    gd_drum_arp drum[9];
    uint16_t fadeT[GD_FADE_ROWS][GD_FADE_N];   /* Ziele der Blende (gd_fade_tick), Wert * 10000 */
    uint8_t fadeK[GD_FADE_ROWS][GD_FADE_N];    /* wovon die Werte vor dem Laden abhingen */
    float fadeLeft;      /* restliche Viertel */
    uint8_t fadeOn, fadePos;
    char name[24];       /* Name des Stands (Preset-Datensatz 9; Werkspreset: sein Name) */
} gd_seq;

void gd_pattern_clear(gd_pattern *p);
void gd_seq_init(gd_seq *s, gd_engine *e);
void gd_seq_set_playing(gd_seq *s, int on);
/* Live-Noten (Tastatur, MIDI-In): Keyboard-Parts laufen ueber Arp/Chord, Drums direkt */
void gd_seq_key(gd_seq *s, int part, int note, int vel, int on);
void gd_seq_panic(gd_seq *s);
/* Sequencer + Engine fuer n Samples; addiert auf l/r */
void gd_seq_render(gd_seq *s, float *l, float *r, int n);
void gd_seq_read_arp(const gd_seq *s, int part, gd_arp_params *P);
/* Einzelschritte (fuer die Aufteilung auf zwei Kerne): Ereignisse im Beat-Fenster [b0, b1), Laufzeitbegrenzung */
void gd_seq_advance(gd_seq *s, int n);   /* Sequencer um n Samples weiter (Ereignisse, Uhr, Wrap), ohne Klang */
void gd_seq_tick(gd_seq *s, float b0, float b1);
void gd_seq_wrap(gd_seq *s);
long gd_seq_pattern_start(const gd_seq *s, int n);   /* beginnt in den naechsten n Samples das Pattern? Step seit PLAY, sonst -1 */
void gd_seq_shift(gd_seq *s, float w);               /* Uhr um w Viertel zurueckstellen */

#ifdef __cplusplus
}
#endif
int gd_seq_muted(const gd_seq *s, int part);
void gd_seq_arp_user_reset(gd_seq *s);   /* stumm durch Mute oder durch Solo anderer Kanaele */
#endif
