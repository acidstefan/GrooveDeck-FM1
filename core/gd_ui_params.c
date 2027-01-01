/* GrooveDeck FM-1 - Reglerseiten und Werteanzeige. */
#include "gd_ui_params.h"
#include "gd_math.h"
#include "gd_fmt.h"
#include <string.h>

static const char *const N_FTYPE[] = { "LPF", "HPF", "BPF", "BPF+" };
static const char *const N_FMODEL[] = { "12 dB", "18 dB", "24 dB", "36 dB" };
static const char *const N_MDEST[GD_MDEST_N] = { "PITCH", "CUTOFF", "AMP", "PAN", "", "", "", "", "", "", "PULSBREITE" };   /* 4..9: FX-Parameter, Name je Effekttyp */
static const char *const N_WAVE[] = { "SAW", "SQR", "TRI" };
static const char *const N_OSCMOD[] = { "AUS", "RING", "SYNC", "CROSS" };
static const char *const N_SRC[] = { "SAMPLE", "SINUS", "DREIECK" };
static const char *const N_CLAPN[] = { "1", "2", "3", "4", "5" };
static const char *const N_ONOFF[] = { "AUS", "AN" };
static const char *const N_FXTYPE[] = { "REVERB", "SYNC DLY", "SHORT DLY", "MOD DLY", "GRAIN", "CHO/FLG", "PHASER", "RING MOD",
                                        "TALK MOD", "PITCH", "COMP", "DIST", "DECIM", "EQ", "LPF", "HPF" };
static const char *const N_FXSEL[] = { "FX1", "FX2", "FX3" };
static const char *const N_CHAIN[] = { "KEINE", "1>2", "2>3", "1>2>3" };
static const char *const N_STYLE[] = { "AUSGEW.", "PUNCH", "WARM", "HELL", "BREIT" };
static const char *const N_SWEEP[] = { "FAST", "NORMAL", "SLOW" };
static const char *const N_ROLL[] = { "AUS", "1/32", "1/16", "1/24", "1/48", "1/64", "SCHNELLER", "LANGSAMER", "ECHO", "FLAM" };
static const char *const N_STEREO[] = { "STEREO", "MONO", "NUR LINKS", "NUR RECHTS" };
static const char *const N_SOUND[] = { "KOMPLETT", "NUR KLANG" };
static const char *const N_ARPSRC[] = { "TASTEN", "HALTEN", "STEPS" };

static const char *const N_PMTYPE[] = { "SAW", "SQR", "TRI", "S&H", "EG", "NOISE", "SINUS" };
static const char *const N_MUFF[] = { "AUS", "5k 6dB", "2.2k 6dB", "8k 6dB", "3.5k 6dB", "1.2k 6dB", "8k 12dB", "5k 12dB", "3.5k 12dB", "2.2k 12dB", "1.2k 12dB", "600 12dB", "250 12dB" };
static const char *const N_AMPEG[] = { "HALTEN", "AUSKLINGEN" };
static const char *const N_GLIDE[] = { "ZEIT", "INTERVALL" };
static const char *const N_LMODE[] = { "EINMAL", "LOOP", "TAKT", "TAKT+LOOP", "BPM EINMAL", "BPM LOOP" };

/* lo/hi: stufenlose Werte (PK_CONT, PK_PCT) in Tausendsteln, sonst ganzzahlig (gd_pdesc_lo/hi) */
#define P(l, f, k, lo, hi, n) { l, SC_PART, k, f, 0, lo, hi, n }
#define G(l, f, k, lo, hi, n) { l, SC_GLOBAL, k, f, 0, lo, hi, n }
#define U(l, f, u) { l, SC_PART, PK_CONT, f, u, 0, 1000, 0 }
#define GU(l, f, lo, hi, u) { l, SC_GLOBAL, PK_CONT, f, u, lo, hi, 0 }
#define K_RESO { "RESO", SC_PART, PK_CONT, PF_RESO, U_PCT, 0, 2000, 0 }   /* ueber 100 %: pfeift selbst */
#define SW(l, f, n) P(l, f, PK_SWITCH, 0, 1, n)
#define CH(l, f, hi, n) P(l, f, PK_CHOICE, 0, hi, n)

/* Seiten: jede Taste schaltet bei erneutem Druck durch ihre Unterseiten (Anzahl je Taste und Kanalart).
   HOME: Schnellzugriff (Spuren, Mixer). SEL: alle Einstellungen des Kanals ohne die des Mixers (ENV und EDIT
   springen in diese Folge). FX: die drei globalen Effekte. GLO: alles Globale. Gemeinsame Seiten nur einmal. */
typedef struct { const char *title; gd_pdesc k[4]; } gd_ppage;
#define NONE { 0, SC_NONE, 0, 0, 0, 0, 0, 0 }

