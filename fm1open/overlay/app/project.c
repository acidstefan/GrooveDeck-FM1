/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * GrooveDeck FM-1 auf FM1 Open - Speichern und Platzhalter fuer die FM1-Bibliothek.
 * Ersetzt (seit 2026-11-18, acidstefan) app/project.c, presets.c, samples.c, transfer.c, fm_library.c und fm_factory.c von FM1 Open.
 *
 * Speicherplaetze U01..U16 (SAVE kurz: Auswahl, SAVE halten: sichern, SEL + SAVE: laden), Aufteilung unten. Achtung: FM1 Open legt seine Projekte in dieselbe Partition - vor dem
 * Wechsel auf GrooveDeck Projekte in der Workbench sichern. */
#include "instrument.h"
#include "gd_fm1open.h"
#include <string.h>

#include "fm1_device.h"
#include "gd/gd_preset.h"

/* Nutzerspeicher (Offsets in der Benutzer-Partition):
     0 ... 8191        alter einzelner Benutzerstand (wird beim ersten Start nach U01 uebernommen, sonst nur gelesen)
     GD_CFG_OFF        zuletzt benutzt (Platz oder Klang-Satz): wird beim Start wieder geladen
     GD_SLOT_OFF       16 Speicherplaetze, je ein Sektor: Kopf 32 Byte (Kennung, Laenge, Pruefsumme, Name), Daten
     GD_SET_BASE ...   Klang-Satz von der Webseite (gd_presetpack.c) */
#define GD_OLD_MAGIC 0x31534447u    /* "GDS1": alter Benutzerstand */
#define GD_SLOT_MAGIC 0x31554447u   /* "GDU1" */
#define GD_CFG_MAGIC 0x31434447u    /* "GDC1" */
#define GD_SLOT_DATA (FM1_FLASH_SECTOR_BYTES - 32u)

/* Kein eigener Puffer (spart RAM): gesichert wird direkt aus gd_state.user, geladen direkt hinein. */
static uint8_t check[256];
static volatile int save_pending, save_len, save_slot, cfg_pending;
static uint32_t cfg_kind, cfg_slot;
static float cfg_dev[GP_DEVICES];   /* zuletzt gesicherte Geraete-Einstellungen (AUSGANG, GATE, FADE, AUTO, INHALT) */
static char save_name[16];
int gd_flash_busy(void) { return save_pending; }
int gd_boot_set;   /* 1: beim Start den Klang-Satz laden (gd_pack_init) */

GD_COLD static uint32_t sum32(const uint8_t *d, unsigned n)
{
    uint32_t h = 2166136261u;
    unsigned i;
    for (i = 0; i < n; ++i) h = (h ^ d[i]) * 16777619u;
    return h;
}

static uint32_t slot_off(int k) { return GD_SLOT_OFF + (uint32_t)k * FM1_FLASH_SECTOR_BYTES; }

/* gueltiger Platz: Zeiger auf den Kopf (gemappter Flash), sonst 0 */
GD_COLD static const uint32_t *slot_head(int k)
{
    const uint32_t *h;
    if (k < 0 || k >= GD_SLOTS || fm1_flash_size() < GD_SET_BASE) return 0;
    h = (const uint32_t *)fm1_flash_map(slot_off(k), FM1_FLASH_SECTOR_BYTES);
    if (!h || h[0] != GD_SLOT_MAGIC || h[1] == 0 || h[1] > GD_SLOT_DATA) return 0;
    if (sum32((const uint8_t *)h + 32, h[1]) != h[2]) return 0;
    return h;
}

GD_COLD int gd_flash_slot_name(int k, char *name, int cap)
{
    const uint32_t *h = slot_head(k);
    if (!h || cap < 2) return 0;
    memcpy(name, h + 4, (size_t)(cap - 1 < 16 ? cap - 1 : 15));
    name[cap - 1 < 15 ? cap - 1 : 15] = 0;
    return 1;
}

GD_COLD void gd_flash_note_last(uint32_t kind, uint32_t slot)
{
    cfg_kind = kind; cfg_slot = slot;
    __asm__ volatile("csync" ::: "memory");
    cfg_pending = 1;
}

GD_COLD int gd_flash_slot_load(int k, uint8_t *buf, int cap)
{
    const uint32_t *h = slot_head(k);
    if (!h || (int)h[1] > cap) return -1;
    memcpy(buf, (const uint8_t *)h + 32, h[1]);
    gd_flash_note_last(1u, (uint32_t)k);
    return (int)h[1];
}

GD_COLD static int write_slot(int k, const uint8_t *data, uint32_t len, const char *name)
{
    uint32_t hdr[8], i;
    memset(hdr, 0, sizeof hdr);
    hdr[0] = GD_SLOT_MAGIC; hdr[1] = len; hdr[2] = sum32(data, len);
    memcpy(hdr + 4, name, 15);
    if (fm1_flash_erase(slot_off(k)) != FM1_FLASH_OK || fm1_flash_write(slot_off(k), hdr, sizeof hdr) != FM1_FLASH_OK ||
        fm1_flash_write(slot_off(k) + 32u, data, (len + 3u) & ~3u) != FM1_FLASH_OK) return -1;
    for (i = 0; i < len; i += sizeof check) {
        const uint32_t n = len - i < sizeof check ? len - i : sizeof check;
        if (fm1_flash_read(slot_off(k) + 32u + i, check, n) != FM1_FLASH_OK || memcmp(check, data + i, n)) return -1;
    }
    return 0;
}

