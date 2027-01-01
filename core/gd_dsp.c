/* GrooveDeck FM-1 - Klangerzeugung, Portierung von GrooveDeck Source/Dsp.h (gdsp::Engine) nach C99. */
#include "gd_dsp.h"
#include "gd_math.h"
#include <string.h>

/* Arbeitspuffer der Stimmen: am Geraet fest im RAM statt auf dem Stapel des DSP-Workers (nur Kern 1 rechnet Stimmen) */
#if defined(GD_FM1OPEN) && GD_FM1OPEN
#define GD_SCRATCH static
#else
#define GD_SCRATCH
#endif

/* tanh aus einer Tabelle (Fehler < 0,0002): ohne Division, fuer Roehre, LOW BOOST und Verzerrung in den Stimmen */
static float g_tanh[258];
static inline float tanh_t(float x)
{
    int i;
    if (!(x > -4.96f)) x = -4.96f;   /* faengt auch ungueltige Werte ab */
    if (x > 4.96f) x = 4.96f;
    x = x * 25.6f + 128.0f;
    i = (int)x;
    return g_tanh[i] + (x - (float)i) * (g_tanh[i + 1] - g_tanh[i]);
}

static void kit_attach(gd_engine *e, int part, gd_voice *v);

/* ------------------------------------------------------------------ Filter */
/* aus der Stimmenberechnung (RAM) aufgerufen, daher ebenfalls im RAM: der Flash-Cache gehoert beiden Kernen */
/* sin und cos von pi fc / sr (hoechstens 0,45 pi, daher ohne Faltung in den ersten Quadranten) */
static inline void fc_sincos(float fc, float sr, float *s, float *co)
{
    const float x = GD_TWO_PI * 0.5f * gd_clampf(fc, 20.0f, sr * 0.45f) / sr, y = x * x;
    *s = x * (1.0f + y * (-0.1666666667f + y * (0.0083333333f + y * (-0.000198412698f + y * 2.75573e-6f))));
    *co = 1.0f + y * (-0.5f + y * (0.0416666667f + y * (-0.00138888889f + y * (2.48015873e-5f - y * 2.75573e-7f))));
}
/* Ein-Pol-Koeffizient (TPT) g / (1 + g) mit g = sin / cos */
__attribute__((noinline)) GD_HOT static float pole_set(float fc, float sr)
{
    float s, co;
    fc_sincos(fc, sr, &s, &co);
    return s / (s + co);
}
__attribute__((noinline)) GD_HOT static void svf_set(gd_svf *f, float fc, float res, float sr)
{
    float s, co, d, k;
    fc_sincos(fc, sr, &s, &co);
    f->k = k = res <= 1.0f ? 2.0f - 1.96f * gd_maxf(res, 0.0f) : 0.04f - 0.34f * gd_minf(res - 1.0f, 1.0f);   /* ueber 100 %: pfeift selbst, siehe svf_whistle */
    d = 1.0f / (co * co + s * (s + k * co));   /* a1 = 1 / (1 + g (g + k)), a2 = g a1, a3 = g a2 mit g = s / co: eine Division */
    f->a1 = co * co * d;
    f->a2 = co * s * d;
    f->a3 = s * s * d;
}
static inline float svf_process(gd_svf *f, float x, int type)
{
    const float v3 = x - f->ic2;
    const float v1 = f->a1 * f->ic1 + f->a2 * v3;
    const float v2 = f->ic2 + f->a2 * f->ic1 + f->a3 * v3;
    f->ic1 = 2.0f * v1 - f->ic1;
    f->ic2 = 2.0f * v2 - f->ic2;
    switch (type) {
        case 0: return v2;
        case 1: return x - f->k * v1 - v2;
        case 2: return f->k * v1;
        default: return v1;
    }
}
static void svf_copy(gd_svf *d, const gd_svf *s) { d->a1 = s->a1; d->a2 = s->a2; d->a3 = s->a3; d->k = s->k; }
static void svf_reset(gd_svf *f) { f->ic1 = f->ic2 = 0.0f; }
/* weitere Filterstufe mit den Koeffizienten von c und eigenem Zustand */
static float ladder_critical(int model, float fw)
{
    static const float t3[19] = { 8.034f, 8.046f, 8.063f, 8.086f, 8.118f, 8.161f, 8.221f, 8.303f, 8.416f, 8.574f, 8.795f,
                                  9.109f, 9.561f, 10.223f, 11.224f, 12.796f, 15.408f, 20.101f, 22.714f };
    static const float t4[19] = { 4.011f, 4.015f, 4.021f, 4.029f, 4.039f, 4.054f, 4.073f, 4.100f, 4.138f, 4.189f, 4.261f,
                                  4.362f, 4.505f, 4.710f, 5.013f, 5.471f, 6.192f, 7.393f, 9.559f };
    const float pos = gd_clampf(gd_log2(fw / 0.00045f) / 8.47396f * 19.0f, 0.0f, 18.0f); /* log2(0.16/0.00045) */
    const int i = gd_clampi((int)pos, 0, 17);
    const float f = pos - (float)i;
    const float *t = model == 1 ? t3 : t4;
    return t[i] * (1.0f - f) + t[i + 1] * f;
}
static void ladder_set(gd_ladder *l, float fc, float res, float sr, int model)
{
    float fw;
    res = gd_clampf(res, 0.0f, 2.0f);
    fw = gd_clampf(fc, 20.0f, sr * 0.45f) / sr;
    l->open = gd_clampf((fw - 0.1f) / 0.25f, 0.0f, 1.0f);
    fw = gd_minf(fw, 0.115f);
    l->g = 1.0f - gd_exp(-GD_TWO_PI * fw);
    l->k = res * 1.04f * ladder_critical(model, fw);
    l->comp = 1.0f + 0.35f * (res > 1.0f ? l->k / res : l->k) / (model == 1 ? 2.0f : 1.0f);
}
static inline float ladder_process(gd_ladder *l, float x, int model)
{
    const float fb = model == 1 ? l->s[2] : l->s[3];
    const float in = gd_tanh(x - l->k * fb);
    float y;
    l->s[0] += l->g * (in - l->s[0]);
    l->s[1] += l->g * (l->s[0] - l->s[1]);
    l->s[2] += l->g * (l->s[1] - l->s[2]);
    if (model != 1) l->s[3] += l->g * (l->s[2] - l->s[3]);
    y = (model == 1 ? l->s[2] : l->s[3]) * l->comp;
    if (!(gd_absf(y) < 8.0f)) { l->s[0] = l->s[1] = l->s[2] = l->s[3] = 0.0f; return 0.0f; }
    return y + l->open * (x - y);
}

static inline float poly_blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static inline float tri01(float ph) { return ph < 0.25f ? 4.0f * ph : (ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f); }
__attribute__((noinline)) GD_HOT static float ea_osc(int w, float ph, float dt, float pw)
{
    dt = gd_minf(dt, 0.4f);
    if (w == 0) return 2.0f * ph - 1.0f - poly_blep(ph, dt);
    if (w == 1) {
        float p2 = ph + (1.0f - pw);
        if (p2 >= 1.0f) p2 -= 1.0f;
        return (ph < pw ? 1.0f : -1.0f) + poly_blep(ph, dt) - poly_blep(p2, dt) - (pw + pw - 1.0f);
    }
    return tri01(ph);
}

/* Kanaele 9-12 (Stretch, Slice, Audio-In der ESX-1): am FM-1 weder bedienbar noch in einem Preset benutzt */
/* ------------------------------------------------------------- Synth-Defs */
enum { S_DRUM, S_CLAP, S_COWBELL, S_PAD, S_GLITCH, S_NOISE, S_SYNTHER, S_METAL };
typedef struct { int kind; float f0, pitchOct, pitchTau, tone, noise, hp, decay; } synth_def;
static GD_RAMTAB synth_def k_defs[13] = {
    { S_SYNTHER, 0, 0, 0, 0, 0, 0, 0.3f }, { S_SYNTHER, 0, 0, 0, 0, 0, 0, 0.3f },
    { S_SYNTHER, 0, 0, 0, 0, 0, 0, 0.3f }, { S_SYNTHER, 0, 0, 0, 0, 0, 0, 0.3f },
    { S_CLAP, 0, 0, 0, 0, 1.0f, 900.0f, 0.28f },
    { S_METAL, 205.3f, 0, 0, 1.0f, 0.5f, 6500.0f, 0.2f }, { S_METAL, 205.3f, 0, 0, 1.0f, 0.5f, 6500.0f, 0.4f },
    { S_METAL, 140.0f, 0, 0, 1.0f, 0.8f, 4500.0f, 1.0f }, { S_METAL, 170.0f, 0, 0, 1.0f, 0.7f, 5000.0f, 1.0f },
    { S_PAD, 130.81f, 0, 0, 1.0f, 0, 0, 1.2f }, { S_PAD, 261.63f, 0, 0, 1.0f, 0, 0, 1.0f },
    { S_GLITCH, 0, 0, 0, 0, 1.0f, 300.0f, 0.3f }, { S_NOISE, 0, 0, 0, 0, 1.0f, 0, 0.5f }
};
static inline const synth_def *sdef(int part) { return &k_defs[gd_clampi(part, 0, 12)]; }

/* --------------------------------------------------------------- Defaults */
typedef struct { float pitch, modType, modDepth, modSpeed, egTime; } er_default;
static const er_default k_er[9] = {
    { 0.158f, 4, 0.78f, 0.35f, 0.50f }, { 0.352f, 0, 0.60f, 0.50f, 0.38f }, { 0.266f, 4, 0.66f, 0.45f, 0.45f },
    { 0.595f, 0, 0.50f, 0.50f, 0.18f }, { 0.5f, 0, 0.5f, 0, 0.40f }, { 0.5f, 0, 0.5f, 0, 0.12f },
    { 0.5f, 0, 0.5f, 0, 0.45f }, { 0.5f, 0, 0.5f, 0, 0.80f }, { 0.5f, 0, 0.5f, 0, 0.85f }
};
static const float k_extra_def[26] = { 0, 0, 0, 0, 0, 0.2015f, 0, 0.5f, 0, 2.0f, 0.5f, 0.35f, 0.5f,
                                       0, 0, 0, 0.5f, 0, 1.0f, 0, 0, 0, 0, 1.0f, 0, 1.0f };
static const float k_arp_def[20] = { 0, 0, 2, 3, 1, 0.5f, 0, 0.5f, 0, 3, 0, 7, 0, 3, 7, 10, 12, 10, 7, 3 };

float gd_pat_bars = 1.0f;
__attribute__((noinline)) GD_COLD int gd_bar_step(float speed) { return gd_clampi(gd_roundi(speed * (float)GD_BARSTEPS), 0, GD_BARTOP); }
__attribute__((noinline)) GD_COLD float gd_bar_rate(int k)
{
    if (k > GD_BARSTEPS) return 1.0f / ((float)(2 << (k - GD_BARSTEPS - 1)) * gd_pat_bars);
    if (k > GD_BAR1) return 1.0f / (float)(k - GD_BAR1 + 1);
    return (float)((k & 1 ? 64 : 96) >> ((k + 1) >> 1)) * (k & 1 ? 1.0f : 0.5f);
}
GD_COLD int gd_mod_eg(const float *q, int pm)
{
    return pm ? gd_roundi(q[PF_PMTYPE]) == 4 : gd_roundi(q[PF_MODTYPE]) >= 4 && q[PF_MODSINE] <= 0.5f && q[PF_MODNOISE] <= 0.5f;
}
GD_COLD int gd_mod_bars(const float *q, int pm) { return q[pm ? PF_PMBAR : PF_MODBAR] > 0.5f && !gd_mod_eg(q, pm); }

GD_COLD float gd_part_default(int part, int f)
{
    if (f >= PF_A0) return k_arp_def[f - PF_A0];
    if (f == PF_SRC) return part <= 8 ? ((part == 1 || part == 3) ? 2.0f : 1.0f) : gd_is_kbd(part) ? 0.5f : 0.0f;
    if (f == PF_TUBE) return 0.0f;
    if (f >= PF_X0) {
        if (f == PF_MODNOISE && part == 1) return 1.0f;
        if (f == PF_CLAPN && part == 4) return 3.0f;
        return k_extra_def[f - PF_X0];
    }
    if (part >= 0 && part <= 8) {
        const er_default *d = &k_er[part];
        if (f == PF_PITCH) return d->pitch;
        if (f == PF_MODTYPE) return d->modType;
        if (f == PF_MODDEPTH) return d->modDepth;
        if (f == PF_MODSPEED) return d->modSpeed;
        if (f == PF_EGTIME) return d->egTime;
    }
    if (f == PF_LEVEL) return 0.8f;
    if (f == PF_PAN) return 0.5f;
    if (f == PF_CUTOFF || f == PF_LFOON) return 1.0f;
    if (f == PF_EGINT || f == PF_MODDEPTH) return 0.5f;
    if (f == PF_PITCH && !gd_is_kbd(part)) return 0.5f;
    return 0.0f;
}

const uint8_t gd_l2_field[L2_COUNT] = { PF_MODTYPE, PF_MODDEPTH, PF_MODSPEED, PF_MODDEST, PF_MODSYNC, PF_MODNOISE, PF_MODSINE, PF_MODBAR, PF_MODLOOP, PF_LFOON };
/* LFO 2 ab Werk: TRI, 4 Takte, Ziel CUTOFF, Tiefe 0 (unhoerbar) */
GD_COLD float gd_l2_default(int f)
{
    switch (f) {
        case L2_TYPE: return 2.0f;
        case L2_DEPTH: return 0.5f;
        case L2_SPEED: return (float)(GD_BAR1 + 3) / (float)GD_BARSTEPS;
        case L2_BAR: return GD_BARMODE;
        case L2_DEST: case L2_LOOP: case L2_ON: return 1.0f;
        default: return 0.0f;
    }
}

GD_COLD float gd_cut_time(float x) { return x > 1.005f ? -gd_db2lin(100.0f * x - 160.0f) : x > 0.995f ? 0.0f : 0.01f * gd_powx(200.0f, x * (1.0f / 0.99f)); }

GD_COLD float gd_clap_gap(float x) { return 0.011f * gd_exp2((gd_clampf(x, 0.0f, 1.0f) - 0.5f) * 2.32192809f); }

GD_COLD float gd_global_default(int id)
{
    switch (id) {
        case GP_TEMPO: return 120.0f;
        case GP_GATE: return 0.5f;
        case GP_GOODON: return 1.0f;
        case GP_GOODAMT: return 0.3f;
        case GP_GOODAUTO: case GP_CUT: return 1.0f;
        case GP_MASTERVOL: return 0.8f;
        case GP_LEVELMAX: return 0.5f;
        default: return 0.0f;
    }
}

GD_COLD float gd_master_gain(float v)
{
    float db;
    v = gd_clampf(v, 0.0f, 1.0f);
    if (v < 0.004f) return 0.0f;
    db = (v - 0.8f) * (v < 0.8f ? 60.0f : 30.0f);
    return gd_db2lin(db);
}

/* ---------------------------------------------------------- FX-Speicher */
#if GD_FX_HEAP
/* FM1 Open: Delay/Hall vom Heap. Die Bibliothek braucht beim Start kurz viel Heap fuer ihre eigene Engine;
   der Speicher wird erst geholt, wenn die das wieder freigegeben hat (screen.c). Fehlt er, laufen Delay und
   Hall ohne Wirkung (wie ohne Speicherzuteilung), statt das Geraet in einen Reset zu treiben. */
#include <stdlib.h>
static int16_t (*g_delay)[GD_DELAY_LEN];
static float *g_rev;
#define GD_DELAY_BYTES (2u * GD_DELAY_LEN * sizeof(int16_t))
#define GD_REV_BYTES ((unsigned)GD_REVERB_LEN * sizeof(float))
#else
static int16_t g_delay[2][GD_DELAY_LEN];
static float g_rev[GD_REVERB_LEN];
#define GD_DELAY_BYTES sizeof g_delay
#define GD_REV_BYTES sizeof g_rev
#endif
#define GD_NO_BUF (-2) /* Owner-Wert: Speicher fehlt, niemand bekommt ihn */
static int g_delayOwner = -1, g_revOwner = -1;
static int g_combOff[2][8], g_combLen[2][8], g_apOff[2][4], g_apLen[2][4];

/* Delay-Speicher: 16 Bit mit Wurzel-Kennlinie (Wert = 2 * (z/32768)^2). Leise Toene bekommen viel feinere Stufen als
   laute; gleichmaessige Stufen rauschten hoerbar, solange ein leiser Ton ausklang. Lesen kostet nur eine Multiplikation */
static inline float s16f(int16_t v) { const float f = (float)v; return f * gd_absf(f) * (1.0f / 536870912.0f); }
static inline int16_t f16s(float x)
{
    float y = gd_sqrt(gd_minf(gd_absf(x), 1.999f) * 536870912.0f) + 0.5f;
    return (int16_t)(x < 0.0f ? -y : y);
}

