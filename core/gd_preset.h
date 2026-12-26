/* GrooveDeck FM-1 - Werkspresets (110: 22 Richtungen x 5 Unterstile) und Kanal-Presets. */
#ifndef GD_PRESET_H
#define GD_PRESET_H
#include <stdint.h>
#include "gd_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { uint8_t genre, sub; const char *name; uint32_t offset; } gd_preset_entry;
#if GD_PRESETS_MINI
typedef struct { uint8_t len; } gd_chan_entry;   /* Platz im Abbild: Daten liegen hintereinander, Namen in gd_chan_names */
#define GD_CHAN(p, n, l) { l }
extern const uint8_t gd_chan_counts[16];   /* Anzahl je Kanal, in dieser Reihenfolge */
extern const char gd_chan_names[];
#else
typedef struct { uint8_t part; const char *name; uint32_t offset; } gd_chan_entry;
#endif

extern const int gd_num_genres;
extern const char *const gd_genre_names[];
extern const char *const gd_sub_names[][5];
extern const int gd_num_presets;
extern const gd_preset_entry gd_presets[];
extern const int gd_num_chan_presets;
extern const gd_chan_entry gd_chan_presets[];
extern const unsigned gd_preset_blob_size;
extern const uint8_t gd_preset_blob[];
/* GD_PRESETS_MINI: gd_preset_blob ist LZ-komprimiert (siehe gd_lz_extract), gd_preset_blob_size = Rohgroesse */
extern const unsigned gd_preset_blob_packed;

/* Song-Presets ueber eine Quelle: eingebaut (gd_presets) oder extern (z. B. Preset-Paket im Flash des FM-1). */
typedef struct { uint8_t genre, sub; char name[24]; } gd_preset_meta;
typedef struct {
    int count;
    int (*meta)(int index, gd_preset_meta *m);          /* 0 = ok */
    int (*read)(int index, uint8_t *buf, int cap);      /* Laenge oder -1 */
} gd_preset_source;
void gd_preset_set_external(const gd_preset_source *src);   /* NULL: eingebaute Presets */
int gd_preset_external(void);                               /* 1, wenn eine externe Quelle aktiv ist */
int gd_preset_count(void);
/* Name/Richtung eines Presets; Zeiger gilt bis zum naechsten Aufruf (zwischengespeichert). Nie NULL. */
const gd_preset_meta *gd_preset_meta_get(int index);
/* Bytes [off, off+len) des LZ-Stroms (1-KB-Fenster) entpacken. 0 = ok */
int gd_lz_extract(const uint8_t *src, unsigned srclen, unsigned off, unsigned len, uint8_t *dst);

/* Werkspreset laden: Patch zuruecksetzen (Master-Lautstaerke bleibt), Pattern und Parameter setzen. 0 = ok */
int gd_preset_load(gd_seq *s, int index);
/* Stand als Datenblock sichern (gleiches Format wie die Werkspresets). Rueckgabe: Laenge oder -1 */
int gd_preset_save(const gd_seq *s, uint8_t *buf, int cap);
/* Drums: Grundmodulation der Tonhoehe vom LFO auf den PMOD legen (nach gd_engine_reset_patch, beim Laden automatisch) */
void gd_preset_free_lfo(gd_engine *e);
int gd_preset_load_data(gd_seq *s, const uint8_t *data, int len);
/* Tempo: bei PLAY bleibt es beim Laden stehen, sonst gilt das des Songs.
   FADE (GP_FADE): waehrend PLAY gleiten die stufenlosen Parameter beim Laden (Song und Kanal-Preset) von den bisherigen auf
   die neuen Werte; Noten, Typen und Schalter wechseln sofort. gd_fade_tick: je Block, inc = Viertel. gd_fade_touch: p wurde
   von Hand gestellt und bleibt so */
void gd_fade_tick(gd_seq *s, float inc);
void gd_fade_touch(gd_seq *s, const float *p);
/* Kanal-Preset auf einen Part anwenden (Karten Quelle/Ton/Filter/Amp/Mod, Level/Pan/FX bleiben). 0 = ok */
int gd_chan_preset_apply(gd_seq *s, int part, int index);
/* Kanal-Presets fuer einen Part: Anzahl bzw. globaler Index des n-ten Eintrags (-1 wenn keiner) */
const char *gd_chan_preset_name(int index);
int gd_chan_preset_count(int part);
int gd_chan_preset_nth(int part, int n);
/* Part, dessen Kanal-Presets gelten (Drum7B nutzt die Becken von Drum7A, Lead die Bass-Liste und umgekehrt nicht) */
int gd_chan_preset_cat(int part);

#ifdef __cplusplus
}
#endif
#endif
