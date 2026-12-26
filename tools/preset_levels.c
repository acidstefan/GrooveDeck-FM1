/* Misst je Song-Preset die Lautheit der einzelnen Kanaele (fuer tools/gen_songs.py --levels).
   Aufruf: preset_levels REST TEILER  -> je Zeile: Nummer BD=dB SD=dB ...
   Je Kanal allein, Takte 13 bis 16 (LFO-Fahrten nahe der Mitte), ein-/ausgeblendete Kanaele offen;
   Wert: Mittel der acht lautesten 30-ms-Abschnitte nach K-Bewertung (misst Schlaege, nicht Pausen). */
#include "gd_preset.h"
#include "gd_seq.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static gd_engine e;
static gd_seq s;
static const char *const NM[GD_PARTS] = { "BD", "SD", "TM", "PC", "CP", "CH", "OH", "CY", "C2", 0, 0, 0, 0, 0, "BS", "LD" };

typedef struct { double b0, b1, b2, a1, a2, x1, x2, y1, y2; } biq;
static double run(biq *f, double x)
{
    const double y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2 - f->a1 * f->y1 - f->a2 * f->y2;
    f->x2 = f->x1; f->x1 = x; f->y2 = f->y1; f->y1 = y;
    return y;
}
static int cmp(const void *a, const void *b) { const double d = *(const double *)a - *(const double *)b; return d < 0 ? -1 : d > 0; }

int main(int c, char **v)
{
    static double en[4096];
    const int rest = c > 1 ? atoi(v[1]) : 0, div = c > 2 ? atoi(v[2]) : 1;
    int i, p, q, b;
    for (i = 0; i < gd_num_presets; ++i) {
        if (i % div != rest) continue;
        printf("%d", i);
        for (p = 0; p <= GD_PARTS; ++p) {   /* p = GD_PARTS: ganze Mischung, Effektivwert */
            int n = 0, m = 0;
            double sum = 0;
            /* K-Bewertung 44,1 kHz: Hoehenanhebung und Hochpass */
            biq f[2] = { { 1.5308412300503478, -2.6509799951547297, 1.1690790799215869, -1.6636551132560204, 0.7125954280732254, 0, 0, 0, 0 },
                         { 1, -2, 1, -1.9891696736297957, 0.9891990357870394, 0, 0, 0, 0 } };
            const int mix = p == GD_PARTS;
            if (!mix && !NM[p]) continue;
            gd_engine_init(&e, 44100.0f);
            gd_seq_init(&s, &e);
            if (gd_preset_load(&s, i)) { fprintf(stderr, "Preset %d nicht ladbar\n", i); return 1; }
            if (!mix && !s.pat.stepMask[p]) continue;
            for (q = 0; q < GD_PARTS; ++q) if (!mix && q != p && q != GD_ACCENT) s.pat.stepMask[q] = 0;
            if (!mix) {
                float *P = e.parts[p].p;
                if (P[PF_MODDEST] == 1.0f && fabsf(P[PF_MODDEPTH] - 0.5f) > 0.49f) {   /* gate: 4 Oktaven offen */
                    P[PF_MODDEPTH] = 0.5f;
                    P[PF_CUTOFF] = fminf(1.0f, P[PF_CUTOFF] + 0.401f);
                }
                gd_engine_update(&e);
            }
            for (q = 0; q < 1; ++q) {
                const int blocks = (int)(44100.0f * 960.0f / e.g[GP_TEMPO] / 32.0f);
                gd_seq_set_playing(&s, 1);
                s.beat = 48.0f;
                for (b = 0; b < blocks; ++b) {
                    float l[32] = { 0 }, r[32] = { 0 };
                    int k;
                    gd_seq_advance(&s, 32);
                    gd_engine_render(&e, l, r, 32);
                    for (k = 0; k < 32; ++k) { const double x = 0.5 * (l[k] + r[k]), y = mix ? x : run(&f[1], run(&f[0], x)); sum += y * y; }
                    if (++m == 41) { if (n < 4096) en[n++] = sum / (41 * 32); sum = 0; m = 0; }
                }
            }
            if (mix) {
                for (sum = 0, q = 0; q < n; ++q) sum += en[q] / n;
                printf(" MIX=%.2f", 10.0 * log10(sum + 1e-12));
                continue;
            }
            qsort(en, (size_t)n, sizeof en[0], cmp);
            for (sum = 0, q = 0; q < 8; ++q) sum += en[n - 1 - q] / 8;
            printf(" %s=%.2f", NM[p], 10.0 * log10(sum + 1e-12));
        }
        printf("\n");
        fflush(stdout);
    }
    return 0;
}