static const gd_ppage P_SPUR_D = { "SPUREN", { U("LEVEL", PF_LEVEL, U_DB), U("PITCH", PF_PITCH, U_PITCH), U("CUTOFF", PF_CUTOFF, U_HZ), K_RESO } };
static const gd_ppage P_SPUR_CP = { "SPUREN", { U("LEVEL", PF_LEVEL, U_DB), U("ABSTAND", PF_CLAPGAP, U_GAP), U("CUTOFF", PF_CUTOFF, U_HZ), K_RESO } };
static const gd_ppage P_SPUR_K = { "SPUREN", { U("LEVEL", PF_LEVEL, U_DB), { "TRANSPOSE", SC_TRANSP, PK_INT, 0, U_ST, -36, 36, 0 }, U("CUTOFF", PF_CUTOFF, U_HZ), K_RESO } };
static const gd_ppage P_MIXER = { "MIXER", { U("LEVEL", PF_LEVEL, U_DB), U("PAN", PF_PAN, U_PAN), SW("FX SEND", PF_FXSEND, N_ONOFF), CH("FX WAHL", PF_FXSEL, 2, N_FXSEL) } };
/* SEL-Seiten (SEL zurueck, ENV vor). Drums: 6 Seiten; Bass/Lead: 8, ab PMOD dieselbe Reihenfolge, eine Seite weiter hinten */
#define K_PRESET { "KANAL-PRESET", SC_CHAN, PK_CHAN, 0, 0, 0, 99, 0 }
#define K_ACC U("ACC SWEEP", PF_ACCSWEEP, U_PCT), U("ACC DECAY", PF_ACCDECAY, U_BIP), CH("SWEEP TEMPO", PF_SWEEPSPD, 2, N_SWEEP)
#define K_GOOD GU("GOODIZER", GP_GOODAMT, 0, 1000, U_PCT)
static const gd_ppage P_KANAL = { "KANAL", { K_PRESET, P("QUELLE", PF_SRC, PK_CHOICE, 1, 2, N_SRC), U("PITCH", PF_PITCH, U_PITCH), U("AMP DECAY", PF_AMPDECAY, U_TIME) } };
/* ohne Tonquelle: CLAP (Rauschen in Klatschern) und Becken (Metall plus Rauschen) */
static const gd_ppage P_KANAL_CP = { "KANAL", { K_PRESET, CH("KLATSCHER", PF_CLAPN, 4, N_CLAPN), U("ABSTAND", PF_CLAPGAP, U_GAP), U("AMP DECAY", PF_AMPDECAY, U_TIME) } };
static const gd_ppage P_KANAL_HH = { "KANAL", { K_PRESET, U("MET/RAUSCHEN", PF_METALMIX, U_BAL), U("PITCH", PF_PITCH, U_PITCH), U("AMP DECAY", PF_AMPDECAY, U_TIME) } };
/* PMOD laeuft immer als Loop (EG einmal je Note); TEMPO: erst Takte 1/32..64, danach Hz auf demselben Regler */
static const gd_ppage P_PMOD = { "PMOD", { CH("PMOD TYP", PF_PMTYPE, 6, N_PMTYPE), U("PMOD TIEFE", PF_PMDEPTH, U_BIP), U("PMOD TEMPO", PF_PMSPEED, U_MODSPD),
                                           U("LOW BOOST", PF_LOWBOOST, U_PCT) } };
static const gd_ppage P_FILTER = { "FILTER", { U("CUTOFF", PF_CUTOFF, U_HZ), K_RESO, U("EG INT", PF_EGINT, U_BIP), U("EG TIME", PF_EGTIME, U_TIME) } };
static const gd_ppage P_FILTER2 = { "FILTER 2", { CH("FLT TYP", PF_FTYPE, 3, N_FTYPE), CH("STEILHEIT", PF_FLTMODEL, 3, N_FMODEL), U("OVERDRIVE", PF_OVERDRIVE, U_PCT),
                                                  CH("MUFFLER", PF_MUFFLER, 12, N_MUFF) } };
