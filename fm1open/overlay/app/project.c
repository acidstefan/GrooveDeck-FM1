/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * GrooveDeck FM-1 auf FM1 Open - Speichern und Platzhalter fuer die FM1-Bibliothek.
 * Ersetzt app/project.c, presets.c, samples.c, transfer.c, fm_library.c und fm_factory.c von FM1 Open.
 *
 * Benutzerstand (SAVE halten): in den ersten zwei Sektoren der Benutzer-Partition (fm1_flash_*), Kopf mit
 * Kennung, Laenge und Pruefsumme. Achtung: FM1 Open legt seine Projekte in dieselbe Partition - vor dem
 * Wechsel auf GrooveDeck Projekte in der Workbench sichern. */
#include "instrument.h"
#include "gd_fm1open.h"
#include <string.h>

#define GD_SAVE_MAGIC 0x31534447u   /* "GDS1" */
#define GD_SAVE_BYTES (2u * FM1_FLASH_SECTOR_BYTES)

/* Kein eigener Puffer (spart 8 KB RAM): gesichert wird direkt aus gd_state.user, geladen direkt hinein. */
static uint8_t check[256];
static volatile int save_pending;   /* 1: do_save hat gd_state.user gefuellt, der Control-Task schreibt */
static volatile int save_len;

static uint32_t sum32(const uint8_t *d, unsigned n)
{
    uint32_t h = 2166136261u;
    unsigned i;
    for (i = 0; i < n; ++i) h = (h ^ d[i]) * 16777619u;
    return h;
}

void gd_flash_load(void)
{
    uint32_t hdr[4];
    if (fm1_flash_size() < GD_SAVE_BYTES) return;
    if (fm1_flash_read(0, hdr, sizeof hdr) != FM1_FLASH_OK) return;
    if (hdr[0] != GD_SAVE_MAGIC || hdr[1] == 0 || hdr[1] > sizeof gd_state.user) return;
    if (fm1_flash_read(16, gd_state.user, hdr[1]) != FM1_FLASH_OK) return;
    if (sum32(gd_state.user, hdr[1]) != hdr[2]) return;
    gd_state.userLen = (int)hdr[1];
    gd_state.userValid = 1;
}

/* Aus der Klangerzeugung (do_save): data ist gd_state.user - nur vormerken, Flash darf nur der Control-Task */
int gd_flash_save_hook(const uint8_t *data, int len)
{
    if (save_pending || data != gd_state.user || len <= 0 || (unsigned)len > sizeof gd_state.user) return -1;
    save_len = len;
    __asm__ volatile("csync" ::: "memory");
    save_pending = 1;
    return 0;
}

void gd_flash_poll(void)
{
    uint32_t hdr[4], len, i;
    int ok = 1;
    if (!save_pending) return;
    /* Waehrend Flash-Schreibvorgaengen setzt der DSP-Worker auf Kern 1 aus (Ausfall im Ton). Beim Abspielen daher
       erst nach STOP schreiben; der Stand ist bis dahin im RAM vorgemerkt. */
    if (gd_state.seq.playing) return;
    gd_render_hold(1);   /* gd_state.user darf sich waehrend des Schreibens nicht aendern */
    len = (uint32_t)save_len;
    hdr[0] = GD_SAVE_MAGIC; hdr[1] = len; hdr[2] = sum32(gd_state.user, len); hdr[3] = 0;
    if (fm1_flash_size() < GD_SAVE_BYTES ||
        fm1_flash_erase(0) != FM1_FLASH_OK || fm1_flash_erase(FM1_FLASH_SECTOR_BYTES) != FM1_FLASH_OK ||
        fm1_flash_write(0, hdr, sizeof hdr) != FM1_FLASH_OK ||
        fm1_flash_write(16, gd_state.user, (len + 3u) & ~3u) != FM1_FLASH_OK) ok = 0;
    for (i = 0; ok && i < len; i += sizeof check) {
        const uint32_t n = len - i < sizeof check ? len - i : sizeof check;
        if (fm1_flash_read(16 + i, check, n) != FM1_FLASH_OK || memcmp(check, gd_state.user + i, n)) ok = 0;
    }
    gd_render_hold(0);
    if (!ok) gd_app_message(&gd_state, "Flash-Fehler");
    save_pending = 0;
}

/* ---------------------------------------------------------------- Von der Bibliothek erwartet */
static struct groove_project scratch;
struct groove_project *groove_project_scratch(void) { return &scratch; }
void groove_project_init(void) { memset(&scratch, 0, sizeof scratch); }
void groove_project_poll(void) {}
void groove_project_metadata(const struct groove_project *p) { (void)p; }
void groove_project_name(char name[13]) { memcpy(name, "GROOVEDECK  ", 13); }
void groove_samples_init(void) {}
void groove_samples_poll(void) {}
void groove_transfer_init(void) {}
void groove_transfer_poll(void) {}
void groove_fm_library_init(void) {}
FM1_DSP_CODE void groove_fm_program(uint8_t p[156], unsigned program) { (void)program; for (unsigned i = 0; i < 156; ++i) p[i] = 0; }