GD_COLD static void reverb_layout(float sr)
{
    static const int ct[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
    static const int at[4] = { 556, 441, 341, 225 };
    const int combCh = GD_REVERB_STEREO ? 2 : 1;
    float sc = sr / 44100.0f, need = 0.0f;
    int ch, i, off = 0;
    for (ch = 0; ch < combCh; ++ch) for (i = 0; i < 8; ++i) need += (float)(ct[i] + ch * 23) + 1.0f;
    for (ch = 0; ch < 2; ++ch) for (i = 0; i < 4; ++i) need += (float)(at[i] + ch * 23) + 1.0f;
    if (need * sc > (float)GD_REVERB_LEN) sc = (float)GD_REVERB_LEN / need;
    for (ch = 0; ch < 2; ++ch)
        for (i = 0; i < 8; ++i) {
            if (ch < combCh) { g_combLen[ch][i] = (int)((float)(ct[i] + ch * 23) * sc) + 1; g_combOff[ch][i] = off; off += g_combLen[ch][i]; }
            else { g_combLen[ch][i] = g_combLen[0][i]; g_combOff[ch][i] = g_combOff[0][i]; }
        }
    for (ch = 0; ch < 2; ++ch)
        for (i = 0; i < 4; ++i) { g_apLen[ch][i] = (int)((float)(at[i] + ch * 23) * sc) + 1; g_apOff[ch][i] = off; off += g_apLen[ch][i]; }
}

static int fx_needs_delay(int t) { return t == 1 || t == 2 || t == 3 || t == 4 || t == 5 || t == 9; }

GD_COLD static void fx_clear(gd_fx *f)
{
    int i, j;
    if (f->delayRes) memset(g_delay, 0, GD_DELAY_BYTES);
    if (f->revRes) memset(g_rev, 0, GD_REV_BYTES);
    for (i = 0; i < 2; ++i) {
        for (j = 0; j < 8; ++j) { f->ci[i][j] = 0; f->clp[i][j] = 0.0f; }
        for (j = 0; j < 4; ++j) { f->ai[i][j] = 0; f->phZ[i][j] = 0.0f; }
        f->phFb[i] = 0.0f;
        f->bqZ[i][0] = f->bqZ[i][1] = 0.0f;
        svf_reset(&f->svfA[i]); svf_reset(&f->svfB[i]); svf_reset(&f->svfF[i]); svf_reset(&f->svfF2[i]);
    }
    f->eqE1 = f->eqE2 = -1.0f;
    f->env = 0.0f; f->decCnt = 0; f->decL = f->decR = 0.0f;
    f->lfo = f->grainPh = f->psPh = 0.0f;
    f->wp = 0;
}

GD_COLD static void fx_set(gd_fx *f, int idx, int t, float a, float b)
{
    t = gd_clampi(t, 0, 15);
    if (!f->modded || t != f->type) { f->e1 = gd_clampf(a, 0.0f, 1.0f); f->e2 = gd_clampf(b, 0.0f, 1.0f); }
    if (t == f->type) return;
    if (g_delayOwner == idx) g_delayOwner = -1;
    if (g_revOwner == idx) g_revOwner = -1;
    f->type = t;
    f->delayRes = 0;
    f->revRes = 0;
    if (fx_needs_delay(t) && g_delayOwner == -1) { g_delayOwner = idx; f->delayRes = 1; }
    if (t == 0 && g_revOwner == -1) { g_revOwner = idx; f->revRes = 1; }
    fx_clear(f);
}

__attribute__((noinline)) GD_COLD static void fx_wr(const gd_fx *f, float l, float r)
{
    g_delay[0][f->wp] = f16s(l);
    g_delay[1][f->wp] = f16s(r);
}
__attribute__((noinline)) static float fx_rd(const gd_fx *f, int ch, float d)
{
    const int N = GD_DELAY_LEN;
    float p, fr;
    int i0, i1;
    d = gd_clampf(d, 1.0f, (float)(N - 2));
    p = (float)f->wp - d;
    if (p < 0.0f) p += (float)N;
    i0 = (int)p;
    if (i0 > N - 1) i0 = N - 1;
    fr = p - (float)i0;
    i1 = i0 + 1 >= N ? 0 : i0 + 1;
    return s16f(g_delay[ch][i0]) * (1.0f - fr) + s16f(g_delay[ch][i1]) * fr;
}

/* Effekte: Potenz und Filter nicht in jeden Effekt einbetten (Platz im FM1-Abbild, Rechenzeit praktisch gleich) */
__attribute__((noinline)) static float svf_n(gd_svf *f, float x, int type) { return svf_process(f, x, type); }

static void fx_process(gd_fx *f, float sr, float bpm, float inL, float inR, float *oL, float *oR)
{
    const float in[2] = { inL, inR };
    float out[2];
    int ch, s;
    out[0] = inL; out[1] = inR;
    if ((fx_needs_delay(f->type) && !f->delayRes) || (f->type == 0 && !f->revRes)) { *oL = inL; *oR = inR; return; }
    switch (f->type) {
        case 0: { /* REVERB (Freeverb-Variante wie im Plugin; GD_REVERB_STEREO 0: Kammfilter mono) */
            const float fb = 0.70f + 0.28f * f->e1, damp = 0.3f;
            const float mono = (inL + inR) * 0.015f;
            float acc0 = 0.0f;
            int i;
            for (ch = 0; ch < 2; ++ch) {
                float acc = 0.0f;
                if (GD_REVERB_STEREO || ch == 0) {
                    for (i = 0; i < 8; ++i) {
                        float *b = &g_rev[g_combOff[ch][i]];
                        const float y = b[f->ci[ch][i]];
                        f->clp[ch][i] = y * (1.0f - damp) + f->clp[ch][i] * damp;
                        b[f->ci[ch][i]] = mono + f->clp[ch][i] * fb;
                        if (++f->ci[ch][i] >= g_combLen[ch][i]) f->ci[ch][i] = 0;
                        acc += y;
                    }
                    acc0 = acc;
                } else acc = acc0;
                for (i = 0; i < 4; ++i) {
                    float *b = &g_rev[g_apOff[ch][i]];
                    const float bo = b[f->ai[ch][i]];
                    const float o = -acc + bo;
                    b[f->ai[ch][i]] = acc + bo * 0.5f;
                    if (++f->ai[ch][i] >= g_apLen[ch][i]) f->ai[ch][i] = 0;
                    acc = o;
                }
                out[ch] = in[ch] * (1.0f - 0.8f * f->e2) + acc * 3.0f * f->e2;
            }
            break;
        }
        case 1:
        case 2: { /* BPM SYNC DELAY / SHORT DELAY */
            static const float frac[7] = { 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };
            float d, fb, wl, wr;
            if (f->type == 1) d = 60.0f / bpm * frac[gd_clampi((int)(f->e1 * 6.999f), 0, 6)] * sr;
            else d = 0.001f * gd_powx(300.0f, f->e1) * sr;
            d = gd_clampf(d, 2.0f, (float)(GD_DELAY_LEN - 4));
            fb = f->e2 * 0.9f;
            wl = fx_rd(f, 0, d); wr = fx_rd(f, 1, d);
            fx_wr(f, in[0] + fb * (f->type == 1 ? wr : wl), in[1] + fb * (f->type == 1 ? wl : wr));
            out[0] = in[0] * 0.7f + wl * 0.7f;
            out[1] = in[1] * 0.7f + wr * 0.7f;
            break;
        }
        case 3:
        case 5: { /* MOD DELAY / CHO-FLG */
            const float rate = f->type == 3 ? 0.4f : 0.1f * gd_powx(50.0f, f->e1);
            const float base = f->type == 3 ? (0.005f + 0.035f * f->e1) : 0.012f;
            const float dep = f->type == 3 ? 0.004f * (0.2f + f->e2) : 0.006f * f->e2;
            const float fb = f->type == 3 ? 0.4f : 0.25f * f->e2;
            float w[2];
            f->lfo += rate / sr; f->lfo -= gd_floorf(f->lfo);
            for (ch = 0; ch < 2; ++ch) {
                const float sn = gd_sin01(f->lfo + (ch == 1 ? 0.5f : 0.0f));
                w[ch] = fx_rd(f, ch, gd_clampf((base + dep * sn) * sr, 2.0f, (float)(GD_DELAY_LEN - 4)));
            }
            fx_wr(f, in[0] + fb * w[0], in[1] + fb * w[1]);
            out[0] = in[0] * 0.6f + w[0] * 0.6f;
            out[1] = in[1] * 0.6f + w[1] * 0.6f;
            break;
        }
        case 4: { /* GRAIN SHIFTER */
            const float len = gd_clampf((0.01f + 0.11f * f->e1) * sr, 64.0f, (float)(GD_DELAY_LEN - 4) * 0.5f);
            float w[2] = { 0.0f, 0.0f }, before;
            int h;
            fx_wr(f, in[0], in[1]);
            GD_COMPACT for (h = 0; h < 2; ++h) {
                const float ph = f->grainPh + (h == 1 ? 0.5f : 0.0f);
                const float pp = ph - gd_floorf(ph);
                const float win = 1.0f - gd_absf(2.0f * pp - 1.0f);
                GD_COMPACT for (ch = 0; ch < 2; ++ch) w[ch] += fx_rd(f, ch, 4.0f + f->grainOff[h] * len * 0.5f + pp * len) * win;
            }
            before = f->grainPh;
            f->grainPh += 1.0f / len;
            GD_COMPACT for (h = 0; h < 2; ++h) {
                const float a = before + (h == 1 ? 0.5f : 0.0f), b = f->grainPh + (h == 1 ? 0.5f : 0.0f);
                if (gd_floorf(b) > gd_floorf(a)) f->grainOff[h] = 0.5f * (gd_rnd(&f->rng) + 1.0f);
            }
            if (f->grainPh >= 2.0f) f->grainPh -= 2.0f;
            out[0] = in[0] * (1.0f - 0.7f * f->e2) + w[0] * f->e2 * 1.2f;
            out[1] = in[1] * (1.0f - 0.7f * f->e2) + w[1] * f->e2 * 1.2f;
            break;
        }
        case 6: { /* PHASER */
            float fc, t, a, fb;
            f->lfo += 0.1f * gd_powx(60.0f, f->e1) / sr; f->lfo -= gd_floorf(f->lfo);
            fc = 300.0f * gd_exp2(3.32192809f * 0.5f * (1.0f + gd_sin01(f->lfo)));
            t = gd_tan(GD_PI * gd_minf(fc, sr * 0.45f) / sr);
            a = (t - 1.0f) / (t + 1.0f);
            fb = 0.85f * f->e2;
            GD_COMPACT for (ch = 0; ch < 2; ++ch) {
                float x = in[ch] + fb * f->phFb[ch];
                GD_COMPACT for (s = 0; s < 4; ++s) {
                    const float y = a * x + f->phZ[ch][s];
                    f->phZ[ch][s] = x - a * y;
                    x = y;
                }
                f->phFb[ch] = x;
                out[ch] = 0.5f * (in[ch] + x);
            }
            break;
        }
        case 7: { /* RING MOD */
            float c;
            f->lfo += 20.0f * gd_powx(100.0f, f->e1) / sr; f->lfo -= gd_floorf(f->lfo);
            c = gd_sin01(f->lfo);
            GD_COMPACT for (ch = 0; ch < 2; ++ch) out[ch] = in[ch] * (1.0f - f->e2) + in[ch] * c * f->e2;
            break;
        }
        case 8: { /* TALKING MOD */
            float m;
            f->lfo += 0.2f * gd_powx(25.0f, f->e1) / sr; f->lfo -= gd_floorf(f->lfo);
            m = 0.5f + 0.5f * gd_sin01(f->lfo);
            if (++f->fcnt >= 8) {
                f->fcnt = 0;
                svf_set(&f->formA, 700.0f + (300.0f - 700.0f) * m, 0.85f, sr);
                svf_set(&f->formB, 1200.0f + (2300.0f - 1200.0f) * m, 0.85f, sr);
                GD_COMPACT for (ch = 0; ch < 2; ++ch) { svf_copy(&f->svfA[ch], &f->formA); svf_copy(&f->svfB[ch], &f->formB); }
            }
            GD_COMPACT for (ch = 0; ch < 2; ++ch) {
                const float wet = svf_n(&f->svfA[ch], in[ch], 2) + svf_n(&f->svfB[ch], in[ch], 2);
                out[ch] = in[ch] * (1.0f - 0.8f * f->e2) + wet * 1.5f * f->e2;
            }
            break;
        }
        case 9: { /* PITCH SHIFTER */
            const float win = 0.05f * sr;
            const float ratio = gd_exp2((f->e1 - 0.5f) * 2.0f);
            float w[2] = { 0.0f, 0.0f };
            int h;
            fx_wr(f, in[0], in[1]);
            GD_COMPACT for (h = 0; h < 2; ++h) {
                float p = f->psPh + (h == 1 ? 0.5f : 0.0f), g;
                p -= gd_floorf(p);
                g = 1.0f - gd_absf(2.0f * p - 1.0f);
                GD_COMPACT for (ch = 0; ch < 2; ++ch) w[ch] += fx_rd(f, ch, 2.0f + p * win) * g;
            }
            f->psPh += (1.0f - ratio) / win;
            f->psPh -= gd_floorf(f->psPh);
            GD_COMPACT for (ch = 0; ch < 2; ++ch) out[ch] = in[ch] * (1.0f - f->e2) + w[ch] * f->e2;
            break;
        }
        case 10: { /* COMPRESSOR */
            const float level = gd_maxf(gd_absf(in[0]), gd_absf(in[1]));
            const float aC = gd_exp(-1.0f / (0.005f * sr)), rC = gd_exp(-1.0f / (0.12f * sr));
            const float thr = gd_db2lin(-6.0f - 34.0f * f->e1);
            float g = 1.0f, mk;
            f->env = level > f->env ? aC * f->env + (1.0f - aC) * level : rC * f->env + (1.0f - rC) * level;
            if (f->env > thr) g = gd_powx(f->env / thr, 0.25f - 1.0f);
            mk = gd_db2lin(f->e2 * 9.0f);
            out[0] = in[0] * g * mk;
            out[1] = in[1] * g * mk;
            break;
        }
        case 11: { /* DISTORTION */
            const float g = 1.0f + 40.0f * f->e1 * f->e1;
            const float lv = (0.3f + 0.9f * f->e2) / gd_sqrt(gd_sqrt(g));
            GD_COMPACT for (ch = 0; ch < 2; ++ch) out[ch] = gd_tanh(g * in[ch]) * lv;
            break;
        }
        case 12: { /* DECIMATOR */
            const int hold = 1 + (int)(f->e1 * f->e1 * 60.0f);
            if (f->decCnt <= 0) {
                const float lev = gd_exp2(16.0f - f->e2 * 12.0f) * 0.5f;
                f->decCnt = hold;
                f->decL = (float)gd_roundi(in[0] * lev) / lev;
                f->decR = (float)gd_roundi(in[1] * lev) / lev;
            }
            --f->decCnt;
            out[0] = f->decL;
            out[1] = f->decR;
            break;
        }
        case 13: { /* EQ */
            if (f->e1 != f->eqE1 || f->e2 != f->eqE2) {
                float f0, A, w0, alpha, a0, cw;
                f->eqE1 = f->e1; f->eqE2 = f->e2;
                f0 = 200.0f * gd_powx(40.0f, f->e1);
                A = gd_powx(10.0f, (f->e2 - 0.5f) * 2.0f * 15.0f / 40.0f);
                w0 = GD_TWO_PI * gd_minf(f0, sr * 0.45f) / sr;
                alpha = gd_sin01(w0 / GD_TWO_PI) / 2.0f;
                cw = gd_cos01(w0 / GD_TWO_PI);
                a0 = 1.0f + alpha / A;
                f->bq[0] = (1.0f + alpha * A) / a0;
                f->bq[1] = (-2.0f * cw) / a0;
                f->bq[2] = (1.0f - alpha * A) / a0;
                f->bq[3] = (-2.0f * cw) / a0;
                f->bq[4] = (1.0f - alpha / A) / a0;
            }
            GD_COMPACT for (ch = 0; ch < 2; ++ch) {
                const float y = f->bq[0] * in[ch] + f->bqZ[ch][0];
                f->bqZ[ch][0] = f->bq[1] * in[ch] - f->bq[3] * y + f->bqZ[ch][1];
                f->bqZ[ch][1] = f->bq[2] * in[ch] - f->bq[4] * y;
                out[ch] = y;
            }
            break;
        }
        case 14:
        case 15: { /* LPF / HPF */
            if (++f->fcnt >= 8) {
                f->fcnt = 0;
                const float fc = 20.0f * gd_powx(1000.0f, f->type == 14 ? f->e1 : f->e1 * 0.9f);
                svf_set(&f->filt, fc, f->e2, sr);
                svf_set(&f->filt2, fc, 0.0f, sr);   /* zweite Stufe ohne Resonanz: zusammen 24 dB/Oktave */
            }
            GD_COMPACT for (ch = 0; ch < 2; ++ch) {
                svf_copy(&f->svfF[ch], &f->filt);
                svf_copy(&f->svfF2[ch], &f->filt2);
                out[ch] = svf_n(&f->svfF2[ch], svf_n(&f->svfF[ch], in[ch], f->type == 14 ? 0 : 1), f->type == 14 ? 0 : 1);
            }
            break;
        }
        default: break;
    }
    f->wp = (f->wp + 1 >= GD_DELAY_LEN) ? 0 : f->wp + 1;
    *oL = out[0];
    *oR = out[1];
}

/* ------------------------------------------------------- Soundgoodizer */
GD_COLD static void good_prepare(gd_good *g, float sr)
{
    static const float fc[12] = { 40, 63, 100, 160, 250, 400, 630, 1000, 1600, 2500, 4000, 8000 };
    int i;
    memset(g, 0, sizeof *g);
#if GD_GOOD_FULLRATE
    for (i = 0; i < 12; ++i) svf_set(&g->bp[i], fc[i], 0.35f, sr);
    g->eC = 1.0f - gd_exp(-1.0f / (0.25f * sr));
#else
    for (i = 0; i < 12; ++i) svf_set(&g->bp[i], fc[i], 0.35f, sr * 0.5f); /* Analyse mit halber Rate */
    g->eC = 1.0f - gd_exp(-1.0f / (0.25f * sr * 0.5f));
#endif
    g->aLow = 1.0f - gd_exp(-GD_TWO_PI * 200.0f / sr);
    g->aHigh = 1.0f - gd_exp(-GD_TWO_PI * 3500.0f / sr);
    g->gr = 1.0f; g->ga = 1.0f;
    g->pC = 1.0f - gd_exp(-1.0f / (0.4f * sr));
    g->kLo = g->kHi = 0.0f;
}
GD_COLD static void good_set(gd_good *g, int on, float amt, int style, int autoLvl)
{
    float ratio, d;
    g->on = (uint8_t)on;
    g->autoLvl = (uint8_t)autoLvl;
    g->amt = gd_clampf(amt, 0.0f, 1.0f);
    g->style = gd_clampi(style, 0, 4);
    ratio = 1.0f + 3.0f * g->amt;
    g->makeup = gd_sqrt(1.0f / (0.35f + 0.65f / ratio)) * 0.92f;
    d = 1.0f + 2.0f * g->amt * (g->style == 2 ? 1.6f : 1.0f);
    g->satD = d;
    g->satK = (1.0f + 0.35f * (d - 1.0f)) / d;
}
/* Seltener Teil des Soundgoodizers, nicht im Sample-Takt: Tonbalance und Anzeige alle 512 Samples */
__attribute__((noinline)) GD_COLD static void good_bands(gd_good *g)
{
    int i;
    float lo = 0, mi = 0, hi = 0, tLo = 0, tHi = 0;
    for (i = 0; i < 12; ++i) {
        const float db = 3.01029996f * gd_log2x(g->e[i] + 1e-12f);
        g->bands[i] = gd_clampf((db + 70.0f) / 50.0f, 0.0f, 1.0f);
    }
    for (i = 0; i < 4; ++i) lo += g->e[i];
    for (i = 4; i < 9; ++i) mi += g->e[i];
    for (i = 9; i < 12; ++i) hi += g->e[i];
    if (mi > 1e-7f) {
        static const float TL[5] = { 1, 3, 3, 0, 1 }, TH[5] = { -4, -4, -7, 0, -3 };
        const float dL = 3.01029996f * gd_log2x((lo + 1e-9f) / (mi + 1e-9f));
        const float dH = 3.01029996f * gd_log2x((hi + 1e-9f) / (mi + 1e-9f));
        tLo = gd_clampf(TL[g->style] - dL, -6.0f, 6.0f) * g->amt;
        tHi = gd_clampf(TH[g->style] - dH, -6.0f, 6.0f) * g->amt;
    }
    g->gLo += 0.05f * (tLo - g->gLo);
    g->gHi += 0.05f * (tHi - g->gHi);
    g->kLo = gd_db2lin(g->gLo) - 1.0f;
    g->kHi = gd_db2lin(g->gHi) - 1.0f;
}
static void good_process(gd_good *g, float *l, float *r)
{
    const float m = 0.5f * (*l + *r);
    float inP, peak, att, rel, gg, ratio;
    int i, c;
#if GD_GOOD_FULLRATE
    for (i = 0; i < 12; ++i) { const float b = svf_process(&g->bp[i], m, 2); g->e[i] += g->eC * (b * b - g->e[i]); }
    if (0) {
#else
    g->half = g->half ? 0u : 1u;   /* kein ^=: Speicher-XOR kennt der Emulator nicht */
    if (g->half != 0u) g->prevM = m;
    else {
#endif
        const float x = 0.5f * (m + g->prevM);
        for (i = 0; i < 12; ++i) { const float b = svf_process(&g->bp[i], x, 2); g->e[i] += g->eC * (b * b - g->e[i]); }
    }
    if (++g->cnt >= 512) {
        g->cnt = 0;
        good_bands(g);
    }
    if (!g->on || g->amt < 0.001f) { g->ga = 1.0f; return; }
    inP = 0.5f * (*l * *l + *r * *r);
    {
        float *x[2];
        x[0] = l; x[1] = r;
        for (c = 0; c < 2; ++c) {
            float v = *x[c];
            g->lpL[c] += g->aLow * (v - g->lpL[c]);
            g->lpH[c] += g->aHigh * (v - g->lpH[c]);
            v += g->kLo * g->lpL[c] + g->kHi * (v - g->lpH[c]);
            *x[c] = v;
        }
    }
    peak = gd_maxf(gd_absf(*l), gd_absf(*r));
    att = g->style == 1 ? 0.0015f : 0.008f;
    rel = g->style == 1 ? 0.0003f : 0.0006f;
    g->env += (peak > g->env ? att : rel) * (peak - g->env);
    ratio = 1.0f + 3.0f * g->amt;
    gg = 1.0f;
    if (g->env > 0.35f) gg = (0.35f + (g->env - 0.35f) / ratio) / g->env;
    g->gr += 0.02f * (gg - g->gr);
    *l *= g->gr * g->makeup;
    *r *= g->gr * g->makeup;
    *l = gd_tanh(g->satD * *l) * g->satK;
    *r = gd_tanh(g->satD * *r) * g->satK;
    if (g->style == 4) {
        const float mm = 0.5f * (*l + *r), ss = 0.5f * (*l - *r) * (1.0f + 0.6f * g->amt);
        *l = mm + ss;
        *r = mm - ss;
    }
    g->pIn += g->pC * (inP - g->pIn);
    g->pOut += g->pC * (0.5f * (*l * *l + *r * *r) - g->pOut);
    if (g->autoLvl) {
        const float tgt = g->pOut > 1e-9f ? gd_sqrt(gd_maxf(g->pIn, 1e-12f) / g->pOut) : 1.0f;
        g->ga += 0.0004f * (gd_clampf(tgt, 0.25f, 4.0f) - g->ga);
    } else g->ga += 0.002f * (1.0f - g->ga);
    *l *= g->ga;
    *r *= g->ga;
    *l = 0.95f * gd_tanh(*l / 0.95f);
    *r = 0.95f * gd_tanh(*r / 0.95f);
}

/* -------------------------------------------------------------- Engine */
GD_COLD void gd_engine_reset_patch(gd_engine *e)
{
    int p, f;
    for (p = 0; p < GD_PARTS; ++p)
        for (f = 0; f < (e->keepNotes ? PF_A0 : PF_COUNT); ++f) e->parts[p].p[f] = gd_part_default(p, f);
    for (p = 0; p < 12; ++p)
        for (f = 0; f < L2_COUNT; ++f) e->l2[p].q[f] = gd_l2_default(f);
    for (f = 0; f < GP_DEVICE; ++f) if (f != GP_MASTERVOL) e->g[f] = gd_global_default(f);
}

/* Stimmen-Zeiger der Kanaele in den eigenen Pool setzen (auch nach dem Kopieren einer Engine noetig) */
GD_COLD static void engine_bind(gd_engine *e)
{
    int p, o = 0;
    for (p = 0; p < GD_PARTS; ++p) {
        e->parts[p].v = &e->pool[o];
        e->parts[p].l2 = &e->l2[p <= 8 ? p : (gd_is_kbd(p) ? p - 5 : 11)];
        e->parts[p].nv = gd_is_kbd(p) ? GD_MAX_VOICES : (GD_OLD_PARTS || p <= 8);
        o += e->parts[p].nv;
    }
}

/* einmal im Abbild fuer alle seltenen Aufrufe (Parameter, Anzeige) */
__attribute__((noinline)) GD_COLD float gd_powx(float b, float e) { return gd_powf(b, e); }
__attribute__((noinline)) GD_COLD float gd_log2x(float x) { return gd_log2(x); }

GD_COLD void gd_engine_init(gd_engine *e, float sampleRate)
{
    int p, i;
    { int i; for (i = 0; i < 258; ++i) g_tanh[i] = gd_tanh((float)(i - 128) * (1.0f / 25.6f)); }
    memset(e, 0, sizeof *e);
    engine_bind(e);
    for (p = 0; p < 12; ++p) { e->l2[p].md = 0.5f; e->l2[p].dest = -1; }
    e->sr = sampleRate > 1.0f ? sampleRate : 44100.0f;
    e->bpm = 120.0f;
    e->mGain = 1.0f;
    e->relCoef = gd_powx(0.9993f, 44100.0f / e->sr);
    e->g[GP_MASTERVOL] = 0.8f;
    e->g[GP_CUT] = 1.0f;
    gd_engine_reset_patch(e);
    for (p = 0; p < GD_PARTS; ++p) { e->parts[p].rng = 12345u; e->parts[p].lastNote = 60.0f; }
    g_delayOwner = g_revOwner = -1;
    reverb_layout(e->sr);
#if GD_FX_HEAP
    if (!g_delay) g_delay = (int16_t (*)[GD_DELAY_LEN])malloc(GD_DELAY_BYTES);
    if (!g_rev) g_rev = (float *)malloc(GD_REV_BYTES);
    if (!g_delay) g_delayOwner = GD_NO_BUF;
    if (!g_rev) g_revOwner = GD_NO_BUF;
    if (g_delay) memset(g_delay, 0, GD_DELAY_BYTES);
    if (g_rev) memset(g_rev, 0, GD_REV_BYTES);
#else
    memset(g_delay, 0, GD_DELAY_BYTES);
    memset(g_rev, 0, GD_REV_BYTES);
#endif
    for (i = 0; i < 3; ++i) {
        e->fx[i].type = -1;
        e->fx[i].rng = 777u + (uint32_t)i;
        e->fx[i].grainOff[1] = 0.5f;
    }
    good_prepare(&e->good, e->sr);
    gd_engine_update(e);
}

GD_COLD static tube_k tube_coef(float drive)
{
    tube_k k;
    k.g = 1.0f + 11.0f * drive;
    k.tb = gd_tanh(0.3f * drive);
    k.is = 1.0f / gd_sqrt(k.g);
    return k;
}
static int fx_dest(const gd_part *P, int part);
/* wirkt der LFO (oder blendet er gerade aus)? */
static int lfo_on(const gd_part *P) { return gd_maxf(gd_absf(P->md - 0.5f), gd_absf(P->mdT - 0.5f)) > 0.0005f; }
/* periodische Tonhoehen-Modulation einer Drum (LFO-Ziel PITCH ohne Rauschen/Huelle, PMOD SAW/SQR/TRI/S&H/SINUS):
   wird nicht ins Kit gerechnet, sondern beim Abspielen des Samples als Tonhoehe angewandt. 1 LFO, 2 PMOD */
GD_COLD static int smp_pitch_mods(const float *q)
{
    int m = 0;
    if (gd_absf(q[PF_MODDEPTH] - 0.5f) > 0.0005f && gd_roundi(q[PF_MODDEST]) == 0 && q[PF_MODNOISE] <= 0.5f &&
        (q[PF_MODSINE] > 0.5f || gd_roundi(q[PF_MODTYPE]) < 4)) m |= 1;
    if (gd_absf(q[PF_PMDEPTH] - 0.5f) > 0.0005f && (gd_roundi(q[PF_PMTYPE]) <= 3 || gd_roundi(q[PF_PMTYPE]) == 6)) m |= 2;
    return m;
}
__attribute__((noinline)) GD_COLD static float sin01_n(float x) { return gd_sin01(x); }
static int lfo_needed(const gd_part *P, int part);
static int lfo_type(const float *q);
/* Hz-Tempo eines LFOs (TEMPO 0..1), sync: BPM-Raten */
GD_COLD static float lfo_rate(const gd_engine *e, int part, float x, int sync)
{
    static const float mul[6] = { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f };
    x = gd_clampf(x, 0.0f, 1.0f);
    if (sync) return e->bpm / 60.0f * mul[gd_clampi((int)(x * 5.999f), 0, 5)];
    return part <= 8 ? 0.1f * gd_powx(50000.0f, x) : 0.05f * gd_powx(600.0f, x);
}
GD_COLD static void l2_pan(gd_part *P)
{
    const float pan = 0.25f * gd_clampf(P->p[PF_PAN] + 0.5f * P->l2->b, 0.0f, 1.0f);
    P->panL = 1.41421356f * sin01_n(pan + 0.25f); P->panR = 1.41421356f * sin01_n(pan);
    P->gl = P->gm * P->panL; P->gr = P->gm * P->panR;
}
GD_COLD static void l2_update(gd_engine *e, gd_part *P, int part)
{
    gd_lfo2 *Z = P->l2;
    const float *q = Z->q;
    const int on = gd_absf(q[L2_DEPTH] - 0.5f) > 0.0005f && q[L2_ON] > 0.5f;
    Z->type = (int8_t)(q[L2_NOISE] > 0.5f ? 5 : (q[L2_SINE] > 0.5f ? 6 : gd_clampi(gd_roundi(q[L2_TYPE]), 0, 4)));
    if (!on && gd_absf(Z->md - 0.5f) <= 0.0005f) Z->dest = -1;
    else {
        const int d = gd_clampi(gd_roundi(q[L2_DEST]), 0, GD_MDEST_N - 1);
        if (Z->dest < 0) Z->md = 0.5f;               /* weich einblenden */
        if (Z->dest != d) { Z->a = Z->b = 0.0f; Z->pLA = P->panL; Z->pRA = P->panR; }
        Z->dest = (int8_t)d;
        Z->inc = lfo_rate(e, part, q[L2_SPEED], q[L2_SYNC] > 0.5f) / e->sr;
        Z->envC = gd_exp(-6.9f / (0.005f * gd_powx(400.0f, q[L2_SPEED]) * e->sr));
        if (d == 1) P->fopen = 0;
        if (d == 3) l2_pan(P);
    }
}
GD_COLD static void part_update(gd_engine *e, int part)
{
    gd_part *P = &e->parts[part];
    const float *q = P->p;
    const float sr = e->sr;
    float decayT, rel, ampT, pmT, menvT, glideT, lb;
    static const float swT[3] = { 0.12f, 0.35f, 1.0f };
    int mf;

    lb = gd_clampf(q[PF_LOWBOOST], 0.0f, 1.0f);
    P->lbA = 1.0f - gd_exp(-GD_TWO_PI * 150.0f * (1.0f - 0.65f * lb) / sr);
    P->lbG = gd_exp2(3.32192809f * lb) - 1.0f;
    decayT = 0.02f * gd_powx(200.0f, gd_clampf(q[PF_EGTIME], 0.0f, 1.0f));
    P->decayCoef = gd_exp(-6.9f / (decayT * sr));
    rel = (gd_clampf(q[PF_ACCDECAY], 0.0f, 1.0f) - 0.5f) * 2.0f;
    P->accCoef = gd_exp(-6.9f / (decayT * gd_exp2(2.0f * rel) * sr));
    P->sweepCoef = gd_exp(-6.9f / (swT[gd_clampi(gd_roundi(q[PF_SWEEPSPD]), 0, 2)] * sr));
    {   /* MUFFLER: 1, 2 wie bisher (5 kHz, 2,2 kHz, 6 dB); 3-5 weitere 6 dB; 6-12 mit 12 dB (zwei Stufen); 11, 12 (600, 250 Hz)
           halten bei Bassdrums die Rechteckflanken von OVERDRIVE aus kleinen Lautsprechern heraus */
        static const float mfHz[13] = { 2200.0f, 5000.0f, 2200.0f, 8000.0f, 3500.0f, 1200.0f, 8000.0f, 5000.0f, 3500.0f, 2200.0f, 1200.0f, 600.0f, 250.0f };
        mf = gd_clampi(gd_roundi(q[PF_MUFFLER]), 0, 12);
        P->mufA = 1.0f - gd_exp(-GD_TWO_PI * mfHz[mf] / sr);
        P->mufTwo = mf >= 6 ? 1.0f : 0.0f;
    }
    ampT = 0.02f * gd_powx(200.0f, gd_clampf(q[PF_AMPDECAY], 0.0f, 1.0f));
    P->ampCoef = gd_exp(-6.9f / (ampT * sr));
    pmT = 0.005f * gd_powx(400.0f, gd_clampf(q[PF_PMSPEED], 0.0f, 1.0f));
    P->pmCoef = gd_exp(-6.9f / (pmT * sr));
    menvT = 0.005f * gd_powx(400.0f, gd_clampf(q[PF_MODSPEED], 0.0f, 1.0f));
    P->menvCoef = gd_exp(-6.9f / (menvT * sr));
    if (part < 13) P->natCoef = gd_exp(-6.9f / (sdef(part)->decay * sr));
    glideT = gd_is_kbd(part) ? q[PF_PITCH] * 0.5f : 0.0f;
    P->glideCoef = glideT > 0.001f ? 1.0f - gd_exp(-1.0f / (glideT * sr)) : 1.0f;
    /* GLIDE ART Intervall: gleichmaessige Geschwindigkeit, GLIDE = Zeit fuer eine Oktave (grosse Spruenge dauern laenger) */
    P->glideRate = q[PF_GLIDEMODE] > 0.5f && glideT > 0.001f ? 12.0f / (glideT * sr) : 0.0f;

    /* Raten der beiden LFOs (freilaufend) */
    P->lfoRate = lfo_rate(e, part, q[PF_MODSPEED], q[PF_MODSYNC] > 0.5f);
    P->plfoRate = lfo_rate(e, part, q[PF_PMSPEED], 0);
    P->lfoInc = P->lfoRate / sr;
    P->plfoInc = P->plfoRate / sr;
    P->tk = tube_coef(q[PF_TUBE]);
    P->menvC = gd_powx(P->menvCoef, (float)GD_BLK);
    P->pmC = gd_powx(P->pmCoef, (float)GD_BLK);
    P->cutBase = 20.0f * gd_powx(1000.0f, gd_clampf(q[PF_CUTOFF], 0.0f, 1.0f));
    P->erBase = 20.0f * gd_powx(600.0f, gd_clampf(q[PF_PITCH], 0.0f, 1.0f));
    P->osc2Ratio = gd_exp2(-1.0f + 5.0f * q[PF_OSC2P]);
    P->pitchRatio = gd_exp2((q[PF_PITCH] - 0.5f) * 4.0f); /* (pitch-0.5)*48 Halbtoene */
    if (part == 4) {
        P->mixT = gd_clap_gap(q[PF_CLAPGAP]);
        P->mixN = (float)gd_clampi(gd_roundi(q[PF_CLAPN]), 0, 4) * P->mixT + 0.002f;
        /* laengere Klatscher-Folgen als die 33 ms des Grundklangs klingen dabei langsamer aus, sonst gehen die letzten unter */
        P->clapCoef = P->mixN > 0.0351f ? gd_exp(-6.9f * 0.033f / ((P->mixN - 0.002f) * ampT * sr)) : P->ampCoef;
    } else if (part <= 8) {
        const float m = gd_clampf(q[PF_METALMIX], 0.0f, 1.0f);
        P->mixT = gd_minf(1.0f, 2.0f - 2.0f * m); P->mixN = gd_minf(1.0f, 2.0f * m);
    }
    {   /* LFO AN/AUS blendet, alles andere wirkt sofort (TRANSPOSE bei BS/LD ebenso: ganze Toene) */
        const int on = q[PF_LFOON] > 0.5f ? 2 : 1, still = !P->lfoOn || (P->md == P->mdT && on == P->lfoOn);
        P->mdT = on > 1 ? q[PF_MODDEPTH] : 0.5f;
        if (still || (gd_is_kbd(part) && gd_roundi(q[PF_MODDEST]) == 0)) P->md = P->mdT;
        P->lfoOn = on;
    }
    P->fxd = fx_dest(P, part);
    P->smpPm = GD_KIT && part < 12 ? smp_pitch_mods(q) : 0;
    P->need = lfo_needed(P, part);
    {   /* kurzer Rechenweg der Drums, Filter offen */
        const int lfo = lfo_on(P), dst = gd_clampi(gd_roundi(q[PF_MODDEST]), 0, GD_MDEST_N - 1);
        const float g = gd_maxf(0.0f, q[PF_LEVEL]) * 0.5f * 1.41421356f * e->g[GP_LEVELMAX], pan = 0.25f * gd_clampf(q[PF_PAN], 0.0f, 1.0f);
        const int sl = gd_roundi(q[PF_FLTMODEL]);
        P->lean = part <= 8 && !(lfo && (dst == 2 || dst == 3));
        /* ganz offen gilt auch bei 24/36 dB (nur das Leiter-Modell faerbt den Klang); BS/LD filtern immer */
        P->fopen = part <= 8 && (sl == 0 || sl == 3) && q[PF_CUTOFF] >= 0.999f && gd_absf(q[PF_EGINT] - 0.5f) < 4e-5f &&
                   q[PF_FTYPE] < 0.5f && q[PF_RESO] <= 0.001f && q[PF_ACCSWEEP] <= 0.0f && q[PF_FLTFM] <= 0.0f && !(lfo && dst == 1);
        P->gm = g * 0.70710678f;
        P->panL = 1.41421356f * sin01_n(pan + 0.25f); P->panR = 1.41421356f * sin01_n(pan);
        P->gl = P->gm * P->panL; P->gr = P->gm * P->panR;
    }
    l2_update(e, P, part);
    P->chordMask = 0xFFF;
    if (gd_is_kbd(part) && q[PF_CHORD_ON] > 0.5f) {
        const int len = gd_clampi(gd_roundi(q[PF_CHORD_LEN]) + 1, 1, 8);
        int k2;
        P->chordMask = 1;
        for (k2 = 0; k2 < len; ++k2) P->chordMask |= 1 << (((gd_roundi(q[PF_SLOT0 + k2]) % 12) + 12) % 12);
    }
}

GD_COLD void gd_engine_update_part(gd_engine *e, int part) { if (part != GD_ACCENT) part_update(e, part); }
GD_COLD void gd_engine_update_global(gd_engine *e)
{
    int p;
    e->bpm = gd_maxf(1.0f, e->g[GP_TEMPO]);
    e->cutT = gd_cut_time(e->g[GP_CUT]);
    good_set(&e->good, e->g[GP_GOODON] > 0.5f, e->g[GP_GOODAMT], gd_roundi(e->g[GP_GOODSTYLE]), e->g[GP_GOODAUTO] > 0.5f);
    for (p = 0; p < 3; ++p)
        fx_set(&e->fx[p], p, gd_roundi(e->g[GP_FX1_TYPE + 3 * p]), e->g[GP_FX1_E1 + 3 * p], e->g[GP_FX1_E2 + 3 * p]);
    for (p = 0; p < 3; ++p) { /* freigewordene Speicher nachtraeglich vergeben */
        gd_fx *f = &e->fx[p];
        if (fx_needs_delay(f->type) && !f->delayRes && g_delayOwner == -1) { g_delayOwner = p; f->delayRes = 1; fx_clear(f); }
        if (f->type == 0 && !f->revRes && g_revOwner == -1) { g_revOwner = p; f->revRes = 1; fx_clear(f); }
    }
}

GD_COLD void gd_engine_update(gd_engine *e)
{
    int p;
    e->bpm = gd_maxf(1.0f, e->g[GP_TEMPO]);   /* Raten im Takt */
    for (p = 0; p < GD_PARTS; ++p) if (p != GD_ACCENT) part_update(e, p);
    gd_engine_update_global(e);
}

GD_COLD void gd_engine_all_off(gd_engine *e)
{
    int k;
    for (k = 0; k < GD_POOL; ++k) e->pool[k].active = e->pool[k].held = 0;
    for (k = 0; k < GD_PARTS; ++k) e->parts[k].rolling = 0;
}

/* ROLL-Typen: 0 aus, 1 1/32 (frueher "an"), 2 1/16, 3 1/24, 4 1/48, 5 1/64, 6 schneller werdend, 7 langsamer werdend,
   8 Echo (1/16, leiser werdend, auch nach dem Gate), 9 Flam (ein leiser Nachschlag nach 25 ms) */
GD_COLD static float roll_interval_n(const gd_engine *e, int type, int n)
{
    static const float div[6] = { 8.0f, 8.0f, 4.0f, 6.0f, 12.0f, 16.0f };
    const float q = e->sr * 60.0f / e->bpm;
    float t;
    int i;
    switch (type) {
        case 6: t = q / 4.0f; for (i = 0; i < n; ++i) t *= 0.8f; return gd_maxf(t, q / 16.0f);
        case 7: t = q / 16.0f; for (i = 0; i < n; ++i) t *= 1.25f; return gd_minf(t, q / 4.0f);
        case 8: return q / 4.0f;
        case 9: return 0.025f * e->sr;
        default: return q / div[gd_clampi(type, 0, 5)];
    }
}
static int roll_type(const gd_part *P) { return P->nv == 1 && P->p[PF_ARP_ON] > 0.5f ? 0 : gd_clampi(gd_roundi(P->p[PF_ROLL]), 0, 9); }

GD_COLD void gd_engine_note_on(gd_engine *e, int part, int note, int vel127) { gd_engine_notes_on(e, part, &note, 1, vel127); }

GD_COLD void gd_engine_arp_hit(gd_engine *e, int part, int semi, int vel127)
{
    gd_engine_note_on(e, part, 60, vel127);
    e->parts[part].arpX = gd_exp2((float)semi * (1.0f / 12.0f)) - 1.0f;
    gd_engine_note_off(e, part, 60);
    e->parts[part].rolling = 0;
}

/* neue Note: Hz-LFO von vorn, Huellkurve voll. Drums (einstimmig) springen gleich auf den Anfangswert, BS/LD gleiten im
   naechsten Block dorthin, weil dort noch andere Noten klingen koennen */
GD_COLD static void l2_note(gd_part *P, int kbd)
{
    gd_lfo2 *Z = P->l2;
    const int hz = Z->q[L2_BAR] < 0.5f;
    if (hz) { Z->ph = 0.0f; Z->sh = gd_rnd(&P->rng); }
    if (!kbd && (Z->type == 4 || (hz && Z->type != 5))) {
        static const float v0[7] = { -1.0f, 1.0f, -1.0f, 0.0f, 1.0f, 0.0f, 0.0f };   /* SAW SQR TRI S&H EG NOISE SINUS bei Phase 0 */
        Z->b = (Z->type == 3 ? Z->sh : v0[Z->type]) * (Z->md - 0.5f) * 2.0f;
    }
}

GD_COLD void gd_engine_notes_on(gd_engine *e, int part, const int *notes, int nn, int vel127)
{
    const int note = notes[0];
    gd_part *P;
    gd_voice *v;
    int idx = 0, i, kbd, shaped, sample;
    float tail;
    if (part < 0 || part >= GD_PARTS || part == GD_ACCENT) return;
    P = &e->parts[part];
    if (!P->nv) return;   /* am Geraet ohne Klangquelle */
    P->arpX = 0.0f;
    kbd = gd_is_kbd(part);
    if (kbd) {
        if (P->p[PF_MONO] > 0.5f)   /* MONO: losgelassene, noch klingende Noten in ~5 ms ausblenden */
            for (i = 0; i < GD_MAX_VOICES; ++i)
                if (P->v[i].active && !P->v[i].held && P->v[i].kf <= 0.0f) P->v[i].kf = 1.0f;
        idx = -1;
        for (i = 0; i < GD_MAX_VOICES; ++i) if (!P->v[i].active) { idx = i; break; }
        if (idx < 0) {
            idx = 0;
            for (i = 1; i < GD_MAX_VOICES; ++i) if (P->v[i].age < P->v[idx].age) idx = i;
        }
    }
    v = &P->v[idx];
    tail = !v->active ? 0.0f : v->tail + (GD_KIT && v->smp ? (float)v->smp[v->spos < v->slen ? v->spos : 0] * v->sg : v->last);   /* klingende Note wird ersetzt: ihren letzten Wert weich auslaufen lassen */
    memset(v, 0, sizeof *v);
    v->tail = tail;
    v->active = 1;
    v->held = 1;
    v->note = note;
    v->nx = kbd ? gd_clampi(nn, 1, GD_CHORD_MAX) - 1 : 0;
    for (i = 0; i < v->nx; ++i) v->xr[i] = gd_exp2((float)(notes[i + 1] - note) * (1.0f / 12.0f));
    v->vel = (float)gd_clampi(vel127, 1, 127) / 127.0f;
    v->age = ++P->ageCtr;
    v->accent = (uint8_t)(part != GD_AUDIOIN && v->vel >= 0.84f);
    v->nat = v->fenv = v->menv = v->pmenv = 1.0f;
    P->fxEnv = P->l2->env = 1.0f;
    if (v->accent && P->p[PF_ACCSWEEP] > 0.001f) P->sweep = gd_minf(1.5f, P->sweep + 0.6f * (float)(v->nx + 1));   /* je Akkordnote */
    v->rng = ((uint32_t)note * 2654435761u + P->ageCtr * 97u + 1u) | 1u;
    if (GD_KIT && e->kitN > 0 && !kbd && part < 12) kit_attach(e, part, v);
    v->semis = (kbd && P->glideCoef < 1.0f) ? P->lastNote : (float)note;
    P->lastNote = (float)note;
    sample = part <= 8 ? gd_roundi(P->p[PF_SRC]) == 0 : !kbd && gd_roundi(P->p[PF_SRC]) == 1;
    (void)sample; /* keine Samples auf dem FM-1: Sample-Quelle klingt wie Synth */
    shaped = kbd || P->p[PF_AMPEG] > 0.5f || part <= 8;
    v->amp = shaped ? 0.0f : 1.0f;
    if (part < 13) {
        const float hp = sdef(part)->hp;
        v->hpA = hp > 0.0f ? 1.0f - gd_exp(-GD_TWO_PI * hp / e->sr) : 0.0f;
    }
    if (!e->rollTrig) {   /* echte Note (keine Roll-Wiederholung): Roll neu starten */
        if (part == 0) e->duckT = 15.0f * e->sr / e->bpm;   /* Absenkung dauert einen Step (1/16) */
        P->rolling = 1;
        P->rollNote = note;
        P->rollVel = P->rollVel0 = v->vel;
        P->rollIdx = 0;
        P->rollCnt = roll_interval_n(e, roll_type(P), 0);
    }
    if (P->p[PF_MODBAR] < 0.5f) { P->lfoPh = 0.0f; P->lfoSh = gd_rnd(&P->rng); }
    if (P->p[PF_PMBAR] < 0.5f) P->plfoPh = 0.0f;
    if (P->l2->dest >= 0) l2_note(P, kbd);
    e->activity |= 1u << part;
}

GD_COLD void gd_engine_note_off(gd_engine *e, int part, int note)
{
    gd_part *P;
    int k, kbd, any = 0;
    if (part < 0 || part >= GD_PARTS || part == GD_ACCENT) return;
    P = &e->parts[part];
    kbd = gd_is_kbd(part);
    for (k = 0; k < P->nv; ++k) {
        gd_voice *v = &P->v[k];
        if (!v->active || !v->held) continue;
        if (kbd && v->note != note) continue;
        v->held = 0;
        if (kbd && P->p[PF_AMPEG] <= 0.5f) v->stage = 2;
        if (!kbd) break;
    }
    for (k = 0; k < P->nv; ++k) if (P->v[k].active && P->v[k].held) any = 1;
    if (roll_type(P) < 8) P->rolling = (uint8_t)any;   /* ECHO und FLAM laufen ueber das Gate hinaus */
}

static inline float tube_stage(float *xs, float x, float drive, const tube_k *k, float *yp)
{
    const float y = (tanh_t(k->g * x + 0.3f * drive) - k->tb) * k->is;
    const float o = y - *xs + 0.995f * *yp;
    *xs = y;
    *yp = o;
    return o;
}


/* LFO-Ziel PITCH bei BS/LD = TRANSPOSE: ganze Halbtoene, bei CHORD AN nur Stufen des Akkords (Maske der Tonklassen) */
__attribute__((noinline)) GD_COLD static float transp_q(int m, float t)
{
    int lo = (int)gd_floorf(t), hi = lo + 1;
    for (;;) {
        if (t - (float)lo <= (float)hi - t) { if ((m >> (((lo % 12) + 12) % 12)) & 1) return (float)lo; --lo; }
        else { if ((m >> (((hi % 12) + 12) % 12)) & 1) return (float)hi; ++hi; }
    }
}

/* LFO-Verlauf eines Parts fuer einen Block (alle Stimmen des Parts teilen ihn) */
/* LFO-Werte eines Parts am Blockanfang [0] und Blockende [1] (alle Stimmen des Parts teilen sie). Die Modulation
   wird im Block-Takt (GD_BLK Samples) gerechnet und in den Stimmen linear uebergeblendet; nur Rausch-Modulation
   (Drum-LFO RAUSCHEN, PMOD ZUFALL) laeuft weiter im Sample-Takt. */
typedef struct { float ph[2], sh[2], sm[2], pph[2], psh[2]; } lfo_blk;

/* eine LFO-Phase (LFO oder PMOD) um einen Block weiter; TAKT: Phase aus der Songposition */
__attribute__((noinline)) GD_HOT static void lfo_step(gd_part *P, float *ph, float *sh, float speed, int bar, int loop, float inc, float beat, int base)
{
    float t = *ph + inc;
    if (bar) {
        const int k = gd_bar_step(speed), n = k > GD_BARSTEPS ? 0 : k - GD_BAR1 + 1;
        beat *= 0.25f;   /* ab hier Takte */
        /* base ist ein Vielfaches von 16 Takten: geht bei allen Stufen bis 1 Takt glatt auf. Pattern: der Sequencer
           stellt beat nur um 64 Pattern zurueck, das geht bei 2 .. 64 Pattern ebenso auf */
        t = n < 2 ? ((loop ? 0.0f : (float)base) + beat) * gd_bar_rate(k) : ((float)(loop ? base % n : base) + beat) / (float)n;
    }
    if (loop) {
        t -= gd_floorf(t);
        if (t < *ph) *sh = gd_rnd(&P->rng);
    } else if (t >= 1.0f) t = 0.9999f;
    *ph = t;
}

/* need: 1 LFO, 2 PMOD (nur was gebraucht wird, siehe lfo_needed) */
GD_HOT static void lfo_run(gd_engine *e, gd_part *P, float beat0, float binc, int c, lfo_blk *L, int need)
{
    const float *q = P->p;
    const float beat = beat0 + binc * (float)c;
    if (need & 1) {
        L->ph[0] = P->lfoPh; L->sh[0] = P->lfoSh; L->sm[0] = P->lfoSm;
        lfo_step(P, &P->lfoPh, &P->lfoSh, q[PF_MODSPEED], q[PF_MODBAR] > 0.5f, q[PF_MODLOOP] > 0.5f, P->lfoInc * (float)c, beat, e->barBase);
        if (q[PF_MODNOISE] > 0.5f) {
            const int k = gd_bar_step(q[PF_MODSPEED]);
            const float hz = q[PF_MODBAR] > 0.5f ? 0.25f * binc * e->sr * gd_bar_rate(k) : P->lfoRate;
            P->lfoSm += gd_minf(1.0f, GD_TWO_PI * hz / e->sr * (float)c) * (P->lfoSh - P->lfoSm);
        }
        L->ph[1] = P->lfoPh; L->sh[1] = P->lfoSh; L->sm[1] = P->lfoSm;
    }
    if (need & 2) {
        L->pph[0] = P->plfoPh; L->psh[0] = P->plfoSh;
        lfo_step(P, &P->plfoPh, &P->plfoSh, q[PF_PMSPEED], q[PF_PMBAR] > 0.5f, 1, P->plfoInc * (float)c, beat, e->barBase);
        L->pph[1] = P->plfoPh; L->psh[1] = P->plfoSh;
    }
}

/* LFO- bzw. PMOD-Wert (-1..1) zum Zeitpunkt k (0 Blockanfang, 1 Blockende). Formen wie in der Liste TYP:
   0 SAW, 1 SQR, 2 TRI, 3 S&H, 4 EG, 5 NOISE (LFO: geglaettetes S&H; PMOD rechnet je Sample), 6 SINUS */
__attribute__((noinline)) GD_HOT static float mod_val(const lfo_blk *L, int k, int pm, int type, float env)
{
    const float ph = pm ? L->pph[k] : L->ph[k];
    switch (type) {
        case 0: return 2.0f * ph - 1.0f;
        case 1: return ph < 0.5f ? 1.0f : -1.0f;
        case 2: return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
        case 3: return pm ? L->psh[k] : L->sh[k];
        case 4: return env;
        case 5: return pm ? 0.0f : L->sm[k];
        default: return gd_sin01(ph);
    }
}
GD_HOT static int lfo_type(const float *q) { return q[PF_MODNOISE] > 0.5f ? 5 : (q[PF_MODSINE] > 0.5f ? 6 : gd_clampi(gd_roundi(q[PF_MODTYPE]), 0, 4)); }

/* LFO 2 eines Kanals einen Block weiter; Effekt-Ziele werden gleich gesammelt */
__attribute__((noinline)) GD_COLD static void l2_run(gd_engine *e, gd_part *P, float binc, int c, float *acc, int *cnt)
{
    gd_lfo2 *Z = P->l2;
    const float *q = Z->q;
    const int bar = q[L2_BAR] > 0.5f;
    const float t = q[L2_ON] > 0.5f ? q[L2_DEPTH] : 0.5f;
    lfo_blk L;
    if (Z->md != t) {   /* Tiefe und AN/AUS in ~10 ms, knackfrei */
        Z->md += 0.12f * (t - Z->md);
        if (gd_absf(t - Z->md) < 0.002f) Z->md = t;
    }
    lfo_step(P, &Z->ph, &Z->sh, q[L2_SPEED], bar, q[L2_LOOP] > 0.5f, Z->inc * (float)c, e->beatPos + binc * (float)c, e->barBase);
    if (Z->type == 5) {
        const float w = bar ? 0.25f * binc * gd_bar_rate(gd_bar_step(q[L2_SPEED])) : Z->inc;
        Z->sm += gd_minf(1.0f, GD_TWO_PI * w * (float)c) * (Z->sh - Z->sm);
    }
    if (Z->type == 4) Z->env *= gd_powx(Z->envC, (float)c);
    L.ph[1] = Z->ph; L.sh[1] = Z->sh; L.sm[1] = Z->sm;
    Z->a = Z->b;
    Z->b = mod_val(&L, 1, 0, Z->type, Z->env) * (Z->md - 0.5f) * 2.0f;
    if (Z->dest > 3) { acc[Z->dest - 4] += Z->b; ++cnt[Z->dest - 4]; }
    else if (Z->dest == 3) { Z->pLA = P->panL; Z->pRA = P->panR; l2_pan(P); }
    if (Z->md == 0.5f) { Z->dest = -1; Z->a = Z->b = 0.0f; }
}

/* Effekt-Ziel des LFO (0..5 = FX1 EDIT1, FX1 EDIT2, ... FX3 EDIT2) oder -1 */
__attribute__((noinline)) GD_COLD static int fx_dest(const gd_part *P, int part)
{
    const int d = gd_roundi(P->p[PF_MODDEST]);
    if (part == GD_AUDIOIN || d < 4 || !lfo_on(P)) return -1;
    return gd_clampi(d, 4, GD_MDEST_N - 1) - 4;
}

/* LFO eines Parts auf einen Effektparameter: laeuft auch ohne klingende Stimme; Wert am Blockende wie in
   render_voice_block (Rauschen geglaettet, Huellkurve je Part) */
__attribute__((noinline)) GD_HOT static void fx_part_mod(gd_engine *e, gd_part *P, int need, float binc, int c, lfo_blk *L, float *acc, int *cnt)
{
    const float *q = P->p;
    const int t = lfo_type(q);
    P->lfoLag += c;
    if (need || P->lfoLag >= 64) {   /* ohne Stimme, die den LFO braucht, reicht es alle 64 Samples (~1,5 ms) */
        const int n = P->lfoLag;
        P->lfoLag = 0;
        lfo_run(e, P, e->beatPos - binc * (float)(n - c), binc, n, L, 1 | need);
        if (t == 4) P->fxEnv *= gd_powx(P->menvCoef, (float)n);
        P->fxVal = mod_val(L, 1, 0, t, P->fxEnv) * (P->md - 0.5f) * 2.0f;
    }
    acc[P->fxd] += P->fxVal;
    ++cnt[P->fxd];
}

/* Effektparameter: Ziel = Grundwert + Mittel der LFOs, je Block geglaettet (kein Knacksen) */
__attribute__((noinline)) GD_COLD static void fx_mod_apply(gd_engine *e, int c)
{
    const float sm = c > 16 ? 0.11f : 0.057f;   /* ~6 ms: Spruenge (SAW, SQR, S&H) knacken sonst im Effekt */
    int k;
    for (k = 0; k < 3; ++k) e->fx[k].modded = 0;
    for (k = 0; k < 6; ++k) {
        gd_fx *f = &e->fx[k >> 1];
        float *x = (k & 1) ? &f->e2 : &f->e1;
        const float m = e->fxMod[k], t = gd_clampf(e->g[GP_FX1_E1 + k + (k >> 1)] + 0.5f * m, 0.0f, 1.0f);
        if (m != 0.0f || *x != t) {
            f->modded = 1;
            *x += sm * (t - *x);
            if (gd_absf(t - *x) < 1e-4f) *x = t;
        }
    }
}

/* braucht eine Stimme des Parts die LFO-Bloecke? (sonst entfaellt lfo_run: spart ~4 % auf Kern 1) */
GD_COLD static int lfo_needed(const gd_part *P, int part)   /* Bit 0 LFO, Bit 1 PMOD */
{
    const float *q = P->p;
    int need = 0;
    if (lfo_on(P)) {
        const int t = lfo_type(q);
        if (t != 4 && (t != 5 || part > 8)) need = 1;
    }
    if (gd_absf(q[PF_PMDEPTH] - 0.5f) > 0.0005f) {
        const int t = gd_roundi(q[PF_PMTYPE]);
        if (t <= 3 || t == 6) need |= 2;
    }
    return need;
}

/* Eine Stimme fuer c Samples; addiert auf pl/pr. Alle blockkonstanten Werte werden vorab bestimmt. */
/* ---------------------------------------------------------------- Drum-Kit */
/* Schluessel ueber alle Part-Parameter (auf 1/65536 gerundet, damit Web und Geraet trotz unterschiedlicher
   Compiler denselben Wert ergeben), Part und Abtastrate */
uint32_t gd_part_bake_key(const gd_engine *e, int part)
{
    const float *q = e->parts[part].p;
    uint32_t h = 2166136261u;
    int i;
    for (i = 0; i <= PF_COUNT; ++i) {
        const float x = i < PF_COUNT ? q[i] : e->sr;
        const int32_t v = (int32_t)(x * 65536.0f + (x >= 0.0f ? 0.5f : -0.5f));
        int b;
        for (b = 0; b < 4; ++b) { h ^= (uint32_t)(v >> (8 * b)) & 255u; h *= 16777619u; }
    }
    h ^= (uint32_t)part; h *= 16777619u;
    return h;
}

/* vorrechenbar: eine Drum-Stimme haengt nur von ihren Parametern und dem Anschlag ab (kein freilaufender LFO,
   kein Akzent-Sweep, keine Pan-Modulation) */
int gd_part_bakeable(const gd_engine *e, int part)
{
    const float *q;
    int er, modOn, pmOn, mtype, pmtype, dest;
    if (part < 0 || part >= 12) return 0;
    q = e->parts[part].p;
    er = part <= 8;
    modOn = gd_absf((q[PF_MODDEPTH] - 0.5f) * 2.0f) > 0.001f;
    pmOn = gd_absf((q[PF_PMDEPTH] - 0.5f) * 2.0f) > 0.001f;
    mtype = gd_roundi(q[PF_MODTYPE]);
    pmtype = gd_roundi(q[PF_PMTYPE]);
    dest = gd_clampi(gd_roundi(q[PF_MODDEST]), 0, GD_MDEST_N - 1);
    (void)pmOn; (void)pmtype;   /* PMOD: Huelle/Zufall im Kit, periodisch beim Abspielen (smp_pitch_mods) */
    if (modOn && dest < 4) {
        const int noise = q[PF_MODNOISE] > 0.5f, sine = q[PF_MODSINE] > 0.5f;
        if (dest == 3) return 0;
        if (noise ? !er : ((sine || mtype < 4) && dest != 0)) return 0;
    }
    if (q[PF_ACCSWEEP] > 0.001f) return 0;
    return 1;
}

static int kit_linear(const float *q)
{
    return gd_clampf(q[PF_LOWBOOST], 0.0f, 1.0f) <= 0.001f && gd_minf(q[PF_OVERDRIVE], 1.0f) <= 0.001f;
}

GD_COLD static void kit_attach(gd_engine *e, int part, gd_voice *v)
{
    const gd_part *P = &e->parts[part];
    const int vel = gd_roundi(v->vel * 127.0f), acc = v->accent;
    const gd_kit_entry *best = 0;
    uint32_t key;
    int i;
    if (!gd_part_bakeable(e, part)) return;
    key = gd_part_bake_key(e, part);
    for (i = 0; i < e->kitN; ++i) {
        const gd_kit_entry *k = &e->kitE[i];
        if (k->part != part || k->key != key) continue;
        if (k->vel == vel) { best = k; break; }
        if ((k->vel >= 107) == acc && kit_linear(P->p)) best = k;   /* gleiche Akzentstufe, linear skalierbar */
    }
    if (!best) return;
    v->smp = e->kitPcm + best->off;
    v->slen = best->len;
    v->spos = 0;
    v->sg = (2.0f / 32768.0f) * (float)vel / (float)best->vel;
}

static float mod_val(const lfo_blk *L, int k, int pm, int type, float env);
static int lfo_type(const float *q);

/* Drum-Sample mit Tonhoehe per LFO/PMOD: mit wechselnder Geschwindigkeit lesen (linear interpoliert) */
__attribute__((noinline)) GD_COLD static void play_sample_pitched(const gd_part *P, gd_voice *v, const lfo_blk *L, float gl, float gr, float *pl, float *pr, int c)
{
    const float *q = P->p;
    int i;
    float a = 0.0f, b = 0.0f, r, dr, pos = v->sfr;
    uint32_t ip = v->spos;
    if (P->smpPm & 1) {
        const float d = (P->md - 0.5f) * 96.0f;
        const int t = lfo_type(q);
        a += mod_val(L, 0, 0, t, 0.0f) * d; b += mod_val(L, 1, 0, t, 0.0f) * d;
    }
    if (P->smpPm & 2) {
        const float d = (q[PF_PMDEPTH] - 0.5f) * 96.0f;
        const int t = gd_roundi(q[PF_PMTYPE]);
        a += mod_val(L, 0, 1, t, 0.0f) * d; b += mod_val(L, 1, 1, t, 0.0f) * d;
    }
    r = gd_exp2(a * (1.0f / 12.0f));
    dr = (gd_exp2(b * (1.0f / 12.0f)) - r) / (float)c;
    {
        float kf = v->kf > 0.0f ? v->kf : 1.0f;
        const float kd = v->kf > 0.0f ? GD_KF_FADE : 1.0f;
        const uint32_t last = v->slen - 1u;
        for (i = 0; i < c; ++i) {
            float x;
            if (ip >= last) { v->active = 0; break; }
            x = ((float)v->smp[ip] + (float)(v->smp[ip + 1] - v->smp[ip]) * pos) * kf;
            kf *= kd;
            pl[i] += x * gl; pr[i] += x * gr;
            pos += r; r += dr;
            while (pos >= 1.0f) { pos -= 1.0f; ++ip; }
        }
        if (v->kf > 0.0f) { v->kf = kf; if (kf < 0.001f) v->active = 0; }
    }
    v->spos = ip; v->sfr = pos;
    v->t += (float)c / 44100.0f;
}

GD_HOT static void play_sample(const gd_part *P, gd_voice *v, const lfo_blk *L, float *pl, float *pr, int c)
{
    const float gl = P->gl * v->sg, gr = P->gr * v->sg;
    int i;
    if (P->smpPm) { play_sample_pitched(P, v, L, gl, gr, pl, pr, c); return; }
    {
    const int16_t *s = v->smp + v->spos;
    int n = (int)(v->slen - v->spos);
    if (n > c) n = c;
    if (v->kf > 0.0f) {
        GD_COMPACT for (i = 0; i < n; ++i) {
            const float x = (float)s[i] * v->kf;
            v->kf *= GD_KF_FADE;
            pl[i] += x * gl; pr[i] += x * gr;
        }
        if (v->kf < 0.001f) n = (int)(v->slen - v->spos);
    } else {
        for (i = 0; i < n; ++i) { const float x = (float)s[i]; pl[i] += x * gl; pr[i] += x * gr; }
    }
    v->spos += (uint32_t)n;
    v->t += (float)n / 44100.0f;
    if (v->spos >= v->slen) v->active = 0;
    }
}

/* Modulation einer Stimme fuer einen Block: Werte am Anfang (A) und Ende (B) samt Schrittweiten (Platz im Abbild:
   einmal je Block und Stimme, daher nicht eingebettet) */
typedef struct {
    float modA, dMod, pmA, dPm, tq, pmul, dPmul, gL, gR, dgL, dgR;
    int noiseEr, pm5, psPitch;
} vmod;

__attribute__((noinline)) GD_HOT static void vmod_setup(vmod *M, const gd_part *P, gd_voice *v, const lfo_blk *L, int kbd, int er, int c, int mdest,
                                                     float gain, float pan0, float gL0, float gR0)
{
    const float *q = P->p;
    const float depth = (P->md - 0.5f) * 2.0f, pd = (q[PF_PMDEPTH] - 0.5f) * 2.0f;
    const int modOn = gd_absf(depth) > 0.001f && mdest < 4, pmOn = gd_absf(pd) > 0.001f, pmtype = gd_roundi(q[PF_PMTYPE]);
    const int mtype = lfo_type(q), noise = mtype == 5;
    const int dest = modOn ? mdest : -1;
    const float pscale = er ? 48.0f : 12.0f, ic = 1.0f / (float)c;
    const gd_lfo2 *const Z = P->l2;   /* Ziele PITCH und PAN; CUTOFF siehe filt_block, AMP im Kanal */
    int k;
    M->modA = M->pmA = M->tq = 0.0f; M->pmul = 1.0f; M->dPmul = 0.0f;
    M->gL = gL0; M->gR = gR0; M->dgL = M->dgR = 0.0f;
    M->dMod = M->dPm = 0.0f;
    M->noiseEr = M->pm5 = M->psPitch = 0;
    if (Z->dest == 3 && dest != 3) {
        M->gL = P->gm * Z->pLA; M->gR = P->gm * Z->pRA;
        M->dgL = (P->gl - M->gL) * ic; M->dgR = (P->gr - M->gR) * ic;
    }
    if (!modOn && !pmOn && Z->dest != 0) { v->mOk = 0; return; }   /* ohne LFO und PMOD */
    M->noiseEr = modOn && noise && er;
    M->pm5 = pmOn && pmtype == 5;
    M->psPitch = (M->noiseEr && dest == 0) || M->pm5;
    /* k = 0: Blockanfang (nur im ersten Block einer Stimme, sonst gilt das Ende des vorigen), k = 1: Blockende */
    for (k = v->mOk ? 1 : 0; k < 2; ++k) {
        float m = 0.0f, pm = 0.0f, u = 1.0f, l = gL0, r = gR0;
        if (k) { v->menv *= P->menvC; v->pmenv *= P->pmC; }
        if (modOn && !M->noiseEr) m = mod_val(L, k, 0, mtype, v->menv) * depth;
        if (pmOn && !M->pm5) pm = mod_val(L, k, 1, pmtype, v->pmenv) * pd * pscale;
        if (!kbd && Z->dest == 0) pm += (k ? Z->b : Z->a) * 48.0f;
        if (!kbd && !M->psPitch) {
            const float a = (dest == 0 ? m * pscale : 0.0f) + pm;
            if (a != 0.0f) u = gd_exp2(a * (1.0f / 12.0f));
        }
        if (dest == 3 && !M->noiseEr) {
            const float pn = 0.25f * gd_clampf(pan0 + m * 0.5f, 0.0f, 1.0f);
            l = gain * sin01_n(pn + 0.25f); r = gain * sin01_n(pn);
        }
        if (k) {
            M->modA = v->mB; M->dMod = (m - v->mB) * ic;
            M->pmA = v->pB; M->dPm = (pm - v->pB) * ic;
            M->pmul = v->uB; M->dPmul = (u - v->uB) * ic;
            if (dest == 3) { M->gL = v->lB; M->dgL = (l - v->lB) * ic; M->gR = v->rB; M->dgR = (r - v->rB) * ic; }
        }
        v->mB = m; v->pB = pm; v->uB = u; v->lB = l; v->rB = r;
    }
    v->mOk = 1;
    if (kbd && dest == 0) M->tq = transp_q(P->chordMask, v->mB * 24.0f);
    if (kbd && Z->dest == 0) M->tq += transp_q(P->chordMask, Z->b * 24.0f);
}

static inline uint32_t metal_inc(float hi, float lo) { return ((uint32_t)(int32_t)gd_minf(hi, 32000.0f) << 16) + (uint32_t)(int32_t)gd_minf(lo, 32000.0f); }

/* Tonhoehenfaktor je Sample mit Rauschen: Rausch-LFO (n) und PMOD ZUFALL (r) in Halbtoenen; nur Drums */
__attribute__((noinline)) GD_HOT static void tp_noise(const vmod *M, gd_voice *v, float n, float r, float *tp, int c)
{
    float pm = M->pmA * (1.0f / 12.0f);
    const float d = M->dPm * (1.0f / 12.0f);
    int i;
    n = M->noiseEr ? n * (1.0f / 12.0f) : 0.0f;
    r = M->pm5 ? r * (1.0f / 12.0f) : 0.0f;
    if (n == 0.0f) { n = r; r = 0.0f; }   /* nur eines von beiden: eine Zufallszahl je Sample */
    GD_COMPACT for (i = 0; i < c; ++i) {
        float a = pm + gd_rnd(&v->rng) * n;
        if (r != 0.0f) a += gd_rnd(&v->rng) * r;
        tp[i] = gd_exp2q(a);
        pm += d;
    }
}

/* Klangquelle der Drums fuer einen Block nach x[]. tp[]: Tonhoehenfaktor je Sample; perS 0: Metall rechnet je Block */
__attribute__((noinline)) GD_HOT static void drum_src(const gd_part *P, gd_voice *v, int part, const float *tp, int perS, float *x, int c, float dt)
{
    int i;
    if (part <= 3) {
        const float hz = P->erBase * (1.0f + P->arpX) * dt;
        const int tri = gd_roundi(P->p[PF_SRC]) == 2;
        float ph = v->ph1;
        GD_COMPACT for (i = 0; i < c; ++i) {
            ph += gd_minf(hz * tp[i], 0.45f);
            if (ph >= 1.0f) ph -= 1.0f;
            x[i] = tri ? tri01(ph) : gd_sin01u(ph);
        }
        v->ph1 = ph;
        v->o2 = perS ? hz : hz * tp[c - 1];   /* Tonhoehe fuer soft_edges (o2 brauchen sonst nur BS/LD) */
    } else {
        const synth_def *def = &k_defs[part];
        const float hpA = v->hpA;   /* 0: ohne Hochpass */
        float lp = v->nlp;
        uint32_t rng = v->rng;
        GD_COMPACT for (i = 0; i < c; ++i) { const float wn = gd_rnd(&rng); lp += hpA * (wn - lp); x[i] = wn - lp; }
        v->rng = rng; v->nlp = lp;
        if (def->kind == S_METAL) {
            /* Sechs Rechtecke: je zwei 16-Bit-Phasen in einem Wort, der Ueberlauf ersetzt floor, das oberste Bit ist das
               Rechteck. So bleibt alles in Registern. (Uebertrag der unteren in die obere Phase: 1/65536 Periode) */
            const float base = def->f0 * P->pitchRatio * (1.0f + P->arpX) * dt, g = 0.7f * def->noise * P->mixN, tn = 0.1f * def->tone * P->mixT;
            uint32_t a = v->mph[0], b = v->mph[1], d = v->mph[2], ia = 0, ib = 0, id = 0;
            GD_COMPACT for (i = 0; i < c; ++i) {
                uint32_t s;
                if (i == 0 || perS) {
                    const float f = base * tp[i] * 65536.0f;
                    ia = metal_inc(f, f * 1.4471f); ib = metal_inc(f * 1.6170f, f * 1.9265f); id = metal_inc(f * 2.5028f, f * 2.6637f);
                }
                a += ia; b += ib; d += id;
                s = ((a >> 15) & 0x10001u) + ((b >> 15) & 0x10001u) + ((d >> 15) & 0x10001u);
                x[i] = (float)(6 - 2 * (int)((s + (s >> 16)) & 7u)) * tn + x[i] * g;
            }
            v->mph[0] = a; v->mph[1] = b; v->mph[2] = d;
        } else if (def->kind != S_CLAP || v->t < P->mixN) {
            const float gap = P->mixT, inv = 1.0f / gap, on = gap * (6.0f / 11.0f), end = P->mixN;   /* CLAP */
            float t = v->t;
            GD_COMPACT for (i = 0; i < c; ++i) {
                float b = def->noise;
                if (def->kind == S_CLAP) b = t < end && t - gap * gd_floorf(t * inv) >= on ? 0.35f : 1.0f;
#if GD_OLD_PARTS
                else if (def->kind == S_GLITCH) b = (((int)(t * 30.0f)) & 1) ? 1.0f : 0.15f;
#endif
                x[i] *= b;
                t += dt;
            }
        }
    }
}

/* RESO ueber 100 %: Daempfung negativ, der Filter schwingt selbst. Eine mit dem Pegel wachsende Zusatzdaempfung haelt
   den Ton bei jeder Frequenz gleich laut (etwa wie der Oszillator); knapp ueber 100 % setzt sie sanft ein */
__attribute__((noinline)) GD_HOT static void svf_whistle(const gd_svf *f, float *s1, float *s2, float *x, int n, int type)
{
    const float a1 = f->a1, a2 = f->a2, a3 = f->a3, k = f->k;
    const float q = 0.04f - k, kb = 0.04f + (0.04f - k) * 1.5f;   /* Bandpass: k waere fast 0 */
    float c1 = *s1, c2 = *s2;
    int i;
    GD_COMPACT for (i = 0; i < n; ++i) {
        const float u = x[i] - q * c1 * gd_minf(c1 * c1, 1.5f), v3 = u - c2, v1 = a1 * c1 + a2 * v3, v2 = c2 + a2 * c1 + a3 * v3;
        c1 = gd_clampf(2.0f * v1 - c1, -4.0f, 4.0f);
        c2 = gd_clampf(2.0f * v2 - c2, -4.0f, 4.0f);
        x[i] = type == 0 ? v2 : (type == 1 ? u - k * v1 - v2 : (type == 2 ? kb * v1 : v1));
    }
    *s1 = c1; *s2 = c2;
}

/* n Samples durch einen SVF (Zustand in Registern, je Art eine Schleife) */
__attribute__((noinline)) GD_HOT static void svf_run(const gd_svf *f, float *s1, float *s2, float *x, int n, int type)
{
    const float a1 = f->a1, a2 = f->a2, a3 = f->a3, k = f->k;
    float c1 = *s1, c2 = *s2;
    int i;
    if (k < 0.0399f) { svf_whistle(f, s1, s2, x, n, type); return; }
    if (type == 0) GD_COMPACT for (i = 0; i < n; ++i) {   /* Tiefpass: der haeufigste Fall ohne Abfrage je Sample */
        const float v3 = x[i] - c2, v1 = a1 * c1 + a2 * v3, v2 = c2 + a2 * c1 + a3 * v3;
        c1 = 2.0f * v1 - c1;
        c2 = 2.0f * v2 - c2;
        x[i] = v2;
    } else GD_COMPACT for (i = 0; i < n; ++i) {
        const float v3 = x[i] - c2, v1 = a1 * c1 + a2 * v3, v2 = c2 + a2 * c1 + a3 * v3;
        c1 = 2.0f * v1 - c1;
        c2 = 2.0f * v2 - c2;
        x[i] = type == 1 ? x[i] - k * v1 - v2 : (type == 2 ? k * v1 : v1);
    }
    *s1 = c1; *s2 = c2;
}

/* zwei Ein-Pol-Tiefpaesse (TPT) hintereinander = SVF ohne Resonanz (k = 2), gleicher Frequenzgang, halber Aufwand */
__attribute__((noinline)) GD_HOT static void pole2_run(float g, float *s, float *x, int n)
{
    float z1 = s[0], z2 = s[1];
    int i;
    GD_COMPACT for (i = 0; i < n; ++i) {
        float u = (x[i] - z1) * g, y = u + z1;
        z1 = y + u;
        u = (y - z2) * g; y = u + z2;
        z2 = y + u;
        x[i] = y;
    }
    s[0] = z1; s[1] = z2;
}

/* 36 dB ohne Resonanz: alle sechs Pole in einer Schleife */
__attribute__((noinline)) GD_HOT static void pole6_run(float g, float *a, float *s, float *x, int n)
{
    float z1 = a[0], z2 = a[1], z3 = s[0], z4 = s[1], z5 = s[2], z6 = s[3];
    int i;
    GD_COMPACT for (i = 0; i < n; ++i) {
        float u = (x[i] - z1) * g, y = u + z1;
        z1 = y + u; u = (y - z2) * g; y = u + z2;
        z2 = y + u; u = (y - z3) * g; y = u + z3;
        z3 = y + u; u = (y - z4) * g; y = u + z4;
        z4 = y + u; u = (y - z5) * g; y = u + z5;
        z5 = y + u; u = (y - z6) * g; y = u + z6;
        z6 = y + u;
        x[i] = y;
    }
    a[0] = z1; a[1] = z2; s[0] = z3; s[1] = z4; s[2] = z5; s[3] = z6;
}

/* Filter einer Stimme fuer einen Block in x[]. Koeffizienten hoechstens alle 8 Samples und nur bei hoerbarer Aenderung.
   m, dm: LFO auf CUTOFF am Blockanfang und je Sample (rnd != 0: Rauschen mit dieser Tiefe) */
__attribute__((noinline)) GD_HOT static void filt_block(const gd_engine *e, const gd_part *P, gd_voice *v, int kbd, float m, float dm, float rnd, float *x, int c)
{
    const float *q = P->p;
    const int ftype = gd_clampi(gd_roundi(q[PF_FTYPE]), 0, 3);
    /* STEILHEIT (PF_FLTMODEL): 12/18/24/36 dB fuer alle Filtertypen. Tiefpass 18/24 dB rechnet wie bisher mit dem
       303- bzw. Ladder-Modell (Presets unveraendert); sonst SVF plus weitere Stufen ohne Resonanz: 18 dB = ein Pol,
       24 dB = zweiter SVF, 36 dB = drei SVF. Deren Zustand liegt im dann ungenutzten Ladder-Speicher der Stimme. */
    const int slope = gd_clampi(gd_roundi(q[PF_FLTMODEL]), 0, 3);
    const int fmodel = ftype == 0 && (slope == 1 || slope == 2) ? slope : 0, extra = fmodel ? 0 : slope;
    const int fKey = 1 + slope * 4 + ftype;
    const float fcoef = v->accent ? P->accCoef : P->decayCoef, trk = kbd ? q[PF_FLTTRACK] : 0.0f;
    const float accSw = q[PF_ACCSWEEP], fltFM = q[PF_FLTFM];
    const float egIntB = (q[PF_EGINT] - 0.5f) * 2.0f * (1.0f - 0.6f * trk) * (v->accent ? 1.0f + 0.5f * accSw : 1.0f);
    const int env = egIntB != 0.0f || accSw != 0.0f;   /* Filterhuellkurve hoerbar? */
    const float za = P->l2->dest == 1 ? 4.0f * P->l2->a : 0.0f, zd = P->l2->dest == 1 ? 4.0f * (P->l2->b - P->l2->a) / (float)c : 0.0f;   /* LFO 2 auf CUTOFF */
    float sweep = P->sweep, fenv = v->fenv;
    int i = 0, j, n;
    while (i < c) {
        float *const y = x + i;
        fenv *= fcoef; sweep *= P->sweepCoef;
        if (v->fcnt <= 0) {
            const float sw = sweep * accSw;
            float oct = egIntB * fenv * 6.0f + sw * 2.5f + fltFM * v->fmOut * 3.0f, res = gd_minf(gd_maxf(1.0f, q[PF_RESO]), q[PF_RESO] + 0.35f * sw);
            v->fcnt = 8;
            oct += 4.0f * (rnd != 0.0f ? gd_rnd(&v->rng) * rnd : m + dm * (float)i);
            oct += za + zd * (float)i;
            if (kbd) oct += trk * (v->semis - 60.0f) * (1.0f / 12.0f);
            /* nur bei hoerbarer Aenderung neu rechnen (0,002 Oktaven = 2 Cent) */
            if (v->fKey != fKey || v->fBase != P->cutBase || gd_absf(oct - v->fOct) > 0.002f || gd_absf(res - v->fRes) > 0.002f) {
                const float fc = P->cutBase * gd_exp2q(oct);
                v->fKey = fKey; v->fBase = P->cutBase; v->fOct = oct; v->fRes = res;
                if (fmodel > 0) ladder_set(&v->lad, fc, res, e->sr, fmodel);
                else {
                    v->opG = pole_set(fc, e->sr);
                    if (ftype || res > 0.0f) svf_set(&v->svf, fc, res, e->sr);   /* Tiefpass ohne Resonanz rechnet nur mit opG */
                }
            }
        }
        n = gd_clampi(v->fcnt, 1, c - i);
        v->fcnt -= n;
        if (env) GD_COMPACT for (j = 1; j < n; ++j) { fenv *= fcoef; sweep *= P->sweepCoef; }
        if (fmodel > 0) { GD_COMPACT for (j = 0; j < n; ++j) y[j] = ladder_process(&v->lad, y[j], fmodel); }
        else {
            if (ftype == 0 && v->fRes <= 0.0f) {   /* ohne Resonanz (k = 2) dasselbe wie zwei Pole: z1 = ic1 + ic2, z2 = ic2 */
                float z[2];
                z[0] = v->svf.ic1 + v->svf.ic2; z[1] = v->svf.ic2;
                if (extra == 3) pole6_run(v->opG, z, v->lad.s, y, n);
                else pole2_run(v->opG, z, y, n);
                v->svf.ic1 = z[0] - z[1]; v->svf.ic2 = z[1];
            } else svf_run(&v->svf, &v->svf.ic1, &v->svf.ic2, y, n, ftype);
            if (extra == 1) {
                float z = v->lad.open;
                GD_COMPACT for (j = 0; j < n; ++j) {
                    const float u = (y[j] - z) * v->opG, lp = u + z;
                    z = lp + u;
                    y[j] = ftype == 1 ? y[j] - lp : lp;
                }
                v->lad.open = z;
            } else if (extra != 3 || ftype || v->fRes > 0.0f) GD_COMPACT for (j = 0; j < extra - 1; ++j) {
                if (ftype) {   /* SVF ohne Resonanz aus dem Ein-Pol-Wert G: a1 = (1 - G)^2, a2 = G (1 - G), a3 = G^2 */
                    const float G = v->opG;
                    gd_svf h;
                    h.k = 2.0f; h.a1 = (1.0f - G) * (1.0f - G); h.a2 = G * (1.0f - G); h.a3 = G * G;
                    svf_run(&h, &v->lad.s[2 * j], &v->lad.s[2 * j + 1], y, n, ftype);
                }
                else pole2_run(v->opG, &v->lad.s[2 * j], y, n);
            }
        }
        v->fmOut = y[n - 1];
        i += n;
    }
    v->fenv = fenv;
}

/* Rest der ersetzten Note dazumischen (gd_voice.tail) */
__attribute__((noinline)) GD_COLD GD_HOT static void tail_mix(gd_voice *v, float gl, float gr, float *pl, float *pr, int c)
{
    float d = v->tail;
    int i;
    GD_COMPACT for (i = 0; i < c; ++i) { pl[i] += d * gl; pr[i] += d * gr; d *= 0.98f; }
    v->tail = gd_absf(d) < 1e-4f ? 0.0f : d;
}

/* Kurzer Rechenweg fuer Drums (P->lean): alles ausser LFO auf Pegel/Pan.
   x[]: Stimme mono nach Huellkurve und Anschlag, vor Pegel/Pan */
GD_HOT static void drum_lean(gd_engine *e, const gd_part *P, int part, gd_voice *v, const lfo_blk *L, float *x, int c)
{
    const float dt = 1.0f / e->sr, vel = v->vel, k = part == 4 && v->t < P->mixN ? P->clapCoef : P->ampCoef;
    GD_SCRATCH float tp[GD_BLK];
    float a = v->amp;
    vmod M;
    int i = 0, perS = 0;
    const int cut = P->fxd < 0 && gd_roundi(P->p[PF_MODDEST]) == 1;
    if (part != 4 || cut) {   /* CLAP hat keine Tonhoehe */
        float t;
        vmod_setup(&M, P, v, L, 0, 1, c, P->fxd >= 0 ? 4 : cut, 0.0f, 0.0f, 0.0f, 0.0f);   /* 4: LFO wirkt auf einen Effekt, nicht auf die Stimme */
        t = M.pmul;
        perS = M.psPitch;
        if (perS) tp_noise(&M, v, cut ? 0.0f : (P->md - 0.5f) * 96.0f, (P->p[PF_PMDEPTH] - 0.5f) * 96.0f, tp, c);
        else GD_COMPACT for (i = 0; i < c; ++i) { tp[i] = t; t += M.dPmul; }
    }
    drum_src(P, v, part, tp, perS, x, c, dt);
    v->t += dt * (float)c;
    if (!P->fopen) filt_block(e, P, v, 0, cut ? M.modA : 0.0f, cut ? M.dMod : 0.0f, cut && M.noiseEr ? (P->md - 0.5f) * 2.0f : 0.0f, x, c);
    i = 0;
    if (v->stage == 0) GD_COMPACT for (; i < c; ++i) {
        a += dt * 500.0f;
        if (a >= 1.0f) { a = 1.0f; v->stage = 1; x[i] *= vel; ++i; break; }
        x[i] *= a * vel;
    }
    a *= vel;
    GD_COMPACT for (; i < c; ++i) { a *= k; x[i] *= a; }
    v->amp = a / vel;
    if (v->stage && a * gd_maxf(P->gl, P->gr) < 0.0007f) v->active = 0;   /* unter -60 dB am Ausgang */
    if (P->p[PF_LOWBOOST] > 0.001f) {
        const float la = P->lbA, lg = P->lbG;
        float p = v->lbLp, p2 = v->lbLp2;
        GD_COMPACT for (i = 0; i < c; ++i) {
            p += la * (x[i] - p);
            p2 += la * (p - p2);
            x[i] = 1.6f * tanh_t((x[i] + lg * p2) * 0.625f);
        }
        v->lbLp = p; v->lbLp2 = p2;
    }
    if (P->p[PF_OVERDRIVE] > 0.001f) {   /* wie im vollen Weg (render_voice_block) */
        const float od = gd_minf(P->p[PF_OVERDRIVE], 1.0f), odD = 1.0f + od * 14.0f, odG = 0.45f + 0.55f / odD;
        const float mix = P->p[PF_MUFFLER] > 0.5f ? gd_minf(1.0f, od * 1.5f) : 0.0f, ma = P->mufA;
        const int two = P->mufTwo > 0.5f;
        float p = v->mufLp, p2 = v->mufLp2;
        GD_COMPACT for (i = 0; i < c; ++i) {
            const float s = tanh_t(x[i] * odD) * odG;
            p += ma * (s - p);
            p2 += ma * (p - p2);
            x[i] = s + mix * ((two ? p2 : p) - s);
        }
        v->mufLp = p; v->mufLp2 = p2;
    }
    v->last = x[c - 1];
    if (v->tail != 0.0f) tail_mix(v, 1.0f, 0.0f, x, x, c);
    if (v->kf > 0.0f) {   /* Ueberlastschutz: ~5 ms Ausblenden */
        float f = v->kf;
        GD_COMPACT for (i = 0; i < c; ++i) { x[i] *= f; f *= GD_KF_FADE; }
        v->kf = f;
        if (f < 0.001f) v->active = 0;
    }
}

/* ein Oszillator (Welle wie ea_osc) ueber einen Block, addiert auf x. Eigene Schleife je Welle und kein Aufruf je
   Sample: auf dem Geraet liegt diese Funktion im RAM, jeder Aufruf in den Flash waere teuer */
__attribute__((noinline)) GD_HOT static void osc_run(int w, float *pp, const float *d, float r, float g, float *x, int c, float pw, float dpw)
{
    float ph = *pp;
    int i;
    if (g <= 0.0f) GD_COMPACT for (i = 0; i < c; ++i) { ph += d[i] * r; if (ph >= 1.0f) ph -= (float)(int)ph; }
    else if (w == 0) for (i = 0; i < c; ++i) {
        const float inc = d[i] * r, dt = inc < 0.4f ? inc : 0.4f;
        float y;
        ph += inc; if (ph >= 1.0f) ph -= (float)(int)ph;
        y = 2.0f * ph - 1.0f;
        if (ph < dt) { const float t = ph / dt; y -= t + t - t * t - 1.0f; }
        else if (ph > 1.0f - dt) { const float t = (ph - 1.0f) / dt; y -= t * t + t + t + 1.0f; }
        x[i] += g * y;
    }
    else if (w == 1) {
    const float lo = gd_minf(0.5f, gd_maxf(0.05f, 1.5f * d[0] * r));   /* hohe Toene: Puls nicht schmaler als seine gerundeten Flanken */
    pw = gd_clampf(pw, lo, 1.0f - lo);
    for (i = 0; i < c; ++i) {
        const float inc = d[i] * r, dt = inc < 0.4f ? inc : 0.4f;
        float y = 1.0f, h, b = pw;
        ph += inc; if (ph >= 1.0f) ph -= (float)(int)ph;
        h = ph;                                   /* Phase im oberen bzw. unteren Teil (Breite b): beide Flanken gleich behandelt */
        if (ph >= pw) { y = -1.0f; h = ph - pw; b = 1.0f - pw; }
        if (h < dt) { const float t = h / dt; y += y * (t + t - t * t - 1.0f); }
        else if (h > b - dt) { const float t = (h - b) / dt; y -= y * (t * t + t + t + 1.0f); }
        x[i] += g * (y - (pw + pw - 1.0f));       /* ohne Gleichanteil */
        pw += dpw;
    }
    }
    else GD_COMPACT for (i = 0; i < c; ++i) { ph += d[i] * r; if (ph >= 1.0f) ph -= (float)(int)ph; x[i] += g * (ph < 0.25f ? 4.0f * ph : (ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f)); }
    *pp = ph;
}

/* OSC MOD RING, SYNC, FM: beide Oszillatoren haengen zusammen (seltener benutzt, daher auf Groesse uebersetzt) */
__attribute__((noinline)) GD_COLD GD_HOT static void osc_modes(gd_voice *v, int omode, int w1, int w2, const float *d, float r2, float bal,
                                                            float ga, float gb, float *x, int c, float pw)
{
    int i, k;
    for (k = -1; k < v->nx; ++k) {
        float *const ps1 = k < 0 ? &v->ph1 : &v->xph1[k], *const ps2 = k < 0 ? &v->ph2 : &v->xph2[k], *const po = k < 0 ? &v->o2 : &v->xo2[k];
        const float r = k < 0 ? 1.0f : v->xr[k];
        float p1 = *ps1, p2 = *ps2, o2 = *po;
        for (i = 0; i < c; ++i) {
            const float d2 = d[i] * r * r2;
            float d1 = d[i] * r, o1;
            int wrap;
            if (omode == 3) d1 *= gd_exp2(o2 * bal * 3.0f);
            p1 += d1;
            wrap = p1 >= 1.0f;
            if (wrap) p1 -= gd_floorf(p1);
            if (omode == 2 && wrap) p2 = 0.0f;
            else { p2 += d2; if (p2 >= 1.0f) p2 -= gd_floorf(p2); }
            o1 = ea_osc(w1, p1, d1, pw);
            o2 = ea_osc(w2, p2, d2, pw);
            if (omode == 1) x[i] += 0.8f * (ga * o1) * (gb * o2);
            else if (omode == 3) x[i] += 0.5f * o1;
            else x[i] += 0.45f * (ga * o1 + gb * o2);   /* 2: SYNC */
        }
        *ps1 = p1; *ps2 = p2; *po = o2;
    }
}

/* Oszillatoren von BS/LD fuer einen Block. semi[]: Halbtoene aus LFO/PMOD. Weitere Akkordnoten (v->nx) laufen mit dem
   Frequenzverhaeltnis xr[] zur ersten Note mit und werden aufsummiert */
GD_HOT static void kbd_osc(gd_part *P, gd_voice *v, const float *semi, float *x, int c, float dt)
{
    const float *q = P->p;
    const int w1 = gd_clampi(gd_roundi(q[PF_OSC1]), 0, 2), w2 = gd_clampi(gd_roundi(q[PF_OSC2]), 0, 2);
    const int omode = gd_clampi(gd_roundi(q[PF_OSCMOD]), 0, 3);
    const float bal = gd_clampf(q[PF_OSCBAL], 0.0f, 1.0f);
    const float ga = gd_minf(1.0f, 2.0f * (1.0f - bal)), gb = gd_minf(1.0f, 2.0f * bal);
    const float tgt = (float)v->note, r2 = P->osc2Ratio;
    GD_SCRATCH float d[GD_BLK];
    float last = -1e9f, f = 0.0f;
    int i, k;
    GD_COMPACT for (i = 0; i < c; ++i) {   /* Phasenschritt der ersten Note */
        if (P->glideRate > 0.0f) {
            const float df = tgt - v->semis;
            v->semis = df > P->glideRate ? v->semis + P->glideRate : (df < -P->glideRate ? v->semis - P->glideRate : tgt);
        } else if (P->glideCoef < 1.0f) v->semis += (tgt - v->semis) * P->glideCoef;
        else v->semis = tgt;
        if ((i & 3) == 0 && v->semis + semi[i] != last) {   /* exp2 nur bei Tonhoehenaenderung, hoechstens alle 4 Samples */
            last = v->semis + semi[i];
            f = 440.0f * gd_exp2((last - 69.0f) * (1.0f / 12.0f)) * dt;
        }
        d[i] = f;
        x[i] = 0.0f;
    }
    const float pw = P->mixT, dpw = (P->mixN - pw) / (float)c;
    if (omode == 0) {   /* Normalfall: jeder Oszillator eine enge Schleife; stumme (OSC BAL am Anschlag) laufen nur weiter */
        for (k = -1; k < v->nx; ++k) {
            const float r = k < 0 ? 1.0f : v->xr[k];
            osc_run(w1, k < 0 ? &v->ph1 : &v->xph1[k], d, r, 0.45f * ga, x, c, pw, dpw);
            osc_run(w2, k < 0 ? &v->ph2 : &v->xph2[k], d, r * r2, 0.45f * gb, x, c, pw, dpw);
        }
    } else osc_modes(v, omode, w1, w2, d, r2, bal, ga, gb, x, c, P->mixN);
    if (v->nx > 3) {   /* grosse Akkorde nicht lauter (und nicht verzerrter) als vier Noten */
        const float g = gd_sqrt(4.0f / (float)(v->nx + 1));
        GD_COMPACT for (i = 0; i < c; ++i) x[i] *= g;
    }
}

GD_HOT static void render_voice_block(gd_engine *e, gd_part *P, int part, gd_voice *v, const lfo_blk *L, float *pl, float *pr, int c)
{
    const float *q = P->p;
    const int kbd = gd_is_kbd(part);
    const float sr = e->sr, dt = 1.0f / sr;
    const int er = part <= 8;
    const float depth = (P->md - 0.5f) * 2.0f;
    const int mdest = part == GD_AUDIOIN ? gd_clampi(gd_roundi(q[PF_MODDEST]), 0, 2) + 1 : gd_clampi(gd_roundi(q[PF_MODDEST]), 0, GD_MDEST_N - 1);
    const int modOn = gd_absf(depth) > 0.001f && mdest < 4;   /* Ziel 4..9: Effektparameter (gd_engine_render_voices) */
    const int dest = modOn ? mdest : -1;
    const float pd = (q[PF_PMDEPTH] - 0.5f) * 2.0f;
    const float pscale = er ? 48.0f : 12.0f;
    const int ampEg = q[PF_AMPEG] > 0.5f || part <= 8;
    const float ampK = part == 4 && v->t < P->mixN ? P->clapCoef : P->ampCoef;
    const float lb = gd_clampf(q[PF_LOWBOOST], 0.0f, 1.0f);
    const int dist = kbd && q[PF_DIST] > 0.5f;
    const float od = gd_minf(q[PF_OVERDRIVE], 1.0f);
    const float odD = 1.0f + od * 14.0f, odG = 0.45f + 0.55f / odD, mufMix = gd_minf(1.0f, od * 1.5f);
    const int muffler = q[PF_MUFFLER] > 0.5f;
    const float gain = gd_maxf(0.0f, q[PF_LEVEL]) * 0.5f * 1.41421356f * e->g[GP_LEVELMAX];
    const float pan0 = q[PF_PAN] + (P->l2->dest == 3 ? 0.5f * P->l2->b : 0.0f);
    /* beim Vorrechnen (Kit) kommt die Stimme ohne Level/Pan nach pl */
    const float gL0 = e->baking ? 1.0f : P->gl;
    const float gR0 = e->baking ? 0.0f : P->gr;
    /* Ende einer Stimme: unter -60 dB am Ausgang (vorher -66 dB nur der Huellkurve, unabhaengig von der Anschlagstaerke) */
    const float endAmp = 0.001f / gd_maxf(v->vel * gain, 0.05f);
    int i, ended = 0, over = 0;
    float last = 0.0f;
    GD_SCRATCH float x[GD_BLK], mb[GD_BLK], tp[GD_BLK];
    /* Modulation im Block-Takt (vmod_setup), dazwischen linear; Rauschen bleibt je Sample */
    vmod M;
    vmod_setup(&M, P, v, L, kbd, er, c, mdest, gain, pan0, gL0, gR0);
    {
    const int noiseEr = M.noiseEr, psPitch = M.psPitch;
    const float dgL = M.dgL, dgR = M.dgR;
    float gL = M.gL, gR = M.gR;

    /* Stufe 1: Klangquelle fuer den ganzen Block nach x[] (je Art eine eigene enge Schleife statt Abfragen je Sample);
       mb[] LFO-Wert je Sample (nur wenn der LFO ein Klangziel hat), tp[] Tonhoehenfaktor der Drums */
    if (dest >= 0) {
        float m = M.modA;
        if (noiseEr) { GD_COMPACT for (i = 0; i < c; ++i) mb[i] = gd_rnd(&v->rng) * depth; }
        else GD_COMPACT for (i = 0; i < c; ++i) { mb[i] = m; m += M.dMod; }
    }
    if (kbd) {   /* BS/LD: Halbtoene bleiben in tp */
        float pm = M.pmA;
        GD_COMPACT for (i = 0; i < c; ++i) { tp[i] = (M.pm5 ? gd_rnd(&v->rng) * pd * pscale : pm) + M.tq; pm += M.dPm; }
    } else if (psPitch) {
        tp_noise(&M, v, dest == 0 ? depth * pscale : 0.0f, pd * pscale, tp, c);
    } else {
        float t = M.pmul;
        GD_COMPACT for (i = 0; i < c; ++i) { tp[i] = t; t += M.dPmul; }
    }
    if (kbd) kbd_osc(P, v, tp, x, c, dt);
#if GD_OLD_PARTS
    else if (part > 8) {
        const synth_def *def = sdef(part);
        if (def->kind == S_PAD) {
            const float base = def->f0 * P->pitchRatio * dt;
            float p1 = v->ph1, p2 = v->ph2;
            for (i = 0; i < c; ++i) {
                const float d1 = base * tp[i];
                p1 += d1; if (p1 >= 1.0f) p1 -= gd_floorf(p1);
                p2 += d1 * 1.006f; if (p2 >= 1.0f) p2 -= gd_floorf(p2);
                x[i] = 0.4f * (2.0f * p1 - 1.0f - poly_blep(p1, d1)) + 0.4f * (2.0f * p2 - 1.0f - poly_blep(p2, d1 * 1.006f));
            }
            v->ph1 = p1; v->ph2 = p2;
        } else drum_src(P, v, part, tp, 0, x, c, dt);
        for (i = 0; i < c; ++i) {
            v->nat *= P->natCoef;
            x[i] *= v->nat;
            if (v->nat < endAmp) { c = i + 1; over = 1; }
        }
    }
#endif
    else drum_src(P, v, part, tp, psPitch, x, c, dt);
    v->t += dt * (float)c;

    if (!P->fopen) filt_block(e, P, v, kbd, dest == 1 ? M.modA : 0.0f, dest == 1 ? M.dMod : 0.0f, dest == 1 && noiseEr ? depth : 0.0f, x, c);

    /* Stufe 2: Huellkurve, Verzerrung, Ausgang */
    for (i = 0; i < c; ++i) {
        const float mod = dest > 1 ? mb[i] : 0.0f;
        float s = x[i], pre;
        if (ampEg || kbd) {
            if (v->stage == 0) {
                v->amp += dt * 500.0f;
                if (v->amp >= 1.0f) { v->amp = 1.0f; v->stage = 1; }
            } else if (v->stage == 1) {
                if (ampEg) { v->amp *= ampK; if (v->amp < endAmp) ended = 1; }
            } else {
                v->amp *= e->relCoef;
                if (v->amp < endAmp) ended = 1;
            }
        }
        pre = s * v->amp * v->vel;
        if (dest == 2) pre *= gd_maxf(0.0f, 1.0f + 0.5f * mod);
        if (lb > 0.001f) {
            v->lbLp += P->lbA * (pre - v->lbLp);
            v->lbLp2 += P->lbA * (v->lbLp - v->lbLp2);
            pre = 1.6f * tanh_t((pre + P->lbG * v->lbLp2) * 0.625f);
        }
        if (dist) pre = tanh_t(5.0f * pre) * 0.5f;
        if (od > 0.001f) {
            pre = tanh_t(pre * odD) * odG;
            if (muffler) {
                float m;
                v->mufLp += P->mufA * (pre - v->mufLp);
                m = v->mufLp;
                if (P->mufTwo > 0.5f) { v->mufLp2 += P->mufA * (m - v->mufLp2); m = v->mufLp2; }
                pre += mufMix * (m - pre);
            }
        }
        last = pre;
        if (v->kf > 0.0f) { pre *= v->kf; v->kf *= GD_KF_FADE; if (v->kf < 0.001f) ended = 1; }   /* ~5 ms Ausblenden */
        if (dest == 3 && noiseEr) {
            const float pn = gd_clampf(pan0 + mod * 0.5f, 0.0f, 1.0f);
            pl[i] += pre * gain * sin01_n(pn * 0.25f + 0.25f);   /* selten: PAN als Rauschen */
            pr[i] += pre * gain * sin01_n(pn * 0.25f);
        } else {
            pl[i] += pre * gL;
            pr[i] += pre * gR;
            gL += dgL; gR += dgR;
        }
        if (ended) break;
    }
    v->last = last;
    if (ended || over) v->active = 0;
    }
}

/* GATE: Stimmen, deren letzter Anschlag laenger als t her ist, in ~5 ms schliessen. t < 0: Noise-Gate, schliesst, sobald der
   Kanal 25 ms lang leiser als -t ist (so lange, damit tiefe Toene nicht im Nulldurchgang abreissen); der naechste Anschlag oeffnet */
__attribute__((noinline)) GD_COLD static void gate_cut(gd_part *P, float t, int nv, int c)
{
    int k;
    if (t < 0.0f) {
        P->quietN = (uint16_t)(P->meter > -t ? 0 : gd_clampi(P->quietN + c, 0, 60000));
        if (P->quietN < 1100) return;
        t = 0.025f;
    }
    for (k = 0; k < nv; ++k) if (P->v[k].active && P->v[k].kf <= 0.0f && P->v[k].t >= t) P->v[k].kf = 1.0f;
}

/* Ueberlastschutz: statt eines Aussetzers (Stille, Knacksen) werden die unauffaelligsten Stimmen in ~5 ms ausgeblendet.
   Stufe 1: ausklingende Keyboard-Stimmen (losgelassene Taste). Stufe 2: zusaetzlich je Keyboard-Part nur die zwei
   juengsten gehaltenen Stimmen und leise Drum-Fahnen (unter -20 dB). Bass und Lead verlieren nie ihre neueste Note. */
__attribute__((noinline)) GD_COLD GD_HOT static void shed_part(gd_engine *e, gd_part *P, int part, int nv)
{
    int k;
    if (nv > 1) {
        for (k = 0; k < nv; ++k) {
            gd_voice *v = &P->v[k];
            if (v->active && v->kf <= 0.0f && (v->stage == 2 || (!v->held && v->amp < 0.1f))) v->kf = 1.0f;
        }
        if (e->shed >= 2) {
            int j;
            for (k = 0; k < nv; ++k) {
                gd_voice *v = &P->v[k];
                int newer = 0;
                if (!v->active || v->kf > 0.0f) continue;
                for (j = 0; j < nv; ++j)
                    if (j != k && P->v[j].active && P->v[j].kf <= 0.0f && P->v[j].age > v->age) ++newer;
                if (newer >= 2) v->kf = 1.0f;
            }
        }
    } else if (e->shed >= 2 && part <= 12) {
        gd_voice *v = &P->v[0];
        const float lvl = GD_KIT && v->smp ? 0.0f : (part > 8 ? v->nat : v->amp);
        if (v->active && v->kf <= 0.0f && v->t > (GD_KIT && v->smp ? 0.3f : 0.05f) && lvl < 0.1f) v->kf = 1.0f;
    }
}

/* Teil 1: alle Stimmen eines Blocks (max. GD_BLK Samples) auf die vier Busse (trocken, FX1-3) mischen */
#if defined(GD_FM1OPEN) && GD_FM1OPEN
uint32_t gd_audio_now(void);
uint32_t gd_audio_since(uint32_t start);
#endif
/* Notstufe des Ueberlastschutzes (shed 3, weniger als 4,4 ms Vorrat): klingen viele Drums zugleich und keine ist schon
   leise, die leiseste (unter -10 dB, aelter als 50 ms) ausblenden - immer nur eine zur Zeit */
__attribute__((noinline)) GD_COLD GD_HOT static void shed_quietest(gd_engine *e)
{
    gd_voice *q = 0;
    float ql = 1e9f;
    int p;
    GD_COMPACT for (p = 0; p <= 8; ++p) {
        gd_voice *v = &e->parts[p].v[0];
        const float l = v->amp * v->vel * e->parts[p].gm;
        if (!v->active) continue;
        if (v->kf > 0.0f) return;
        if (!(GD_KIT && v->smp) && v->t > 0.05f && v->amp < 0.3f && l < ql) { q = v; ql = l; }
    }
    if (q) q->kf = 1.0f;
}

#if defined(GD_MESS) && GD_MESS
#define MESS_ON const uint32_t mt0 = gd_audio_now()
#define MESS_OFF(w) do { e->mt[w] += gd_audio_since(mt0); ++e->mn[w]; } while (0)
#else
#define MESS_ON (void)0
#define MESS_OFF(w) (void)0
#endif
/* Hinter allen Verzerrern einer Drum (LOW BOOST, OVERDRIVE, TUBE): Tiefpass, der der Tonhoehe folgt. Tiefe Toene werden
   dort zum Rechteck, dessen Flanken ein kleiner Lautsprecher als Knacksen wiedergibt. Der helle Anschlag (hohe Tonhoehe)
   und Toene ueber ~200 Hz bleiben, wie sie sind; ohne Verzerrung ist der Filter aus */
__attribute__((noinline)) GD_COLD GD_HOT static void soft_edges(gd_part *P, float *s, float *x, int c)
{
    const float f = P->v[0].o2, m = gd_minf(1.0f, 2.0f * (P->p[PF_LOWBOOST] + P->p[PF_OVERDRIVE] + P->p[PF_TUBE]));
    const float a = GD_TWO_PI * 5.0f * f * (1.0f + f * f * 135000.0f);   /* 1/(120 Hz / 44100)^2 */
    float p = s[0], p2 = s[1];
    int i;
    if (f <= 0.0f || a >= 1.0f || m <= 0.0f) p = p2 = x[c - 1];
    else GD_COMPACT for (i = 0; i < c; ++i) {
        p += a * (x[i] - p);
        p2 += a * (p - p2);
        x[i] += m * (p2 - x[i]);
    }
    s[0] = p; s[1] = p2;
}

/* Soundgoodizer, negativer Akzent: jede gesetzte Bassdrum senkt fuer einen Step die anderen Kanaele ab (erste Haelfte voll,
   zweite Haelfte weich zurueck, Anfang in ~3 ms, knackfrei). duck_step: Absenkung in Oktaven (6 dB) am Blockende;
   duck_run: ein Kanal, a/b Absenkung am Blockanfang/-ende, schon mit dem Wert des Kanals (PF_DUCK) malgenommen */
GD_COLD static float duck_step(gd_engine *e, int c)
{
    const float n = 15.0f * e->sr / e->bpm;
    float t = 0.0f;
    e->duckT -= (float)c;
    if (e->duckT > 0.0f && e->good.on) t = (24.0f / 6.0206f) * e->good.amt * gd_minf(1.0f, 2.0f * e->duckT / n);
    if (t > e->duckD) t = e->duckD + 0.3f * (t - e->duckD);
    return t;
}
__attribute__((noinline)) GD_COLD GD_HOT static void duck_run(float *x, float a, float b, int c)
{
    float g = gd_exp2(-a);
    const float d = (gd_exp2(-b) - g) / (float)c;
    int i;
    for (i = 0; i < c; ++i) { x[i] *= g; g += d; }
}

/* LFO 2 auf AMP: Faktor 1 + 0,5 v wie LFO 1, als Absenkung in Oktaven fuer duck_run */
__attribute__((noinline)) GD_COLD static float l2_amp(float v) { return -gd_log2(1.0f + 0.5f * v); }

__attribute__((noinline)) GD_COLD static void l2_mix(const float *x, float *y, float a, float b, int c)
{
    const float d = (b - a) / (float)c;
    int i;
    for (i = 0; i < c; ++i) { y[i] += x[i] * a; a += d; }
}

GD_HOT void gd_engine_render_voices(gd_engine *e, gd_bus *bus, int c)
{
    const float binc = e->bpm / (60.0f * e->sr);
    const float mfall = c > 16 ? 0.7225f : 0.85f;   /* Pegelanzeige faellt unabhaengig von der Blocklaenge */
    int part, k, i;
    const float dkA = e->duckD, dkB = e->duckT > 0.0f || dkA > 0.0f ? duck_step(e, c) : 0.0f;
    const int duck = dkA + dkB > 0.0f;
    e->duckD = dkB;
#if defined(GD_FM1OPEN) && GD_FM1OPEN
    uint32_t pt = gd_audio_now();
#endif
    lfo_blk L;
    float fxAcc[7] = { 0, 0, 0, 0, 0, 0, 0 };   /* [6]: PULSBREITE, gilt je Kanal (unten) und wird hier nur abgelegt */
    int fxCnt[7] = { 0, 0, 0, 0, 0, 0, 0 };
    if (c > GD_BLK) c = GD_BLK;
    bus->c = c;
    GD_ZERO(&bus->b[0][0][0], 8 * GD_BLK);
    if (e->shed > 2) shed_quietest(e);
    for (part = 0; part < GD_PARTS; ++part) {
        gd_part *P;
#if defined(GD_FM1OPEN) && GD_FM1OPEN
        {   /* Messung je Klanggruppe (Anzeige beim Spielen): Zeit seit dem letzten Punkt gehoert zum vorigen Kanal */
            const uint32_t t = gd_audio_since(pt);
            if (part) e->prof[part <= GD_KBD1 ? 0 : 1] += t;
            pt = gd_audio_now();
        }
#endif
        const int nv = e->parts[part].nv;
        int any = 0, b, fxd;
        GD_SCRATCH float pl[GD_BLK], pr[GD_BLK];
        if (part == GD_ACCENT) continue;
        P = &e->parts[part];
        if (P->md != P->mdT) {
            P->md += 0.12f * (P->mdT - P->md);
            if (gd_absf(P->mdT - P->md) < 0.002f) { P->md = P->mdT; part_update(e, part); }
        }
        /* LFO auf einen Effektparameter: laeuft auch ohne klingende Stimme weiter */
        if (P->l2->dest >= 0) l2_run(e, P, binc, c, fxAcc, fxCnt);
        fxd = P->fxd;
        GD_COMPACT for (k = 0; k < nv; ++k) if (P->v[k].active) { any = 1; break; }
        if (fxd >= 0) fx_part_mod(e, P, any ? P->need & 2 : 0, binc, c, &L, fxAcc, fxCnt);
        if (gd_is_kbd(part)) {
            const float m = (fxd == 6 ? P->fxVal : 0.0f) + (P->l2->dest == GD_MDEST_PW ? P->l2->b : 0.0f);
            const float w = gd_clampf(P->p[PF_PW] + 0.45f * m, 0.05f, 0.95f);
            P->mixT = P->mixN > 0.0f ? P->mixN : w;
            P->mixN = w;
        }
        if (!any && !P->rolling) {
            P->meter *= mfall;
            if (P->sweep > 1e-6f && P->p[PF_ACCSWEEP] > 0.0f) GD_COMPACT for (i = 0; i < c; ++i) P->sweep *= P->sweepCoef;
            continue;
        }
        if (P->rolling && roll_type(P) > 0 && (P->rollCnt -= (float)c) <= 0.0f) {
            const int rt = roll_type(P), n = P->rollIdx + 1;
            float vel = P->rollVel;
            if (rt == 8) { vel = P->rollVel0; GD_COMPACT for (i = 0; i < n; ++i) vel *= 0.65f; }
            else if (rt == 9) vel = P->rollVel0 * 0.55f;
            if (vel < 0.06f || (rt == 9 && n > 1)) P->rolling = 0;
            else {
                e->rollTrig = 1;
                gd_engine_note_on(e, part, P->rollNote, gd_roundi(vel * 127.0f) < 1 ? 1 : gd_roundi(vel * 127.0f));
                e->rollTrig = 0;
                P->rollIdx = n;
                P->rollCnt += roll_interval_n(e, rt, n);   /* Rest behalten: der Roll bleibt im Takt */
                if (rt == 9) P->rolling = 0;
            }
        }
        if (e->shed > 0) shed_part(e, P, part, nv);
        if (e->cutT != 0.0f) gate_cut(P, e->cutT, nv, c);
        if (fxd < 0) lfo_run(e, P, e->beatPos, binc, c, &L, P->need);
        if (c != GD_BLK) { P->menvC = gd_powx(P->menvCoef, (float)c); P->pmC = gd_powx(P->pmCoef, (float)c); }
        b = P->p[PF_FXSEND] > 0.5f ? 1 + gd_clampi(gd_roundi(P->p[PF_FXSEL]), 0, 2) : 0;
        if (P->lean && any && !(GD_KIT && P->v[0].smp) && P->v[0].active) {
            float gl = P->gl, gr = P->gr, pk = 0.0f, gm0 = P->gm;
            float *const bl = bus->b[b][0], *const br = bus->b[b][1];
            MESS_ON;
            drum_lean(e, P, part, &P->v[0], &L, pl, c);
            if (P->l2->dest == 2) duck_run(pl, l2_amp(P->l2->a), l2_amp(P->l2->b), c);
            if (P->p[PF_TUBE] > 0.001f) {   /* Roehre einmal mono vor dem Panorama */
                const tube_k tk = P->tk;
                const float drv = P->p[PF_TUBE], gm = P->gm;
                float xl = P->xl, yl = P->yl;
                GD_COMPACT for (i = 0; i < c; ++i) pl[i] = tube_stage(&xl, pl[i] * gm, drv, &tk, &yl);
                P->xl = P->xr = xl; P->yl = P->yr = yl;
                gl = P->panL; gr = P->panR; gm0 = 1.0f;
            }
            if (part <= 3) soft_edges(P, P->se, pl, c);
            if (duck && part && P->p[PF_DUCK] > 0.0f) duck_run(pl, dkA * P->p[PF_DUCK], dkB * P->p[PF_DUCK], c);
            MESS_OFF(0);
            if (P->l2->dest == 3) {   /* LFO 2 auf PAN: im Block ueberblenden */
                l2_mix(pl, bl, gm0 * P->l2->pLA, gl, c);
                l2_mix(pl, br, gm0 * P->l2->pRA, gr, c);
            } else
            GD_COMPACT for (i = 0; i < c; ++i) { const float s = pl[i]; bl[i] += s * gl; br[i] += s * gr; }
            GD_COMPACT for (i = 0; i < c; i += 4) if (gd_absf(pl[i]) > pk) pk = gd_absf(pl[i]);   /* Anzeige: jedes vierte Sample */
            P->meter = gd_maxf(P->meter * mfall, pk * gd_maxf(gl, gr));
            if (P->sweep > 1e-6f && P->p[PF_ACCSWEEP] > 0.0f) GD_COMPACT for (i = 0; i < c; ++i) P->sweep *= P->sweepCoef;
            continue;
        }
        GD_ZERO(pl, c); GD_ZERO(pr, c);
        GD_COMPACT for (k = 0; k < nv; ++k) if (P->v[k].active) {
            const int way = GD_KIT && P->v[k].smp ? 2 : 1;
            MESS_ON;
            if (way == 2) play_sample(P, &P->v[k], &L, pl, pr, c);
            else render_voice_block(e, P, part, &P->v[k], &L, pl, pr, c);
            if (part < GD_KBD1) MESS_OFF(way);
            if (P->v[k].tail != 0.0f) tail_mix(&P->v[k], P->gl, P->gr, pl, pr, c);
        }
        if (P->l2->dest == 2) { const float a = l2_amp(P->l2->a), b2 = l2_amp(P->l2->b); duck_run(pl, a, b2, c); duck_run(pr, a, b2, c); }
        if (P->sweep > 1e-6f && P->p[PF_ACCSWEEP] > 0.0f) GD_COMPACT for (i = 0; i < c; ++i) P->sweep *= P->sweepCoef;
        if (P->p[PF_TUBE] > 0.001f) {
            const tube_k tk = P->tk;
            const float drv = P->p[PF_TUBE];
            float xl = P->xl, yl = P->yl;
            GD_COMPACT for (i = 0; i < c; ++i) pl[i] = tube_stage(&xl, pl[i], drv, &tk, &yl);
            P->xl = xl; P->yl = yl;
            xl = P->xr; yl = P->yr;
            GD_COMPACT for (i = 0; i < c; ++i) pr[i] = tube_stage(&xl, pr[i], drv, &tk, &yl);
            P->xr = xl; P->yr = yl;
        }
        if (part <= 3) { soft_edges(P, P->se, pl, c); soft_edges(P, P->se + 2, pr, c); }
        if (duck && part && P->p[PF_DUCK] > 0.0f) {
            const float a = dkA * P->p[PF_DUCK], b2 = dkB * P->p[PF_DUCK];
            duck_run(pl, a, b2, c); duck_run(pr, a, b2, c);
        }
        {
            float pk = P->meter * mfall;
            for (i = 0; i < c; ++i) { bus->b[b][0][i] += pl[i]; bus->b[b][1][i] += pr[i]; }
            GD_COMPACT for (i = 0; i < c; i += 4) {   /* Mixer-Anzeige: jedes vierte Sample genuegt */
                const float al = gd_absf(pl[i]), ar = gd_absf(pr[i]);
                if (al > pk) pk = al;
                if (ar > pk) pk = ar;
            }
            P->meter = pk;
        }
    }
#if defined(GD_FM1OPEN) && GD_FM1OPEN
    e->prof[2] += gd_audio_since(pt);
#endif
    GD_COMPACT for (k = 0; k < 6; ++k) e->fxMod[k] = fxCnt[k] ? fxAcc[k] / (float)fxCnt[k] : 0.0f;
    e->beatPos += binc * (float)c;
}

/* Teil 2: FX-Kette, Soundgoodizer, Master-Tube und Master-Lautstaerke; addiert auf l/r.
   Kann auf dem FM-1 auf dem zweiten Kern laufen (Pipeline: Kern 0 rechnet den naechsten Block). */
void gd_engine_render_master(gd_engine *e, const gd_bus *bus, float *l, float *r)
{
    const float master = e->g[GP_TUBEMASTER];
    const float mgTarget = gd_master_gain(e->g[GP_MASTERVOL]);
    const int chain = gd_clampi(gd_roundi(e->g[GP_FXCHAIN]), 0, 3);
    const tube_k mtk = tube_coef(master);
    const int mono = gd_clampi(gd_roundi(e->g[GP_MONO]), 0, 3);
    float pkL = 0.0f, pkR = 0.0f;
    int i, k, inZero = 1;
    for (k = 0; k < 4 && inZero; ++k)
        for (i = 0; i < bus->c; ++i)
            if (bus->b[k][0][i] != 0.0f || bus->b[k][1][i] != 0.0f) { inZero = 0; break; }
    /* Stille: kein Eingang und der Ausgang war laenger als die laengste Delay-Zeile stumm -> FX, Soundgoodizer
       und Tube ueberspringen (Ergebnis waere < -100 dB). Spart im Leerlauf fast die ganze Rechenzeit. */
    if (inZero && e->quiet >= GD_QUIET_SKIP) {
        for (i = 0; i < bus->c; ++i) e->mGain += 0.002f * (mgTarget - e->mGain);
        return;
    }
    fx_mod_apply(e, bus->c);
    for (i = 0; i < bus->c; ++i) {
        float mixL = bus->b[0][0][i], mixR = bus->b[0][1][i], oL, oR;
        float fxL[3], fxR[3];
        for (k = 0; k < 3; ++k) { fxL[k] = bus->b[k + 1][0][i]; fxR[k] = bus->b[k + 1][1][i]; }
        fx_process(&e->fx[0], e->sr, e->bpm, fxL[0], fxR[0], &oL, &oR);
        if (chain == 1 || chain == 3) { fxL[1] += oL; fxR[1] += oR; } else { mixL += oL; mixR += oR; }
        fx_process(&e->fx[1], e->sr, e->bpm, fxL[1], fxR[1], &oL, &oR);
        if (chain == 2 || chain == 3) { fxL[2] += oL; fxR[2] += oR; } else { mixL += oL; mixR += oR; }
        fx_process(&e->fx[2], e->sr, e->bpm, fxL[2], fxR[2], &oL, &oR);
        mixL += oL;
        mixR += oR;
        good_process(&e->good, &mixL, &mixR);
        if (master > 0.001f) {
            mixL = tube_stage(&e->mxl, mixL, master, &mtk, &e->myl);
            mixR = tube_stage(&e->mxr, mixR, master, &mtk, &e->myr);
        }
        e->mGain += 0.002f * (mgTarget - e->mGain);
        mixL *= e->mGain;
        mixR *= e->mGain;
        if (gd_absf(mixL) > pkL) pkL = gd_absf(mixL);
        if (gd_absf(mixR) > pkR) pkR = gd_absf(mixR);
        if (mono) {
            const float m = 0.5f * (mixL + mixR);
            mixL = mono == 3 ? 0.0f : m;
            mixR = mono == 2 ? 0.0f : m;
        }
        l[i] += mixL;
        r[i] += mixR;
    }
    if (pkL > e->meterL) e->meterL = pkL;
    if (pkR > e->meterR) e->meterR = pkR;
    if (inZero && pkL < 1e-5f && pkR < 1e-5f) { if (e->quiet < GD_QUIET_SKIP) e->quiet += bus->c; }
    else e->quiet = 0;
}

void gd_engine_render(gd_engine *e, float *l, float *r, int n)
{
    gd_bus bus;
    int done = 0;
    while (done < n) {
        const int c = n - done < GD_BLK ? n - done : GD_BLK;
        gd_engine_render_voices(e, &bus, c);
        gd_engine_render_master(e, &bus, l + done, r + done);
        done += c;
    }
}

/* ---------------------------------------------------------------- Kit vorrechnen (Webseite) und anhaengen (Geraet) */
uint32_t gd_kit_sum(const uint8_t *p, uint32_t n)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < n; ++i) { h ^= p[i]; h *= 16777619u; }
    return h;
}