/* DUCKING: Absenkung des Kanals durch die Bassdrum bei GOODIZER 100 %; bei der Bassdrum selbst entfaellt sie */
static const gd_ppage P_DUCK = { "TUBE/DUCKING", { U("TUBE", PF_TUBE, U_PCT), U("FLT FM", PF_FLTFM, U_PCT), U("DUCKING", PF_DUCK, U_DUCK), K_GOOD } };
static const gd_ppage P_DUCK_BD = { "TUBE/DUCKING", { U("TUBE", PF_TUBE, U_PCT), U("FLT FM", PF_FLTFM, U_PCT), NONE, K_GOOD } };
static const gd_ppage P_DUCK_K = { "TUBE/DUCKING", { U("TUBE", PF_TUBE, U_PCT), U("FLT FM", PF_FLTFM, U_PCT), U("DUCKING", PF_DUCK, U_DUCK), SW("AMP EG", PF_AMPEG, N_AMPEG) } };
static const gd_ppage P_AKZ_D = { "AKZENT/ROLL", { K_ACC, CH("ROLL", PF_ROLL, 9, N_ROLL) } };
static const gd_ppage P_OSZ = { "OSZILLATOR", { K_PRESET, CH("OSC1", PF_OSC1, 2, N_WAVE), CH("OSC2", PF_OSC2, 2, N_WAVE), U("OSC2 PITCH", PF_OSC2P, U_OSC2) } };
static const gd_ppage P_OSZ2 = { "OSZ/AMP", { U("OSC BAL", PF_OSCBAL, U_BAL), CH("OSC MOD", PF_OSCMOD, 3, N_OSCMOD), { "PULSBREITE", SC_PART, PK_CONT, PF_PW, U_PCT, 50, 950, 0 }, U("AMP DECAY", PF_AMPDECAY, U_TIME) } };
static const gd_ppage P_AKZENT = { "AKZENT", { K_ACC, SW("MONO", PF_MONO, N_ONOFF) } };
static const gd_ppage P_GLIDE = { "GLIDE/DIST", { U("GLIDE", PF_PITCH, U_GLIDE), SW("GLIDE ART", PF_GLIDEMODE, N_GLIDE), SW("DIST", PF_DIST, N_ONOFF), U("TRACKING", PF_FLTTRACK, U_PCT) } };
static const gd_ppage P_LFO = { "LFO", { { "MOD TYP", SC_LTYPE, PK_CHOICE, 0, 0, 0, 6, N_PMTYPE }, U("MOD TIEFE", PF_MODDEPTH, U_BIP), U("MOD TEMPO", PF_MODSPEED, U_MODSPD), CH("MOD ZIEL", PF_MODDEST, GD_MDEST_N - 1, N_MDEST) } };
static const gd_ppage P_LFO2 = { "LFO 2", { { "LFO MODUS", SC_MODE, PK_CHOICE, PF_MODBAR, 0, 0, 5, N_LMODE }, SW("LFO AN/AUS", PF_LFOON, N_ONOFF), NONE, NONE } };
static const gd_ppage P_FX1 = { "EFFEKT 1", { G("FX1 TYP", GP_FX1_TYPE, PK_CHOICE, 0, 15, N_FXTYPE), GU("FX1 EDIT1", GP_FX1_E1, 0, 1000, U_FX), GU("FX1 EDIT2", GP_FX1_E2, 0, 1000, U_FX), G("FX KETTE", GP_FXCHAIN, PK_CHOICE, 0, 3, N_CHAIN) } };
static const gd_ppage P_FX2 = { "EFFEKT 2", { G("FX2 TYP", GP_FX2_TYPE, PK_CHOICE, 0, 15, N_FXTYPE), GU("FX2 EDIT1", GP_FX2_E1, 0, 1000, U_FX), GU("FX2 EDIT2", GP_FX2_E2, 0, 1000, U_FX), NONE } };
static const gd_ppage P_FX3 = { "EFFEKT 3", { G("FX3 TYP", GP_FX3_TYPE, PK_CHOICE, 0, 15, N_FXTYPE), GU("FX3 EDIT1", GP_FX3_E1, 0, 1000, U_FX), GU("FX3 EDIT2", GP_FX3_E2, 0, 1000, U_FX), NONE } };
static const gd_ppage P_GLO = { "GLOBAL", { { "TEMPO", SC_GLOBAL, PK_TEMPO, GP_TEMPO, U_BPM, 20, 300, 0 }, { "LAENGE", SC_PATLEN, PK_INT, 0, U_STEPS, 1, 64, 0 },
                                           GU("GATE", GP_CUT, 0, 1540, U_CUT), GU("GOODIZER", GP_GOODAMT, 0, 1000, U_PCT) } };
static const gd_ppage P_GLO2 = { "GOODIZER", { G("GOOD STIL", GP_GOODSTYLE, PK_CHOICE, 0, 4, N_STYLE), G("AUTO-PEGEL", GP_GOODAUTO, PK_SWITCH, 0, 1, N_ONOFF),
                                               GU("MASTER TUBE", GP_TUBEMASTER, 0, 1000, U_PCT), G("GOODIZER AN", GP_GOODON, PK_SWITCH, 0, 1, N_ONOFF) } };
/* Was bei PLAY beim Wechsel des Presets geschieht */
static const gd_ppage P_GLO3 = { "WECHSEL", { G("INHALT", GP_SOUND, PK_SWITCH, 0, 1, N_SOUND), NONE, { "FADE", SC_GLOBAL, PK_TEMPO, GP_FADE, U_FADE, 0, GD_BARTOP + 1, 0 }, { "AUTO", SC_GLOBAL, PK_INT, GP_AUTO, U_AUTO, 0, 8, 0 } } };
static const gd_ppage P_GLO4 = { "PEGEL", { { "KANAL 100 =", SC_GLOBAL, PK_PCT, GP_LEVELMAX, U_HEAD, 100, 1000, 0 }, G("AUSGANG", GP_MONO, PK_CHOICE, 0, 3, N_STEREO), NONE, NONE } };
static const gd_ppage P_ARP = { "ARP", { SW("ARP", PF_ARP_ON, N_ONOFF), P("STYLE", PF_ARP_STYLE, PK_STYLE, 0, GA_STYLES - 1, 0), P("GRID", PF_ARP_GRID, PK_GRID, 0, GA_GRIDS - 1, 0), P("OKTAVEN", PF_ARP_OCT, PK_INT, 0, 3, 0) } };
static const gd_ppage P_ARP_D = { "ARP", { SW("ARP", PF_ARP_ON, N_ONOFF), P("STYLE", PF_ARP_STYLE, PK_STYLE, 0, GA_FACTORY - 1, 0), P("GRID", PF_ARP_GRID, PK_GRID, 0, GA_GRIDS - 1, 0), P("OKTAVEN", PF_ARP_OCT, PK_INT, 0, 3, 0) } };
static const gd_ppage P_ARP2_D = { "ARP 2", { P("TOENE", PF_CHORD_FORM, PK_FORM, 0, GA_FORMS - 1, 0), { "LAENGE", SC_PART, PK_INT, PF_ARP_LEN, U_ALEN, 0, 16, 0 },
                                              U("SHUFFLE", PF_ARP_SHUFFLE, U_PCT), U("AKZENT", PF_ARP_ACCENT, U_PCT) } };
