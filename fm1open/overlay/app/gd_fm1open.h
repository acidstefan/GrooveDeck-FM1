/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * GrooveDeck FM-1 auf FM1 Open: Verbindung zwischen den App-Dateien (screen.c, midi_router.c, project.c,
 * board/audio.c, board/panel.c) und dem GrooveDeck-Kern (app/gd). */
#ifndef GD_FM1OPEN_H
#define GD_FM1OPEN_H
#include <stdint.h>
#include <stddef.h>
#include "fm1.h"
#include "gd/gd_app.h"

extern gd_app gd_state;                  /* der ganze GrooveDeck-Zustand (screen.c) */
extern volatile int gd_ready;            /* 1, sobald gd_state initialisiert ist */

/* Audio-Interrupt: einen fertigen Block (FM1_BLOCK_FRAMES Stereo, Q23) abholen. 0 = ok. Liegt im RAM. */
FM1_AUDIO_CODE int gd_render_block(int32_t *out);
extern volatile uint32_t gd_underruns;
/* Kern 1 (DSP-Worker der Bibliothek, ueber groove_midi_clock): Ring nachfuellen */
void gd_core1_render(void);
/* Kern 0 (Audio-Interrupt, owner 0): Master/FX der Zwei-Kern-Pipeline (GD_SPLIT) */
void gd_core0_render(void);
/* Pausenschalter des DSP-Workers der Bibliothek (gesetzt waehrend Flash-Zugriffen), 0 = unbekannt */
extern volatile uint32_t *volatile gd_dsp_pause;
/* Kern 0 im Audio-Interrupt: Master/FX eines Blocks (GD_SPLIT); nur aufrufen, wenn *gd_dsp_pause == 0 */
void gd_irq_master(void);
extern volatile uint32_t gd_core1_blocks;
/* Kern 0: Klangerzeugung anhalten (1) / weiterlaufen lassen (0), um gd_state zu aendern */
void gd_render_hold(int on);
/* Diagnose (audio.c) */
uint32_t gd_audio_block_ticks(void);
uint32_t gd_audio_now(void);
uint32_t gd_audio_since(uint32_t start);

/* board/panel.c */
void gd_led_level(unsigned key, unsigned level);
void gd_led_green(unsigned level);

/* midi_router.c: eingegangene MIDI-Bytes an den Kern geben, ausgehende senden (Control-Task) */
void gd_midi_poll(void);

/* project.c: Benutzerstand im Flash (Control-Task) */
#define GD_CHAN_OFF 0u                                 /* Kanal-Presets, GD_CHAN_MAX = 8192 Byte */
#define GD_CFG_OFF 8192u
#define GD_SLOT_OFF 12288u
#define GD_SET_BASE (GD_SLOT_OFF + GD_SLOTS * 4096u)   /* Klang-Satz von der Webseite */
void gd_flash_load(void);                               /* Start: Plaetze anbinden, zuletzt benutzten Stand laden */
int gd_flash_save_hook(int slot, const uint8_t *data, int len);   /* aus der Klangerzeugung: nur vormerken */
int gd_flash_slot_load(int slot, uint8_t *buf, int cap);
int gd_flash_slot_name(int slot, char *name, int cap);
void gd_flash_note_last(uint32_t kind, uint32_t slot);  /* 1 Platz, 2 Klang-Satz: beim naechsten Start laden */
extern int gd_boot_set;
void gd_flash_poll(void);
int gd_flash_busy(void);                                /* 1: gd_state.user wartet noch aufs Sichern */

/* gd_presetpack.c: Preset-Paket im Nutzerspeicher, Aufspielen per SysEx */
void gd_pack_init(void);                                  /* Control-Task, nach gd_flash_load */
void gd_pack_sysex(const uint8_t *message, size_t bytes); /* Routing-Task: nur kopieren */
void gd_pack_poll(void);                                  /* Control-Task */

#endif
