/* GrooveDeck FM-1 - Bildschirm 240 x 240 (RGB565). Zeichnet in einen Streifen (gd_canvas), damit auf dem FM-1
   kein voller Bildspeicher (115 KB) noetig ist: die Plattform ruft gd_ui_draw fuer jeden Streifen auf. */
#include "gd_app.h"
#include "gd_fmt.h"
#include "gd_ui_params.h"
#include "gd_math.h"
#include <string.h>

extern const uint8_t gd_font5x7[95][5];

#define RGB(r, g, b) (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))
#define C_BG RGB(12, 14, 20)
#define C_PANEL RGB(30, 34, 46)
#define C_LINE RGB(60, 66, 84)
#define C_TEXT RGB(230, 232, 238)
#define C_DIM RGB(130, 136, 152)
#define C_ACC RGB(255, 140, 30)
#define C_PLAY RGB(60, 220, 110)
#define C_REC RGB(240, 50, 60)
#define C_STEP_OFF RGB(44, 48, 62)
#define C_BEAT RGB(58, 64, 82)
#define C_CURSOR RGB(255, 255, 255)

GD_COLD static uint16_t part_color(int p)
{
    switch (p) {
        case 0: return RGB(255, 90, 70);
        case 1: return RGB(255, 170, 60);
        case 2: return RGB(240, 220, 70);
        case 3: return RGB(160, 230, 80);
        case 4: return RGB(80, 220, 160);
        case 5: return RGB(70, 200, 240);
        case 6: return RGB(90, 150, 255);
        case 7: return RGB(170, 120, 255);
        case 8: return RGB(220, 110, 240);
        case GD_ACCENT: return RGB(255, 255, 255);
        case GD_KBD1: return RGB(255, 120, 170);
        default: return RGB(120, 240, 230);
    }
}

/* ---------------------------------------------------------- Primitive */
static void fill(gd_canvas *c, int x, int y, int w, int h, uint16_t col)
{
    int yy, xx, y1 = y + h, x1 = x + w;
    if (x < 0) x = 0;
    if (x1 > GD_LCD_W) x1 = GD_LCD_W;
    if (y < c->y0) y = c->y0;
    if (y1 > c->y0 + c->h) y1 = c->y0 + c->h;
    for (yy = y; yy < y1; ++yy) {
        uint16_t *row = c->px + (yy - c->y0) * GD_LCD_W;
        for (xx = x; xx < x1; ++xx) row[xx] = col;
    }
}

static int text(gd_canvas *c, int x, int y, const char *s, uint16_t col, int scale)
{
    if (y >= c->y0 + c->h || y + 8 * scale <= c->y0) return x + (int)strlen(s) * 6 * scale;
    for (; *s; ++s) {
        const int ch = (unsigned char)*s;
        const uint8_t *g = gd_font5x7[(ch < 32 || ch > 126) ? 0 : ch - 32];
        int cx, cy;
        for (cx = 0; cx < 5; ++cx)
            for (cy = 0; cy < 7; ++cy)
                if (g[cx] & (1u << cy)) fill(c, x + cx * scale, y + cy * scale, scale, scale, col);
        x += 6 * scale;
    }
    return x;
}
static int text_w(const char *s, int scale) { return (int)strlen(s) * 6 * scale - scale; }
static void text_c(gd_canvas *c, int cx, int y, const char *s, uint16_t col, int scale) { text(c, cx - text_w(s, scale) / 2, y, s, col, scale); }

GD_COLD static void note_name(int n, char *b, int cap)
{
    static const char *nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    n = gd_clampi(n, 0, 127);
    gd_snprintf(b, (size_t)cap, "%s%d", nn[n % 12], n / 12 - 1);
}