GD_COLD static void write_cfg(void)
{
    uint32_t c[4 + GP_DEVICES] = { GD_CFG_MAGIC, cfg_kind, cfg_slot, GP_DEVICES };   /* 4. Wort: Zahl der Einstellungen, frueher 0 */
    memcpy(cfg_dev, gd_state.eng.g + GP_DEVICE, sizeof cfg_dev);
    memcpy(c + 4, cfg_dev, sizeof cfg_dev);
    if (fm1_flash_erase(GD_CFG_OFF) == FM1_FLASH_OK) (void)fm1_flash_write(GD_CFG_OFF, c, sizeof c);
}

/* Start (Control-Task): alten Benutzerstand nach U01 uebernehmen, dann den zuletzt benutzten Stand laden */
GD_COLD void gd_flash_load(void)
{
    uint32_t hdr[4 + GP_DEVICES];
    memcpy(cfg_dev, gd_state.eng.g + GP_DEVICE, sizeof cfg_dev);
    gd_state.slot_load = gd_flash_slot_load;
    gd_state.slot_name = gd_flash_slot_name;
    if (fm1_flash_size() < GD_SET_BASE) { gd_state.slot_load = 0; gd_state.slot_name = 0; return; }
    if (!slot_head(0) && fm1_flash_read(0, hdr, sizeof hdr) == FM1_FLASH_OK && hdr[0] == GD_OLD_MAGIC && hdr[1] > 0 &&
        hdr[1] <= GD_SLOT_DATA && fm1_flash_read(16, gd_state.user, hdr[1]) == FM1_FLASH_OK &&
        sum32(gd_state.user, hdr[1]) == hdr[2]) {
        if (write_slot(0, gd_state.user, hdr[1], "BENUTZER") == 0) { cfg_kind = 1; cfg_slot = 0; write_cfg(); }
    }
    if (fm1_flash_read(GD_CFG_OFF, hdr, sizeof hdr) != FM1_FLASH_OK || hdr[0] != GD_CFG_MAGIC) return;
    cfg_kind = hdr[1]; cfg_slot = hdr[2];   /* write_cfg schreibt beides wieder mit */
    if (hdr[3] == GP_DEVICES) {
        memcpy(cfg_dev, hdr + 4, sizeof cfg_dev);
        memcpy(gd_state.eng.g + GP_DEVICE, cfg_dev, sizeof cfg_dev);
        gd_engine_update_global(&gd_state.eng);
    }
    if (hdr[1] == 2u) { gd_boot_set = 1; return; }
    if (hdr[1] == 1u && hdr[2] < GD_SLOTS) {
        const int n = gd_flash_slot_load((int)hdr[2], gd_state.user, (int)sizeof gd_state.user);
        cfg_pending = 0;   /* nichts Neues */
        gd_state.slot = (int)hdr[2];
        if (n > 0 && gd_preset_load_data(&gd_state.seq, gd_state.user, n) == 0) {
            gd_state.userLen = n; gd_state.userValid = 1; gd_state.dirty = 0;
        }
    }
}

/* Aus der Klangerzeugung (do_save): data ist gd_state.user - nur vormerken, Flash darf nur der Control-Task */
GD_COLD int gd_flash_save_hook(int slot, const uint8_t *data, int len)
{
    if (save_pending && slot != save_slot) return -1;
    if (!data) return 0;   /* nur Anfrage: ist der Puffer frei? */
    if (data != gd_state.user || len <= 0 || (unsigned)len > GD_SLOT_DATA || slot < 0 || slot >= GD_SLOTS)
        return -1;
    memset(save_name, 0, sizeof save_name);
    strncpy(save_name, gd_state.seq.name, sizeof save_name - 1);
    save_len = len;
    save_slot = slot;
    __asm__ volatile("csync" ::: "memory");
    save_pending = 1;
    return 0;
}

GD_COLD void gd_flash_poll(void)
{
    /* Waehrend Flash-Schreibvorgaengen setzt der DSP-Worker auf Kern 1 aus (Ausfall im Ton). Beim Abspielen daher
       erst nach STOP schreiben; der Stand ist bis dahin im RAM vorgemerkt. */
    if (gd_state.seq.playing) return;
    if (gd_state.slot_load && memcmp(cfg_dev, gd_state.eng.g + GP_DEVICE, sizeof cfg_dev)) {   /* Einstellung geaendert: 3 s nach der letzten Drehung */
        int i, late = 1;
        for (i = 0; i < 4; ++i) if (gd_state.audioMs - gd_state.encMs[GE_K1 + i] < 3000u) late = 0;
        if (late) cfg_pending = 1;
    }
    if (!save_pending && !cfg_pending) return;
    gd_render_hold(1);   /* gd_state.user darf sich waehrend des Schreibens nicht aendern */
    if (save_pending) {
        if (write_slot(save_slot, gd_state.user, (uint32_t)save_len, save_name) != 0) gd_app_message(&gd_state, "Flash-Fehler");
        else { cfg_kind = 1; cfg_slot = (uint32_t)save_slot; cfg_pending = 1; }
        save_pending = 0;
    }
    if (cfg_pending) { cfg_pending = 0; write_cfg(); }
    gd_render_hold(0);
    ++gd_state.uiStamp;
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