#if !defined(GD_FM1OPEN) || !GD_FM1OPEN   /* Vorrechnen nur auf der Webseite/am PC: spart Flash im Geraet */
int gd_engine_bake(gd_engine *tmp, const gd_engine *src, int part, int vel127, int16_t *out, int maxLen)
{
    gd_part *P;
    gd_voice *v;
    lfo_blk L;
    float pl[GD_BLK], pr[GD_BLK];
    int n = 0, i;
    if (!gd_part_bakeable(src, part)) return 0;
    *tmp = *src;
    engine_bind(tmp);
    {   /* periodische Tonhoehen-Modulation nicht einrechnen: das Geraet wendet sie beim Abspielen an */
        float *q = tmp->parts[part].p;
        const int m = smp_pitch_mods(q);
        if (m & 1) q[PF_MODDEPTH] = 0.5f;
        if (m & 2) q[PF_PMDEPTH] = 0.5f;
    }
    gd_engine_all_off(tmp);
    tmp->kitN = 0; tmp->shed = 0; tmp->baking = 1;
    P = &tmp->parts[part];
    P->sweep = 0.0f;
    gd_engine_note_on(tmp, part, 60, vel127);
    v = &P->v[0];
    memset(&L, 0, sizeof L);
    while (v->active) {
        const int c = maxLen - n < GD_BLK ? maxLen - n : GD_BLK;
        if (c <= 0) return 0;   /* klingt laenger als erlaubt: live lassen */
        for (i = 0; i < c; ++i) pl[i] = pr[i] = 0.0f;
        P->menvC = gd_powx(P->menvCoef, (float)c);
        P->pmC = gd_powx(P->pmCoef, (float)c);
        render_voice_block(tmp, P, part, v, &L, pl, pr, c);
        for (i = 0; i < c; ++i) {
            const float x = pl[i] * 16384.0f;
            if (x > 32767.0f || x < -32768.0f) return 0;   /* ausserhalb der Skala */
            out[n + i] = (int16_t)(x >= 0.0f ? x + 0.5f : x - 0.5f);
        }
        n += c;
    }
    return n;
}