static const gd_ppage P_CHORD = { "CHORD", { SW("CHORD", PF_CHORD_ON, N_ONOFF), P("AKKORD", PF_CHORD_FORM, PK_FORM, 0, GA_FORMS, 0),
                                             P("VOICING", PF_CHORD_VOICING, PK_VOICING, 0, GA_VOICINGS - 1, 0), U("ARP GATE", PF_ARP_GATE, U_PCT) } };
static const gd_ppage P_ARP2 = { "ARP 2", { CH("ARP AUF", PF_ARP_HOLD, 2, N_ARPSRC), U("SHUFFLE", PF_ARP_SHUFFLE, U_PCT), U("AKZENT", PF_ARP_ACCENT, U_PCT),
                                            P("AKKORD-SCHR.", PF_CHORD_LEN, PK_INT, 0, 7, 0) } };

static const gd_ppage *const L_HOME_D[] = { &P_SPUR_D, &P_MIXER };
static const gd_ppage *const L_HOME_CP[] = { &P_SPUR_CP, &P_MIXER };
static const gd_ppage *const L_HOME_K[] = { &P_SPUR_K, &P_MIXER };
static const gd_ppage *const L_SEL_D[] = { &P_KANAL, &P_PMOD, &P_FILTER, &P_FILTER2, &P_DUCK, &P_AKZ_D };
static const gd_ppage *const L_SEL_BD[] = { &P_KANAL, &P_PMOD, &P_FILTER, &P_FILTER2, &P_DUCK_BD, &P_AKZ_D };
static const gd_ppage *const L_SEL_CP[] = { &P_KANAL_CP, &P_PMOD, &P_FILTER, &P_FILTER2, &P_DUCK, &P_AKZ_D };
static const gd_ppage *const L_SEL_HH[] = { &P_KANAL_HH, &P_PMOD, &P_FILTER, &P_FILTER2, &P_DUCK, &P_AKZ_D };
static const gd_ppage *const L_SEL_K[] = { &P_OSZ, &P_OSZ2, &P_PMOD, &P_FILTER, &P_FILTER2, &P_DUCK_K, &P_AKZENT, &P_GLIDE };
static const gd_ppage *const L_LFO[] = { &P_LFO, &P_LFO2, &P_LFO, &P_LFO2 };   /* Seite 3 und 4: LFO 2 (gd_ui_q) */
static const gd_ppage *const L_FX[] = { &P_FX1, &P_FX2, &P_FX3 };
static const gd_ppage *const L_GLO[] = { &P_GLO, &P_GLO2, &P_GLO3, &P_GLO4 };
static const gd_ppage *const L_ARP_D[] = { &P_ARP_D, &P_ARP2_D };
static const gd_ppage *const L_ARP[] = { &P_ARP, &P_CHORD, &P_ARP2 };

GD_COLD static const gd_ppage *const *pages_of(int page, int part, int *n)
{
    const int kbd = gd_is_kbd(part);
    *n = 0;
    if (part == GD_ACCENT && page != PG_HOME && page != PG_GLO && page != PG_FX) return 0; /* Accent-Spur hat keinen Klang */
    switch (page) {
        case PG_HOME: *n = 2; return kbd ? L_HOME_K : (part == 4 ? L_HOME_CP : L_HOME_D);
        case PG_SEL: *n = kbd ? 8 : 6; return kbd ? L_SEL_K : (part == 0 ? L_SEL_BD : (part == 4 ? L_SEL_CP : (part <= 3 ? L_SEL_D : L_SEL_HH)));
        case PG_LFO: *n = 4; return L_LFO;
        case PG_FX: *n = 3; return L_FX;
        case PG_GLO: *n = 4; return L_GLO;
        case PG_ARP: *n = kbd ? 3 : 2; return kbd ? L_ARP : L_ARP_D;
        default: return 0;
    }
}

GD_COLD int gd_page_count(int page, int part)
{
    int n;
    (void)pages_of(page, part, &n);
    return n > 0 ? n : 1;
}

GD_COLD const gd_pdesc *gd_page_param(int page, int sub, int part, int k)
{
    int n;
    const gd_ppage *const *pg = pages_of(page, part, &n);
    if (!pg || k < 0 || k > 3 || sub < 0 || sub >= n || (part == GD_ACCENT && page == PG_HOME)) return 0;   /* Accent: HOME ohne Regler */
    return pg[sub]->k[k].scope == SC_NONE ? 0 : &pg[sub]->k[k];
}

GD_COLD const char *gd_page_title(int page, int sub, int part)
{
    int n;
    const gd_ppage *const *pg = pages_of(page, part, &n);
    if (!pg || sub < 0 || sub >= n) return gd_page_name(page);
    if (page == PG_LFO) return sub < 2 ? "LFO 1" : "LFO 2";
    return pg[sub]->title;
}