/* ------------------------------------------------------------- Bereiche */
GD_COLD static void draw_header(const gd_app *a, gd_canvas *c)
{
    char b[48];
    fill(c, 0, 0, 240, 18, C_PANEL);
#if defined(GD_PRESETS_MINI) && GD_PRESETS_MINI   /* Geraet: Speicherplatz und Name des Stands */
    const int wait = a->presetSel >= 0;   /* gruen: wartet auf den Pattern-Anfang */
    gd_snprintf(b, sizeof b, "U%02d", (wait ? a->presetSel : a->slot) + 1);
#else
    const int wait = a->presetSel != a->preset;
    gd_snprintf(b, sizeof b, "%03d", (wait ? a->presetSel : a->preset) + 1);
#endif
    text(c, 4, 5, b, wait ? C_PLAY : C_ACC, 1);
    text(c, 28, 5, a->seq.name, C_TEXT, 1);
    /* Transport */
    if (a->seq.playing) {
        int i;
        for (i = 0; i < 9; ++i) fill(c, 226 + i, 4 + i / 2, 1, 10 - (i / 2) * 2, C_PLAY);
    } else fill(c, 226, 5, 8, 8, C_DIM);
    if (a->rec) fill(c, 214, 6, 7, 7, C_REC);
    if (a->battery >= 0) {   /* Akku: Rahmen 14 x 8, Fuellung nach Ladestand, gruen beim Laden, rot unter 15 % */
        const uint16_t col = a->charging ? C_PLAY : (a->battery < 15 ? C_REC : C_TEXT);
        fill(c, 192, 5, 14, 1, C_DIM); fill(c, 192, 12, 14, 1, C_DIM);
        fill(c, 192, 5, 1, 8, C_DIM); fill(c, 205, 5, 1, 8, C_DIM); fill(c, 206, 7, 2, 4, C_DIM);
        fill(c, 194, 7, (a->battery * 10 + 50) / 100, 4, col);
    }
#if !(defined(GD_PRESETS_MINI) && GD_PRESETS_MINI)
    {
        const gd_preset_meta *pe = gd_preset_meta_get(a->preset);
        gd_snprintf(b, sizeof b, "%s / %s", gd_genre_names[pe->genre], gd_sub_names[pe->genre][pe->sub]);
        text(c, 4, 22, b, C_DIM, 1);
    }
#endif
    gd_snprintf(b, sizeof b, "%s%.1d", a->extClock ? "EXT " : "", gd_roundi(a->eng.g[GP_TEMPO] * 10.0f));
    text(c, 236 - text_w(b, 1), 22, b, a->extClock ? C_PLAY : C_TEXT, 1);
}

GD_COLD static void draw_parts(const gd_app *a, gd_canvas *c)
{
    static const int order[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, GD_ACCENT, GD_KBD1, GD_KBD2 };
    int i;
    for (i = 0; i < 12; ++i) {
        const int p = order[i], x = i * 20;
        const int sel = p == a->part, muted = gd_seq_muted(&a->seq, p);
        const int has = a->seq.pat.stepMask[p] != 0;
        fill(c, x + 1, 34, 18, 16, sel ? part_color(p) : C_PANEL);
        text_c(c, x + 10, 38, gd_part_short(p), sel ? C_BG : (muted ? C_LINE : (has ? C_TEXT : C_DIM)), 1);
        if (has && !sel) fill(c, x + 1, 50, 18, 2, muted ? C_LINE : part_color(p));
    }
}

GD_COLD static void draw_steps(const gd_app *a, gd_canvas *c)
{
    const gd_pattern *pt = &a->seq.pat;
    const int part = a->part, pl = pt->patLen, base = a->stepPage * 16;
    const int kbd = gd_is_kbd(part);
    const uint16_t pc = part_color(part);
    int i;
    char b[40];
    if (58 >= c->y0 + c->h || 116 <= c->y0) return;
    for (i = 0; i < 16; ++i) {
        const int st = base + i, x = 4 + i * 14 + (i / 4) * 2;
        const int on = st < pl && ((pt->stepMask[part] >> st) & 1u);
        const int acc = st < pl && ((pt->stepMask[GD_ACCENT] >> st) & 1u);
        const int cur = a->seq.playing && a->seq.currentStep == st;
        uint16_t col = st >= pl ? C_BG : (on ? pc : ((i & 3) == 0 ? C_BEAT : C_STEP_OFF));
        if (cur) fill(c, x - 1, 57, 14, 26, C_CURSOR);
        fill(c, x, 58, 12, 24, col);
        if (acc && part != GD_ACCENT && st < pl) fill(c, x + 4, 60, 4, 3, C_BG);
        if (kbd && on) {
            char nn[6];
            const int note = pt->kbdNote[part - GD_KBD1][st];
            note_name(note, nn, sizeof nn);
            nn[2] = 0; /* nur Notenname */
            if (nn[1] != '#') nn[1] = 0;
            text_c(c, x + 6, 86, nn, C_TEXT, 1);
            gd_snprintf(nn, sizeof nn, "%d", note / 12 - 1);
            text_c(c, x + 6, 96, nn, C_DIM, 1);
        }
    }
    gd_snprintf(b, sizeof b, "%s %d-%d/%d", a->stepMode ? "STEP" : "PLAY", base + 1, base + 16 < pl ? base + 16 : pl, pl);
    text(c, 4, 106, b, a->stepMode ? C_ACC : C_PLAY, 1);
    if (!a->stepMode && (a->octave || a->transpose)) {
        gd_snprintf(b, sizeof b, "OKT %+d TR %+d", a->octave, a->transpose);
        text(c, 100, 106, b, C_TEXT, 1);
    }
    if (kbd) {
        char nn[8];
        note_name(a->lastNote[part - GD_KBD1], nn, sizeof nn);
        gd_snprintf(b, sizeof b, "NOTE %s", nn);
        text(c, 236 - text_w(b, 1), 106, b, C_DIM, 1);
    }
}