int gd_kit_build(gd_engine *tmp, const gd_engine *src, uint8_t *buf, int cap, uint32_t want)
{
    static const uint8_t vels[2] = { 100, 127 };
    gd_kit_head *h = (gd_kit_head *)buf;
    gd_kit_entry *ent = (gd_kit_entry *)(buf + sizeof *h);
    const int hdr = (int)(sizeof *h + GD_KIT_MAX * sizeof *ent);
    int16_t *pcm = (int16_t *)(buf + hdr);
    int used = 0, count = 0, part, k;
    const int maxLen = (int)src->sr * GD_KIT_SECONDS;
    if (cap < hdr) return -1;
    memset(buf, 0, (size_t)hdr);
    /* Reihenfolge nach Rechenaufwand der Live-Synthese, erst alle normalen Anschlaege, dann die Akzente:
       reicht der Platz nicht, bleiben die billigsten Stimmen live */
    static const uint8_t order[12] = { 5, 6, 7, 8, 4, 1, 0, 3, 2, 9, 10, 11 };
    int o;
    for (o = 0; o < 24; ++o) {
        const int room = (cap - hdr) / 2 - used;
        int len;
        part = order[o % 12]; k = o / 12;
        if (count >= GD_KIT_MAX || room <= 0) break;
        if (!((want >> (2 * part + k)) & 1u)) continue;
        len = gd_engine_bake(tmp, src, part, vels[k], pcm + used, room < maxLen ? room : maxLen);
        if (len <= 0) continue;
        ent[count].key = gd_part_bake_key(src, part);
        ent[count].off = (uint32_t)used;
        ent[count].len = (uint32_t)len;
        ent[count].part = (uint8_t)part;
        ent[count].vel = vels[k];
        used += (len + 1) & ~1;
        ++count;
    }
    h->magic = GD_KIT_MAGIC;
    h->count = (uint32_t)count;
    h->bytes = (uint32_t)(hdr + used * 2);
    h->sum = 0;
    h->sum = gd_kit_sum(buf + sizeof *h, h->bytes - (uint32_t)sizeof *h);
    return (int)h->bytes;
}
#endif