GD_COLD const char *gd_page_name(int page)
{
    static const char *n[PG_COUNT] = { "HOME", "ENV", "LFO", "EDIT", "FX", "GLOBAL", "ARP/CHORD", "KANAL", "SPEICHER" };
    return page >= 0 && page < PG_COUNT ? n[page] : "";
}

GD_COLD const char *gd_part_short(int part)
{
    static const char *n[GD_PARTS] = { "BD", "SD", "TM", "PC", "CP", "CH", "OH", "CY", "C2", "S1", "S2", "SL", "AI", "AC", "BS", "LD" };
    return part >= 0 && part < GD_PARTS ? n[part] : "?";
}

GD_COLD /* Werte mit Einheit: Umrechnung wie in der Engine (gd_dsp.c part_update / render). Hilfsfunktionen bewusst nicht
   eingebettet: spart Platz im FM1-Abbild. */
#define pw gd_powx
GD_COLD __attribute__((noinline)) static void fmt_time(char *b, int cap, float s)
{
    if (s < 1.0f) gd_snprintf(b, (size_t)cap, "%d ms", gd_roundi(s * 1000.0f));
    else gd_snprintf(b, (size_t)cap, "%.2d s", gd_roundi(s * 100.0f));
}
GD_COLD __attribute__((noinline)) static void fmt_hz(char *b, int cap, float hz)
{
    if (hz < 10.0f) gd_snprintf(b, (size_t)cap, "%.1d Hz", gd_roundi(hz * 10.0f));
    else if (hz < 1000.0f) gd_snprintf(b, (size_t)cap, "%d Hz", gd_roundi(hz));
    else gd_snprintf(b, (size_t)cap, "%.1d kHz", gd_roundi((hz / 1000.0f) * 10.0f));
}
GD_COLD __attribute__((noinline)) static void fmt_db(char *b, int cap, float g)
{
    if (g < 0.0001f) gd_snprintf(b, (size_t)cap, "-inf dB");
    else gd_snprintf(b, (size_t)cap, "%.1d dB", gd_roundi((6.0206f * gd_log2x(g)) * 10.0f));
}
/* FX EDIT 1/2 je Effekttyp: Name und Anzeige wie in fx_process (gd_dsp.c) */
static const char *const FX_E1[16] = { "RAUM", "ZEIT", "ZEIT", "ZEIT", "LAENGE", "RATE", "RATE", "FREQ",
                                       "RATE", "TON", "SCHWELLE", "DRIVE", "RATE", "FREQ", "CUTOFF", "CUTOFF" };
static const char *const FX_E2[16] = { "MIX", "FEEDBACK", "FEEDBACK", "TIEFE", "MIX", "TIEFE", "FEEDBACK", "MIX",
                                       "MIX", "MIX", "GAIN", "PEGEL", "BITS", "GAIN", "RESO", "RESO" };
static int fx_of(const gd_pdesc *d, int *edit) { const int k = d->field - GP_FX1_TYPE; *edit = k % 3; return k / 3; }

GD_COLD const char *gd_param_label(const gd_app *a, const gd_pdesc *d, char *buf, int cap)
{
    int e;
    const int fx = d->unit == U_FX ? fx_of(d, &e) : 0;
    if (d->unit != U_FX) return d->label;
    {
        const int t = gd_clampi(gd_roundi(a->eng.g[GP_FX1_TYPE + 3 * fx]), 0, 15);
        gd_snprintf(buf, (size_t)cap, "FX%d %s", fx + 1, e == 1 ? FX_E1[t] : FX_E2[t]);
    }
    return buf;
}

GD_COLD __attribute__((noinline)) static void fmt_pct(char *b, int cap, float x) { gd_snprintf(b, (size_t)cap, "%d %%", gd_roundi(x)); }