GD_COLD static void draw_knobs(const gd_app *a, gd_canvas *c)
{
    char b[40];
    int k;
    if (118 >= c->y0 + c->h) return;
    fill(c, 0, 118, 240, 14, C_PANEL);
    {
        const int n = gd_page_count(a->page, a->part);
        if (n > 1) gd_snprintf(b, sizeof b, "%s %d/%d - %s", gd_page_title(a->page, a->sub, a->part), a->sub + 1, n, gd_part_short(a->part));
        else gd_snprintf(b, sizeof b, "%s - %s", gd_page_title(a->page, a->sub, a->part), gd_part_short(a->part));
    }
    text(c, 4, 122, b, C_ACC, 1);
    {   /* Soundgoodizer-Anzeige: 12 Baender */
        int i;
        for (i = 0; i < 12; ++i) {
            const int h = gd_roundi(a->eng.good.bands[i] * 10.0f);
            fill(c, 170 + i * 5, 130 - h, 4, h, C_DIM);
        }
    }
    for (k = 0; k < 4; ++k) {
        const gd_pdesc *d = gd_page_param(a->page, a->sub, a->part, k);
        const int x = (k & 1) * 120, y = 136 + (k >> 1) * 52;
        fill(c, x + 2, y, 116, 50, C_PANEL);
        gd_snprintf(b, sizeof b, "%d", k + 1);
        text(c, x + 6, y + 4, b, C_ACC, 1);
        if (!d) { text(c, x + 16, y + 4, "-", C_LINE, 1); continue; }
        text(c, x + 16, y + 4, gd_param_label(a, d, b, sizeof b), C_DIM, 1);
        gd_param_format(a, d, b, sizeof b);
        if (text_w(b, 2) <= 108) text(c, x + 6, y + 17, b, C_TEXT, 2);
        else { b[18] = 0; text(c, x + 6, y + 20, b, C_TEXT, 1); }
        fill(c, x + 6, y + 40, 108, 5, C_STEP_OFF);
        fill(c, x + 6, y + 40, gd_roundi(108.0f * gd_param_norm(a, d)), 5, part_color(a->part));
    }
}

GD_COLD static void draw_message(const gd_app *a, gd_canvas *c)
{
    int w;
    if (a->msgMs <= 0 || !a->msg[0]) return;
    w = text_w(a->msg, 1) + 16;
    if (w > 236) w = 236;
    fill(c, 120 - w / 2, 92, w, 22, C_ACC);
    text_c(c, 120, 99, a->msg, C_BG, 1);
}

/* HOME: alle Spuren untereinander mit ihren gesetzten Steps (BS/LD mit Notennamen), darunter die vier Kanalregler */
#define HOME_Y 32
static int row_h(int p) { return gd_is_kbd(p) ? 18 : 10; }

