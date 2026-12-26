/* GrooveDeck FM-1 - Reglerseiten: welche Parameter die Knoepfe 1-4 auf welcher Seite bedienen. */
#ifndef GD_UI_PARAMS_H
#define GD_UI_PARAMS_H
#include "gd_app.h"

enum { SC_NONE = 0, SC_GLOBAL, SC_PART, SC_PATLEN, SC_CHAN, SC_MUTE, SC_TRANSP, SC_MODE, SC_LTYPE };   /* SC_MODE: field = TAKT-Feld, field+1 = LOOP-Feld (LFO: 4/5 = BPM SYNC); SC_LTYPE: LFO-Form inkl. NOISE/SINUS */
enum { U_NONE = 0, U_PCT, U_DB, U_PAN, U_HZ, U_BIP, U_TIME, U_PITCH, U_OSC2, U_GLIDE, U_BAL, U_MODSPD, U_HEAD, U_BPM, U_STEPS, U_ST, U_FX, U_DUCK, U_GAP, U_ALEN, U_CUT, U_FADE, U_AUTO };
enum { PK_CONT = 0, PK_CHOICE, PK_SWITCH, PK_INT, PK_TEMPO, PK_STYLE, PK_FORM, PK_GRID, PK_VOICING, PK_CHAN, PK_PCT };

typedef struct {   /* 16 Byte am Geraet (gut 120 Stueck im Abbild) */
    const char *label;
    uint8_t scope, kind, field;
    uint8_t unit;             /* Anzeige mit Einheit (U_*), intern bleibt der Wert 0..1 */
    int16_t lo, hi;           /* PK_CONT/PK_PCT: Tausendstel, sonst ganzzahlig */
    const char *const *names; /* PK_CHOICE: Namen je Wert (Index = Wert) */
} gd_pdesc;

static inline float gd_pdesc_lo(const gd_pdesc *d) { return (d->kind == PK_CONT || d->kind == PK_PCT) ? (float)d->lo * 0.001f : (float)d->lo; }
static inline float gd_pdesc_hi(const gd_pdesc *d) { return (d->kind == PK_CONT || d->kind == PK_PCT) ? (float)d->hi * 0.001f : (float)d->hi; }
const gd_pdesc *gd_page_param(int page, int sub, int part, int knob);
const char *gd_page_name(int page);
int gd_page_count(int page, int part);                 /* Unterseiten (erneutes Druecken der Taste) */
const char *gd_page_title(int page, int sub, int part);
const char *gd_part_short(int part);
float gd_param_value(const gd_app *a, const gd_pdesc *d);
void gd_param_format(const gd_app *a, const gd_pdesc *d, char *buf, int cap);
const char *gd_param_label(const gd_app *a, const gd_pdesc *d, char *buf, int cap); /* FX EDIT: Name je Effekttyp */
const uint8_t *gd_param_order(const gd_pdesc *d);
int gd_param_index(const gd_pdesc *d, float v);   /* Stelle am Regler */
float gd_param_norm(const gd_app *a, const gd_pdesc *d); /* 0..1 fuer den Balken */
int gd_pmod_step(const float *q);
float gd_param_pos(const gd_app *a, const gd_pdesc *d, float v);      /* Reglerkurve: Rohwert -> Position */
float gd_param_from_pos(const gd_app *a, const gd_pdesc *d, float p); /* Position -> Rohwert */
#endif