GD_COLD static void fmt_fx(const gd_app *a, const gd_pdesc *d, float v, char *b, int cap)
{
    int e;
    const int fx = fx_of(d, &e), t = gd_clampi(gd_roundi(a->eng.g[GP_FX1_TYPE + 3 * fx]), 0, 15);
    if (e == 1) switch (t) {
        case 0: fmt_pct(b, cap, v * 100.0f); return;
        case 1: {
            static const char *const nv[7] = { "1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4.", "1/2" };
            gd_snprintf(b, (size_t)cap, "%s", nv[gd_clampi((int)(v * 6.999f), 0, 6)]);
            return;
        }
        case 2: fmt_time(b, cap, 0.001f * pw(300.0f, v)); return;
        case 3: fmt_time(b, cap, 0.005f + 0.035f * v); return;
        case 4: fmt_time(b, cap, 0.01f + 0.11f * v); return;
        case 5: fmt_hz(b, cap, 0.1f * pw(50.0f, v)); return;
        case 6: fmt_hz(b, cap, 0.1f * pw(60.0f, v)); return;
        case 7: fmt_hz(b, cap, 20.0f * pw(100.0f, v)); return;
        case 8: fmt_hz(b, cap, 0.2f * pw(25.0f, v)); return;
        case 9: { const int st = gd_roundi((v - 0.5f) * 24.0f); gd_snprintf(b, (size_t)cap, st ? "%+d st" : "0 st", st); return; }
        case 10: gd_snprintf(b, (size_t)cap, "%.1d dB", gd_roundi((-6.0f - 34.0f * v) * 10.0f)); return;
        case 11: gd_snprintf(b, (size_t)cap, "+%.1d dB", gd_roundi((6.0206f * gd_log2x(1.0f + 40.0f * v * v)) * 10.0f)); return;
        case 12: gd_snprintf(b, (size_t)cap, "%.1d kHz", gd_roundi((44.1f / (float)(1 + (int)(v * v * 60.0f))) * 10.0f)); return;
        case 13: fmt_hz(b, cap, 200.0f * pw(40.0f, v)); return;
        case 14: fmt_hz(b, cap, 20.0f * pw(1000.0f, v)); return;
        default: fmt_hz(b, cap, 20.0f * pw(1000.0f, v * 0.9f)); return;
    }
    switch (t) {
        case 1: case 2: fmt_pct(b, cap, v * 90.0f); return;
        case 6: fmt_pct(b, cap, v * 85.0f); return;
        case 10: gd_snprintf(b, (size_t)cap, "+%.1d dB", gd_roundi((9.0f * v) * 10.0f)); return;
        case 12: gd_snprintf(b, (size_t)cap, "%d Bit", gd_roundi(16.0f - 12.0f * v)); return;
        case 13: gd_snprintf(b, (size_t)cap, "%+.1d dB", gd_roundi(((v - 0.5f) * 30.0f) * 10.0f)); return;
        default: fmt_pct(b, cap, v * 100.0f); return;
    }
}

__attribute__((noinline)) GD_COLD static void fmt_bars(char *b, int cap, int k)
{
    gd_snprintf(b, (size_t)cap, k > GD_BARSTEPS ? "%d Pattern" : k > GD_BAR1 ? "%d Takte" : k == GD_BAR1 ? "%d Takt" : (k & 1) ? "1/%d Takt" : "1/%dT",
                k > GD_BARSTEPS ? 2 << (k - GD_BARSTEPS - 1) : k >= GD_BAR1 ? k - GD_BAR1 + 1 : 32 >> (k >> 1));
}

__attribute__((noinline)) GD_COLD static int fmt_unit(const gd_app *a, const gd_pdesc *d, float v, char *b, int cap)
{
    const float *q = gd_ui_q(a);
    switch (d->unit) {
        case U_PCT: gd_snprintf(b, (size_t)cap, "%d %%", gd_roundi(v * 100.0f)); return 1;
        case U_DB: fmt_db(b, cap, v); return 1;
        case U_HEAD: fmt_db(b, cap, v); return 1;
        case U_DUCK: gd_snprintf(b, (size_t)cap, "%d dB", -gd_roundi(v * 24.0f)); return 1;
        case U_PAN: {
            const int p = gd_roundi((v - 0.5f) * 100.0f);
            if (p == 0) gd_snprintf(b, (size_t)cap, "C");
            else gd_snprintf(b, (size_t)cap, "%c%d", p < 0 ? 'L' : 'R', p < 0 ? -p : p);
            return 1;
        }
        case U_HZ: fmt_hz(b, cap, 20.0f * pw(1000.0f, v)); return 1;
        case U_BIP: {
            /* MOD TIEFE bei BS/LD mit Ziel TRANSPOSE: Halbtoene (100 % = 24) */
            const int st = d->field == PF_MODDEPTH && gd_is_kbd(a->part) && gd_roundi(q[PF_MODDEST]) == 0;
            const int p = gd_roundi((v - 0.5f) * (st ? 48.0f : 200.0f));
            gd_snprintf(b, (size_t)cap, p ? (st ? "%+d st" : "%+d %%") : (st ? "0 st" : "0 %%"), p);
            return 1;
        }
        case U_TIME: fmt_time(b, cap, 0.02f * pw(200.0f, v)); return 1;
        case U_PITCH:   /* BD/SD/TM/PC: Grundton in Hz; sonst Verstimmung in Halbtoenen */
            if (a->part <= 3) fmt_hz(b, cap, 20.0f * pw(600.0f, v));
            else { const int st = gd_roundi((v - 0.5f) * 48.0f); gd_snprintf(b, (size_t)cap, st ? "%+d st" : "0 st", st); }
            return 1;
        case U_OSC2: { const int st = gd_roundi(12.0f * (-1.0f + 5.0f * v)); gd_snprintf(b, (size_t)cap, st ? "%+d st" : "0 st", st); return 1; }
        case U_GLIDE: gd_snprintf(b, (size_t)cap, "%d ms", gd_roundi(v * 500.0f)); return 1;
        case U_CUT: {
            const float t = gd_cut_time(v);
            if (t > 0.0f) fmt_time(b, cap, t); else gd_snprintf(b, (size_t)cap, t < 0.0f ? "%d dB" : "OFFEN", gd_roundi(v * 100.0f) - 160);
            return 1;
        }
        case U_AUTO: if (v > 0.5f) { gd_snprintf(b, (size_t)cap, v > 1.5f ? "%d Pattern" : "2x FADE", 1 << (gd_roundi(v) - (v > 1.5f ? 2 : 1))); return 1; }
            /* fall through */
        case U_FADE: if (v < 0.5f) gd_snprintf(b, (size_t)cap, "AUS"); else fmt_bars(b, cap, gd_roundi(v) - 1); return 1;
        case U_ALEN: gd_snprintf(b, (size_t)cap, gd_roundi(v) ? "%d Steps" : "BIS SCHLAG", gd_roundi(v)); return 1;
        case U_GAP: gd_snprintf(b, (size_t)cap, "%.1d ms", gd_roundi(gd_clap_gap(v) * 10000.0f)); return 1;
        case U_BAL: { const int x = gd_roundi(v * 100.0f); gd_snprintf(b, (size_t)cap, "%d/%d", 100 - x, x); return 1; }
        case U_MODSPD: {   /* MOD TEMPO und PMOD TEMPO: Takte, Notenwert (BPM SYNC), Huellkurvenzeit oder Hz */
            const int pm = d->field == PF_PMSPEED;
            if (gd_mod_eg(q, pm)) fmt_time(b, cap, 0.005f * pw(400.0f, v));   /* Huellkurve */
            else if (gd_mod_bars(q, pm)) fmt_bars(b, cap, gd_bar_step(v));
            else if (!pm && q[PF_MODSYNC] > 0.5f) {
                static const char *const nv[6] = { "1 Takt", "1/2", "1/4", "1/8", "1/16", "1/32" };
                gd_snprintf(b, (size_t)cap, "%s", nv[gd_clampi((int)(v * 5.999f), 0, 5)]);
            } else fmt_hz(b, cap, a->part <= 8 ? 0.1f * pw(50000.0f, v) : 0.05f * pw(600.0f, v));
            return 1;
        }
        case U_FX: fmt_fx(a, d, v, b, cap); return 1;
        case U_BPM: gd_snprintf(b, (size_t)cap, "%.1d BPM", gd_roundi(v * 10.0f)); return 1;
        case U_STEPS: gd_snprintf(b, (size_t)cap, "%d Steps", gd_roundi(v)); return 1;
        case U_ST: gd_snprintf(b, (size_t)cap, gd_roundi(v) ? "%+d st" : "0 st", gd_roundi(v)); return 1;
        default: return 0;
    }
}