GD_COLD int gd_engine_set_kit(gd_engine *e, const uint8_t *kit, uint32_t bytes)
{
    const gd_kit_head *h = (const gd_kit_head *)kit;
    const uint32_t hdr = (uint32_t)(sizeof *h + GD_KIT_MAX * sizeof(gd_kit_entry));
    const gd_kit_entry *ent;
    uint32_t i;
    int k;
    e->kitN = 0;
    for (k = 0; k < GD_POOL; ++k)   /* Stimmen, die noch aus dem alten Kit spielen, enden */
        if (e->pool[k].smp) { e->pool[k].smp = 0; e->pool[k].active = 0; }
    if (!kit || bytes < hdr || h->magic != GD_KIT_MAGIC || h->count > GD_KIT_MAX || h->bytes > bytes || h->bytes < hdr)
        return 0;
    if (gd_kit_sum(kit + sizeof *h, h->bytes - (uint32_t)sizeof *h) != h->sum) return 0;
    ent = (const gd_kit_entry *)(kit + sizeof *h);
    for (i = 0; i < h->count; ++i)
        if (ent[i].part >= 12 || hdr + 2u * (ent[i].off + ent[i].len) > h->bytes) return 0;
    e->kitE = ent;
    e->kitPcm = (const int16_t *)(kit + hdr);
    e->kitN = (int)h->count;
    return e->kitN;
}