GD_COLD static void draw_tracks(const gd_app *a, gd_canvas *c)
{
    static const int order[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, GD_ACCENT, GD_KBD1, GD_KBD2 };
    const gd_pattern *pt = &a->seq.pat;
    const int pl = pt->patLen, base = a->stepPage * 16;
    int r, y = HOME_Y;
    for (r = 0; r < 12; ++r) {
        const int p = order[r], h = row_h(p), sel = p == a->part, muted = gd_seq_muted(&a->seq, p);
        const uint16_t pc = part_color(p);
        int i;
        if (y >= c->y0 + c->h || y + h <= c->y0) { y += h; continue; }
        if (sel) fill(c, 0, y, 22, h - 1, pc);
        text(c, 3, y + (h - 8) / 2 + 1, gd_part_short(p), sel ? C_BG : ((a->seq.soloMask >> p) & 1u ? C_ACC : (muted ? C_LINE : (pt->stepMask[p] ? C_TEXT : C_DIM))), 1);
        for (i = 0; i < 16; ++i) {
            const int st = base + i, x = 24 + i * 13 + i / 4;
            const int on = st < pl && ((pt->stepMask[p] >> st) & 1u);
            const int cur = a->seq.playing && a->seq.currentStep == st;
            uint16_t col = st >= pl ? C_BG : (on ? (muted ? C_LINE : pc) : ((i & 3) == 0 ? C_BEAT : C_STEP_OFF));
            if (cur && st < pl) { fill(c, x - 1, y - 1, 14, h + 1, C_CURSOR); }
            fill(c, x, y, 12, h - 1, col);
            if (!on && gd_is_kbd(p) && st < pl) {   /* Fortsetzung einer laengeren Note: schmaler Balken */
                int b;
                for (b = st - 1; b >= 0 && b > st - 16; --b)
                    if ((pt->stepMask[p] >> b) & 1u) { if (b + pt->kbdLen[p - GD_KBD1][b] > st) fill(c, x - 2, y + 6, 14, h - 13, muted ? C_LINE : pc); break; }
            }
            if (on && gd_is_kbd(p)) {   /* Notenname, Oktave als kleine Ziffer darunter nicht: Zeile zu niedrig */
                char nn[6];
                note_name(pt->kbdNote[p - GD_KBD1][st], nn, sizeof nn);
                nn[nn[1] == '#' ? 2 : 1] = 0;
                text_c(c, x + 6, y + 5, nn, C_BG, 1);
            }
        }
        y += h;
    }
}

/* HOME Seite 2: Mixer, je Kanal Pegelanzeige (-48..0 dB), Lautstaerke als Strich, Pan, Effekt-Senden */
GD_COLD static void draw_mixer(const gd_app *a, gd_canvas *c)
{
    static const int order[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, GD_ACCENT, GD_KBD1, GD_KBD2 };
    const int top = 46, bot = 150;
    int i;
    if (34 >= c->y0 + c->h || 168 <= c->y0) return;
    for (i = 0; i < 12; ++i) {
        const int p = order[i], x = i * 20, sel = p == a->part, muted = gd_seq_muted(&a->seq, p);
        const gd_part *P = &a->eng.parts[p];
        const uint16_t pc = part_color(p);
        if (sel) fill(c, x + 1, 33, 18, 12, pc);
        text_c(c, x + 10, 35, gd_part_short(p), sel ? C_BG : (muted ? C_LINE : C_TEXT), 1);
        if (p == GD_ACCENT) continue;
        fill(c, x + 6, top, 8, bot - top, C_STEP_OFF);
        {
            const float pk = P->meter;
            const float db = pk > 1e-6f ? 6.0206f * gd_log2x(pk) : -96.0f;
            const int h = gd_clampi(gd_roundi((db + 48.0f) / 48.0f * (float)(bot - top)), 0, bot - top);
            if (h > 0) fill(c, x + 6, bot - h, 8, h, db > -3.0f ? C_REC : (muted ? C_LINE : pc));
        }
        {   /* Lautstaerke als waagrechter Strich auf derselben Skala */
            const float lv = gd_maxf(P->p[PF_LEVEL], 0.0f) * 0.70710678f * a->eng.g[GP_LEVELMAX];
            const float db = lv > 1e-6f ? 6.0206f * gd_log2x(lv) : -96.0f;
            const int y = bot - gd_clampi(gd_roundi((db + 48.0f) / 48.0f * (float)(bot - top)), 0, bot - top);
            fill(c, x + 3, y, 14, 2, C_CURSOR);
        }
        {   /* Pan: Punkt auf einer Linie */
            const int px = x + 3 + gd_roundi(gd_clampf(P->p[PF_PAN], 0.0f, 1.0f) * 13.0f);
            fill(c, x + 3, 155, 14, 1, C_LINE);
            fill(c, px, 153, 2, 5, C_TEXT);
        }
        {   /* Effekt: Nummer des FX oder - */
            char b[4];
            if (P->p[PF_FXSEND] > 0.5f) gd_snprintf(b, sizeof b, "%d", 1 + gd_clampi(gd_roundi(P->p[PF_FXSEL]), 0, 2));
            else { b[0] = '-'; b[1] = 0; }
            text_c(c, x + 10, 160, b, P->p[PF_FXSEND] > 0.5f ? C_ACC : C_DIM, 1);
        }
    }
}