GD_COLD void gd_param_format(const gd_app *a, const gd_pdesc *d, char *buf, int cap)
{
    const float v = gd_param_value(a, d);
    const int iv = gd_roundi(v);
    if (fmt_unit(a, d, v, buf, cap)) return;
    switch (d->kind) {
        case PK_CONT: gd_snprintf(buf, (size_t)cap, "%d", gd_roundi(v * 100.0f)); break;
        case PK_TEMPO: gd_snprintf(buf, (size_t)cap, "%.1d", gd_roundi(v * 10.0f)); break;
        case PK_PCT: gd_snprintf(buf, (size_t)cap, "%d %%", gd_roundi(v * 100.0f)); break;
        case PK_INT: gd_snprintf(buf, (size_t)cap, d->scope == SC_TRANSP ? "%+d" : "%d", (d->field == PF_ARP_OCT || d->field == PF_CHORD_LEN) && d->scope == SC_PART ? iv + 1 : iv); break;
        case PK_CHOICE:
            if (d->field == PF_MODDEST && d->scope == SC_PART) {   /* LFO-Ziel: BS/LD transponieren, 4..9 Effektparameter */
                const int k = gd_clampi(iv, 0, GD_MDEST_N - 1) - 4;
                if (k >= 0 && k < 6) {
                    const int t = gd_clampi(gd_roundi(a->eng.g[GP_FX1_TYPE + 3 * (k >> 1)]), 0, 15);
                    gd_snprintf(buf, (size_t)cap, "FX%d %s", (k >> 1) + 1, (k & 1) ? FX_E2[t] : FX_E1[t]);
                    break;
                }
                if (k == -4 && gd_is_kbd(a->part)) { gd_snprintf(buf, (size_t)cap, "TRANSPOSE"); break; }
            }
            /* fall through */
        case PK_SWITCH:
            gd_snprintf(buf, (size_t)cap, "%s", d->names ? d->names[gd_clampi(iv, d->lo, d->hi)] : "?");
            break;
        case PK_STYLE: gd_snprintf(buf, (size_t)cap, "%s", gd_arp_style_name(iv)); break;
        case PK_FORM: gd_snprintf(buf, (size_t)cap, "%s", gd_arp_form_name(iv)); break;
        case PK_GRID: gd_snprintf(buf, (size_t)cap, "%s", gd_arp_grid_name(iv)); break;
        case PK_VOICING: gd_snprintf(buf, (size_t)cap, "%s", gd_arp_voicing_name(iv)); break;
        case PK_CHAN: {
            const int idx = iv >= 0 ? gd_chan_preset_nth(a->part, iv) : -1;
            gd_snprintf(buf, (size_t)cap, "%s", idx >= 0 ? gd_chan_preset_name(idx) : "--");
            break;
        }
        default: buf[0] = 0; break;
    }
}

/* Reglerkurven: der Regler bewegt eine Position 0..1, gespeichert bleibt der Rohwert wie bisher
   (1 LEVEL in dB-Schritten, 2 bipolar fein um 0, 3 fein am oberen Ende, 4 fein am unteren Ende, 5 GLIDE exponentiell) */
GD_COLD static int curve_of(const gd_app *a, const gd_pdesc *d)
{
    if (d->kind != PK_CONT) return 0;
    switch (d->unit) {
        case U_DB: return 1;
        case U_BIP: return 2;
        case U_GLIDE: return 5;
        case U_FX: {
            int e;
            const int t = gd_roundi(a->eng.g[GP_FX1_TYPE + 3 * fx_of(d, &e)]);
            return (e == 1 && t == 0) || (e == 2 && (t == 1 || t == 2 || t == 6)) ? 3 : 0;   /* Raum, Feedback */
        }
        default: break;
    }
    if (d->scope != SC_PART) return d->field == GP_TUBEMASTER ? 4 : 0;
    return d->field == PF_RESO ? 6 : (d->field == PF_OVERDRIVE || d->field == PF_TUBE) ? 4 : 0;
}

/* PMOD TEMPO als eine Folge: 0..68 Takte (1/32..64), 69..169 Hz (langsam..schnell) */
GD_COLD int gd_pmod_step(const float *q)
{
    return q[PF_PMBAR] > 0.5f ? gd_bar_step(q[PF_PMSPEED])
                              : GD_BARTOP + 1 + gd_clampi(gd_roundi(q[PF_PMSPEED] * 100.0f), 0, 100);
}

GD_COLD float gd_param_pos(const gd_app *a, const gd_pdesc *d, float v)
{
    switch (curve_of(a, d)) {
        case 1: return v <= 0.001f ? 0.0f : gd_clampf(1.0f + 6.0206f * gd_log2x(v) / 60.0f, 0.0f, 1.0f);
        case 2: { const float x = (v - 0.5f) * 2.0f; return 0.5f + 0.5f * (x < 0.0f ? -gd_sqrt(-x) : gd_sqrt(x)); }
        case 6: if (v > 1.0f) return v;   /* RESO: 0..100 % wie 3, darueber gleichmaessig bis 200 % */
        /* fall through */
        case 3: return 1.0f - gd_sqrt(gd_maxf(0.0f, 1.0f - v));
        case 4: return gd_sqrt(gd_maxf(0.0f, v));
        case 5: return v <= 0.002f ? 0.0f : gd_clampf(gd_log2x(v * 500.0f) / 8.9657843f, 0.0f, 1.0f);
        default: return v;
    }
}

GD_COLD float gd_param_from_pos(const gd_app *a, const gd_pdesc *d, float p)
{
    switch (curve_of(a, d)) {
        case 1: return p <= 0.0f ? 0.0f : gd_exp2((p - 1.0f) * 60.0f / 6.0206f);
        case 2: { const float y = (p - 0.5f) * 2.0f; return 0.5f + 0.5f * y * gd_absf(y); }
        case 6: if (p > 1.0f) return p;
        /* fall through */
        case 3: return 1.0f - (1.0f - p) * (1.0f - p);
        case 4: return p * p;
        case 5: return p <= 0.0f ? 0.0f : pw(500.0f, p) / 500.0f;
        default: return p;
    }
}

/* Werte, die am Regler anders geordnet sind als gespeichert (Frequenz bzw. Notenwert); 0: keine */
GD_COLD const uint8_t *gd_param_order(const gd_pdesc *d)
{
    static const uint8_t muff[13] = { 0, 3, 1, 4, 2, 5, 6, 7, 8, 9, 10, 11, 12 }, grid[GA_GRIDS] = { 0, 6, 1, 2, 3, 4, 5, 7 };
    return d->scope != SC_PART ? 0 : (d->field == PF_MUFFLER ? muff : (d->field == PF_ARP_GRID ? grid : 0));
}
GD_COLD int gd_param_index(const gd_pdesc *d, float v)
{
    const uint8_t *o = gd_param_order(d);
    const int n = gd_roundi(v);
    int i = 0;
    if (!o) return n;
    while (i < d->hi && o[i] != n) ++i;
    return i;
}

GD_COLD float gd_param_norm(const gd_app *a, const gd_pdesc *d)
{
    float v = gd_param_value(a, d), lo = gd_pdesc_lo(d), hi = gd_pdesc_hi(d);
    if (gd_param_order(d)) v = (float)gd_param_index(d, v);
    if (d->unit == U_MODSPD && d->field == PF_PMSPEED && !gd_mod_eg(gd_ui_q(a), 1))
        return (float)gd_pmod_step(gd_ui_q(a)) / (float)(GD_BARTOP + 101);
    if (d->unit == U_MODSPD && gd_mod_bars(gd_ui_q(a), 0)) hi = (float)GD_BARTOP / (float)GD_BARSTEPS;
    if (curve_of(a, d)) return gd_param_pos(a, d, v) / (curve_of(a, d) == 6 ? 2.0f : 1.0f);
    if (d->kind == PK_CHAN) { hi = (float)(gd_chan_preset_count(a->part) - 1); if (v < 0.0f) return 0.0f; }
    if (hi <= lo) return 0.0f;
    return gd_clampf((v - lo) / (hi - lo), 0.0f, 1.0f);
}