GD_COLD static void draw_home_knobs(const gd_app *a, gd_canvas *c)
{
    const int pl = a->seq.pat.patLen, base = a->stepPage * 16;
    char b[40];
    int k;
    if (170 >= c->y0 + c->h) return;
    fill(c, 0, 170, 240, 12, C_PANEL);
    gd_snprintf(b, sizeof b, "%s %d-%d/%d", a->stepMode ? "STEP" : "PLAY", base + 1, base + 16 < pl ? base + 16 : pl, pl);
    text(c, 4, 172, b, a->stepMode ? C_ACC : C_PLAY, 1);
    if (!a->stepMode && (a->octave || a->transpose)) {
        gd_snprintf(b, sizeof b, "OKT %+d TR %+d", a->octave, a->transpose);
        text(c, 104, 172, b, C_TEXT, 1);
    }
    text(c, 236 - text_w(gd_part_short(a->part), 1), 172, gd_part_short(a->part), part_color(a->part), 1);
    for (k = 0; k < 4; ++k) {
        const gd_pdesc *d = gd_page_param(PG_HOME, a->sub, a->part, k);
        const int x = k * 60;
        fill(c, x + 1, 184, 58, 55, C_PANEL);
        if (!d) { text_c(c, x + 30, 205, "-", C_LINE, 1); continue; }
        {
            char lb[12];
            strncpy(lb, gd_param_label(a, d, b, sizeof b), 9); lb[9] = 0;
            text_c(c, x + 30, 188, lb, C_DIM, 1);
        }
        gd_param_format(a, d, b, sizeof b);
        if (text_w(b, 2) <= 56) text_c(c, x + 30, 202, b, C_TEXT, 2);
        else { b[9] = 0; text_c(c, x + 30, 206, b, C_TEXT, 1); }
        fill(c, x + 5, 228, 50, 5, C_STEP_OFF);
        fill(c, x + 5, 228, gd_roundi(50.0f * gd_param_norm(a, d)), 5, part_color(a->part));
    }
}

/* SPEICHER (SAVE kurz): 16 Plaetze, gewaehlter hervorgehoben; Name = Preset, auf dem der Stand beruht */
GD_COLD static void draw_mem(const gd_app *a, gd_canvas *c)
{
    char b[40], nm[20];
    int k;
    if (32 >= c->y0 + c->h) return;
    fill(c, 0, 32, 240, 12, C_PANEL);
    text(c, 4, 34, "SPEICHER", C_ACC, 1);
    for (k = 0; k < GD_SLOTS; ++k) {
        const int x = (k / 8) * 120, y = 48 + (k % 8) * 18, sel = k == a->slot;
        const int used = a->slot_name ? a->slot_name(k, nm, sizeof nm) : 0;
        if (y >= c->y0 + c->h || y + 18 <= c->y0) continue;
        if (sel) fill(c, x + 1, y, 118, 16, C_ACC);
        gd_snprintf(b, sizeof b, "U%02d", k + 1);
        text(c, x + 4, y + 5, b, sel ? C_BG : C_DIM, 1);
        if (used) { nm[13] = 0; text(c, x + 28, y + 5, nm, sel ? C_BG : C_TEXT, 1); }
        else text(c, x + 28, y + 5, a->slot_name ? "leer" : "nur am FM-1", sel ? C_BG : C_LINE, 1);
    }
    text(c, 4, 200, "K1/SELECT: Platz waehlen", C_DIM, 1);
    text(c, 4, 212, "SAVE halten: sichern", C_DIM, 1);
    text(c, 4, 224, "SEL + SAVE: laden", C_DIM, 1);
}

GD_COLD void gd_ui_draw(const gd_app *a, gd_canvas *c)
{
    fill(c, 0, c->y0, GD_LCD_W, c->h, C_BG);
    draw_header(a, c);
    if (a->page == PG_MEM) draw_mem(a, c);
    else if (a->page == PG_HOME) {
        if (a->sub == 1) draw_mixer(a, c);
        else draw_tracks(a, c);
        draw_home_knobs(a, c);
    } else {
        draw_parts(a, c);
        draw_steps(a, c);
        draw_knobs(a, c);
    }
    draw_message(a, c);
}
