/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * GrooveDeck FM-1 auf FM1 Open - Bedienung und Display.
 * Ersetzt (seit 2026-11-18, acidstefan) die Oberflaeche von FM1 Open (app/screen.c). Die Bibliothek ruft groove_screen_init einmal und
 * groove_screen_control laufend aus dem Control-Task; von dort kommen Tasten, Regler, MASTER, Akku und LEDs
 * (SDK-Panel-API), gezeichnet wird mit gd_ui_draw in 16-Zeilen-Streifen; der Ton wird hier vorausgerechnet. */
#include "fm1.h"
#include "fm1_engine_control.h"
#include "fm1_device.h"
#include "instrument.h"
#include "gd_fm1open.h"
#include "gd/gd_math.h"
#include "gd/gd_fmt.h"
#include <string.h>

gd_app gd_state;
volatile int gd_ready;

/* Build.ps1 verlangt diese Funktionen der Bibliothek im fertigen Abbild (Bluetooth, Stimmung, Projekt).
   GrooveDeck ruft sie (noch) nicht auf; ohne Verweis entfernt der Linker sie. */
#if GD_EMU
/* Platz fuer Sprungumwege, nur in der Emulator-Fassung (tools/fm1_emu_ufw.py): Gleitkomma-Vergleiche mit weitem
   Sprung (FF4x .. 0x80) kennt der fm1-emulator nicht, die kurze Form schon. */
__attribute__((noinline, used, aligned(4))) void gd_emu_tramp(void)
{
    __asm__ volatile(".balign 4\n\t.fill 160, 4, 0x52544447");
}
/* dasselbe fuer Code im internen RAM (GD_HOT): ein weiter Sprung reicht nicht vom RAM in den Flash */
__attribute__((noinline, used, aligned(4), section(".volatile_ram_code"))) void gd_emu_tramp_ram(void)
{
    __asm__ volatile(".balign 4\n\t.fill 48, 4, 0x52544447");
}
#endif
static const void *const volatile keep_runtime[] = {
#if GD_EMU
    (const void *)gd_emu_tramp, (const void *)gd_emu_tramp_ram,
#endif
    (const void *)fm1_ble_set_role, (const void *)fm1_ble_scan, (const void *)fm1_ble_connect,
    (const void *)fm1_ble_disconnect, (const void *)fm1_ble_get_status, (const void *)fm1_ble_get_device,
    (const void *)fm1_ble_forget_bonds, (const void *)fm1_bluetooth_configure, (const void *)fm1_bluetooth_get_status,
    (const void *)groove_tuning_capture, (const void *)groove_tuning_apply, (const void *)groove_project_apply_edit, (const void *)fm1_engine_output_level,
    (const void *)groove_audio_stats, /* haelt fm1_master_gain (SRAM-Pruefung) */
};

/* ------------------------------------------------------------------ Audio
   Gerechnet wird im Control-Task (Programmcode im Flash, wie die uebrige App), nicht im Audio-Interrupt:
   waehrend Flash-Schreibvorgaengen darf der Interrupt nur Code aus dem internen RAM ausfuehren. Der Interrupt
   (gd_render_block, im RAM) holt nur fertige Bloecke aus einem Ring; ist er leer, gibt es Stille. */
#if GD_SPLIT
#define GD_RING 8u                      /* Platz im Ring (Master im Interrupt haelt nur 2 bereit; 8 fuer TASK) */
#else
#define GD_RING 16u                     /* Platz im Ring */
#endif
/* Vorlauf: so viele Bloecke haelt Kern 1 bereit = Verzoegerung Taste -> Ton (4 x 2,9 ms = 11,6 ms). Kern 1 liefert
   im Blocktakt; ein ausgelassener Durchlauf wird mit zwei Bloecken im naechsten aufgeholt. */
#define GD_FILL 4u
static int32_t ring[GD_RING][FM1_BLOCK_WORDS] __attribute__((aligned(32)));
static volatile unsigned ring_w, ring_r;
volatile uint32_t gd_underruns;
static float au_l[FM1_BLOCK_FRAMES], au_r[FM1_BLOCK_FRAMES];
#ifndef GD_HALF_RATE
#define GD_HALF_RATE 0
#endif
#if GD_HALF_RATE
/* Die Engine rechnet mit halber Abtastrate (22,05 kHz); hier 2x hochrechnen. Zwischenwert per 4-Punkt-Interpolation
   (-a + 9b + 9c - d) / 16, ein Sample Verzoegerung. Halbiert die Rechenzeit - mit voller Rate kommt der FM-1 beim
   Abspielen dichter Patterns nicht hinterher. */
#define GD_ENGINE_RATE ((float)FM1_SAMPLE_RATE * 0.5f)
static float hz_l[3], hz_r[3];
static void upsample2(float *io, float *z)
{
    float in[FM1_BLOCK_FRAMES / 2];
    unsigned i;
    for (i = 0; i < FM1_BLOCK_FRAMES / 2; ++i) in[i] = io[i];
    for (i = 0; i < FM1_BLOCK_FRAMES / 2; ++i) {
        const float x = in[i];
        io[2 * i] = z[1];
        io[2 * i + 1] = (9.0f * (z[1] + z[2]) - z[0] - x) * (1.0f / 16.0f);
        z[0] = z[1]; z[1] = z[2]; z[2] = x;
    }
}
#else
#define GD_ENGINE_RATE ((float)FM1_SAMPLE_RATE)
#endif

/* Laeuft im Audio-Interrupt, auch waehrend Flash-Zugriffen: nur SRAM-Code und RAM-Daten. Ueber volatile kopieren,
   sonst macht der Compiler aus den Schleifen memset/memcpy-Aufrufe - die liegen im Flash (Absturz beim Start). */
FM1_AUDIO_CODE int gd_render_block(int32_t *out_)
{
    volatile int32_t *out = out_;
    unsigned i;
    if (ring_r == ring_w) {
        for (i = 0; i < FM1_BLOCK_WORDS; ++i) out[i] = 0;
        ++gd_underruns;
        return 0;
    }
    {
        const volatile int32_t *src = ring[ring_r % GD_RING];
        for (i = 0; i < FM1_BLOCK_WORDS; ++i) out[i] = src[i];
    }
    ring_r = ring_r + 1u;
    return 0;
}

static inline float soft_clip(float x)
{
    const float ax = gd_absf(x);
    if (ax <= 0.8f) return x;
    {
        const float y = 0.8f + 0.2f * gd_tanh((ax - 0.8f) * 5.0f);
        return x < 0.0f ? -y : y;
    }
}

/* Klangerzeugung auf dem zweiten Kern. Der Audio-Interrupt (Kern 0) stoesst mit fm1_engine_render den DSP-Worker
   der Bibliothek auf Kern 1 an; der ruft je Block groove_midi_clock (midi_router.c) und damit gd_core1_render.
   Dort wird der Ring nachgefuellt. Kern 0 behaelt Bedienung, Display, MIDI und Flash; die Klangerzeugung kann vom
   Zeichnen nicht mehr ausgebremst werden. Waehrend Flash-Schreibvorgaengen ueberspringt die Bibliothek den Worker
   (dann laeuft der Ring leer - deshalb wird beim Abspielen nicht gespeichert, siehe project.c). */
static volatile int gd_hold, gd_in_render;
volatile uint32_t gd_core1_blocks;
/* Diagnose: Rechenzeit je Block auf Kern 1 (Audio-Timer-Takte) */
static volatile uint32_t gd_c1_sum, gd_c1_n, gd_c1_max, gd_c1_busy;

__attribute__((unused)) static void render_one_block(void)
{
    int32_t *dst = ring[ring_w % GD_RING];
    unsigned i;
#if GD_HALF_RATE
    gd_app_audio(&gd_state, au_l, au_r, FM1_BLOCK_FRAMES / 2);
    upsample2(au_l, hz_l);
    upsample2(au_r, hz_r);
#else
    gd_app_audio(&gd_state, au_l, au_r, FM1_BLOCK_FRAMES);
#endif
    for (i = 0; i < FM1_BLOCK_FRAMES; ++i) {
        dst[2 * i] = (int32_t)(gd_clampf(soft_clip(au_l[i]), -1.0f, 1.0f) * 8388607.0f);
        dst[2 * i + 1] = (int32_t)(gd_clampf(soft_clip(au_r[i]), -1.0f, 1.0f) * 8388607.0f);
    }
    __asm__ volatile("csync" ::: "memory");
    ring_w = ring_w + 1u;
}

#ifndef GD_SPLIT
#define GD_SPLIT 0
#endif
#if GD_SPLIT
/* Zwei-Kern-Pipeline: Kern 1 rechnet Sequencer und Stimmen in Bus-Bloecke zu GD_BLK Samples
   (gd_app_audio_voices, im DSP-Worker der Bibliothek), Kern 0 im Control-Task Master, Effekte und Soundgoodizer
   (gd_engine_render_master, master_pump). Ergebnis gleich wie gd_app_audio.
   Der Master laeuft bewusst nicht im Audio-Interrupt (owner 0): den ruft die Bibliothek nur, wenn Kern 1 seinen
   Durchlauf beendet hat - eine Rechenspitze auf Kern 1 haette dann auch Kern 0 ausgebremst (am Geraet gemessen:
   46 Aussetzer/s). Der Control-Task laeuft unabhaengig davon, ein groesserer Ausgabepuffer faengt sein Raster ab. */
#define GD_OUT_FILL 6u   /* Ausgabe-Vorlauf (6 x 2,9 ms): Control-Task-Raster und Zeichnen ueberbruecken */
#define GD_VPB (FM1_BLOCK_FRAMES / GD_BLK)   /* Bus-Bloecke je Audioblock */
#define GD_VQ (4u * GD_VPB)                   /* Vorlauf der Stimmen: 4 Audiobloecke (Rechenspitzen auffangen) */
static gd_bus vq[GD_VQ];
static volatile unsigned vq_w, vq_r;
static float m_l[FM1_BLOCK_FRAMES], m_r[FM1_BLOCK_FRAMES];
static volatile uint32_t gd_c0_sum, gd_c0_n, gd_c0_max, gd_job_max, gd_vstall, gd_c1_idle, gd_shed_n;

#if defined(GD_MESS) && GD_MESS
/* Messfassung (install.ps1 -Mess, installer-mess.html): dieselbe Rechenschleife im RAM und im Flash, dazu Lesen aus dem
   Flash (Zeile fuer Zeile) - einmal je Sekunde auf Kern 1, waehrend beide Kerne arbeiten */
static volatile uint32_t gd_mx, gd_mb[3];
static volatile float gd_msink;
#define MESS_LOOP { float a = 0.3f, b = 0.0f; int i; GD_COMPACT for (i = 0; i < 256; ++i) { b += a * 0.01f; a = a * 0.99f - b * 0.02f; b *= 0.999f; } gd_msink = a + b; }
__attribute__((noinline)) GD_HOT static void mess_ram(void) MESS_LOOP
__attribute__((noinline)) static void mess_flash(void) MESS_LOOP
GD_HOT static void mess_bench(void)
{
    static uint32_t last;
    const uint32_t ms = fm1_millis();
    uint32_t t; int i;
    if (ms - last < 1000u) return;
    last = ms;
    t = gd_audio_now(); mess_ram(); gd_mb[0] = gd_audio_since(t);
    t = gd_audio_now(); mess_flash(); gd_mb[1] = gd_audio_since(t);
    t = gd_audio_now(); for (i = 0; i < 128; ++i) (void)*(const volatile uint8_t *)(0x2030000u + 32u * (unsigned)i); gd_mb[2] = gd_audio_since(t);
}
#endif

/* Kern 1 (owner 1): Stimmen-Vorlauf auffuellen */
void gd_core1_render(void)
{
    unsigned n = 0;
    if (!gd_ready || gd_hold) return;
    gd_in_render = 1;
    __asm__ volatile("csync" ::: "memory");
    if (!gd_hold) {
#if GD_DIAG
        const uint32_t t0 = gd_audio_now(), ms0 = fm1_millis();
        if (vq_w - vq_r >= GD_VQ) ++gd_c1_idle;   /* Diagnose Z: Vorrat voll, Kern 1 hat nichts zu tun */
#endif
        /* Vorlauf ganz auffuellen: im Normalfall ein Block, nach einer Rechenspitze (ausgelassener Durchlauf) mehrere
           am Stueck - so wird der Rueckstand wieder aufgeholt. */
        while (vq_w - vq_r < GD_VQ) {
            const uint32_t c0 = gd_audio_now();
            /* will die Bibliothek den Flash beschreiben, sofort raus: sie wartet, bis dieser Durchlauf endet */
            if ((gd_dsp_pause && *gd_dsp_pause) || gd_hold) break;
            {   /* Ueberlastschutz: wird der Vorrat knapp, blendet die Engine unauffaellige Stimmen aus (gd_dsp.c
                   shed_part) - lieber eine gekuerzte Fahne als ein Aussetzer */
                const unsigned fill = vq_w - vq_r;
                int sh = gd_state.eng.shed;
                /* Stufe 1 schon bei zwei fehlenden Bloecken, Stufe 2 kurz vor dem Aussetzer (zu fruehes Eingreifen
                   schneidet hoerbar Fahnen ab, obwohl Kern 1 nur kurz hinterherhinkt) */
                if (fill < GD_VPB + GD_VPB / 2u) sh = 3;   /* Notstufe */
                else if (fill < 2u * GD_VPB) sh = 2;   /* 5,8 ms Vorrat: das Ausblenden dauert selbst ~5 ms */
                else if (fill >= 3u * GD_VPB) sh = 0;
                gd_state.eng.shed = sh;
                if (sh) ++gd_shed_n;
            }
            {   /* Takt halten: jeder Aussetzer hat einen Block Zeit gekostet. Der Sequencer ueberspringt sie, ohne Klang
                   zu rechnen - auch bei Dauerlast bleibt die Musik so in der Zeit der Audio-Uhr */
                static uint32_t seen;
                const uint32_t u = gd_underruns, lost = u - seen;
                seen = u;
                if (lost && lost < 64u && gd_state.seq.playing) gd_app_audio_voices(&gd_state, 0, (int)lost * FM1_BLOCK_FRAMES);
            }
            gd_app_audio_voices(&gd_state, &vq[vq_w % GD_VQ], GD_BLK);
            __asm__ volatile("csync" ::: "memory");
            vq_w = vq_w + 1u;
            ++n;
            gd_c1_busy += gd_audio_since(c0);   /* Auslastung von Kern 1 (Anzeige beim Spielen) */
#if defined(GD_MESS) && GD_MESS
            { const uint32_t u = gd_audio_since(c0); if (u > gd_mx) gd_mx = u; }
            mess_bench();
#endif
        }
#if GD_DIAG
        if (n) {   /* Diagnose: Takte je Audioblock */
            const uint32_t used = gd_audio_since(t0) * GD_VPB / n, ms = fm1_millis() - ms0;
            if (ms > gd_job_max) gd_job_max = ms;   /* Diagnose J in ms (der Audio-Timer laeuft nach ~3,4 Bloecken um) */
            gd_c1_sum += used; ++gd_c1_n;
            if (used > gd_c1_max) gd_c1_max = used;
        }
#endif
    }
    ++gd_core1_blocks;
    __asm__ volatile("csync" ::: "memory");
    gd_in_render = 0;
}

/* owner 0 kommt direkt nach jedem neuen Auftrag an Kern 1: zaehlt die Auftraege (Diagnose P) */
static volatile uint32_t gd_posts;
void gd_core0_render(void) { ++gd_posts; }

/* Ein Ausgabeblock aus fertigen Stimmen: Master, Effekte, Soundgoodizer (Kern 0) */
static void master_block(void)
{
#if GD_DIAG
    const uint32_t t0 = gd_audio_now();
    uint32_t used;
#endif
    int32_t *dst = ring[ring_w % GD_RING];
    unsigned k, i;
    for (k = 0; k < GD_VPB; ++k) {
        float *l = m_l + k * GD_BLK, *r = m_r + k * GD_BLK;
        for (i = 0; i < GD_BLK; ++i) l[i] = r[i] = 0.0f;
        gd_engine_render_master(&gd_state.eng, &vq[vq_r % GD_VQ], l, r);
        __asm__ volatile("csync" ::: "memory");
        vq_r = vq_r + 1u;
    }
    for (i = 0; i < FM1_BLOCK_FRAMES; ++i) {
        dst[2 * i] = (int32_t)(gd_clampf(soft_clip(m_l[i]), -1.0f, 1.0f) * 8388607.0f);
        dst[2 * i + 1] = (int32_t)(gd_clampf(soft_clip(m_r[i]), -1.0f, 1.0f) * 8388607.0f);
    }
    __asm__ volatile("csync" ::: "memory");
    ring_w = ring_w + 1u;
#if GD_DIAG
    used = gd_audio_since(t0);
    gd_c0_sum += used; ++gd_c0_n;
    if (used > gd_c0_max) gd_c0_max = used;
#endif
}

/* Wie Felucca/SLOOP: der Master laeuft im Audio-Interrupt, jeden Block zur festen Zeit - kein Task-Raster, kein
   Zeichnen dazwischen. Normal ein Block (der Ring haelt einen in Reserve), zwei nur wenn er leer ist. */
#define GD_IRQ_FILL 2u
volatile uint32_t *volatile gd_dsp_pause;
void gd_irq_master(void)
{
    unsigned b = 0;
    if (!gd_ready || gd_hold) return;
    while (ring_w - ring_r < GD_IRQ_FILL && b < (ring_w == ring_r ? 2u : 1u)) {
        if (vq_w - vq_r < GD_VPB) { ++gd_vstall; break; }   /* Diagnose V: Stimmen fehlen */
        master_block();
        ++b;
    }
}

/* Adresse des Pausenschalters aus dem Code der Bibliothek (festgenagelte SDK-Version): fm1_engine_render ruft eine
   Funktion, die als Erstes  csync; r11 = <basis>; r1 = [r11+336]  ausfuehrt (= control_hold). Nur wenn das Muster
   genau passt; sonst bleibt der Master im Control-Task. */
GD_COLD static volatile uint32_t *find_dsp_pause(void)
{
    const uint8_t *p = (const uint8_t *)(uintptr_t)&fm1_engine_render, *q;
    uint32_t rel, base, addr;
    if (p[14] != 0x80 || p[15] != 0xff) return 0;
    rel = p[16] | (uint32_t)p[17] << 8 | (uint32_t)p[18] << 16 | (uint32_t)p[19] << 24;
    q = p + 14 + 6 + (int32_t)rel;
    if (q[0] != 0x7b || q[1] != 0x04 || q[2] != 0x20 || q[3] != 0x00 || q[4] != 0xcb || q[5] != 0xff ||
        q[10] != 0xd1 || q[11] != 0xec || q[12] != 0xb0 || q[13] != 0x15) return 0;
    base = q[6] | (uint32_t)q[7] << 8 | (uint32_t)q[8] << 16 | (uint32_t)q[9] << 24;
    addr = base + 336u;
    if (addr < 0x01c00000u || addr >= 0x01c80000u || (addr & 3u)) return 0;
    return (volatile uint32_t *)(uintptr_t)addr;
}

/* Kern 0, Control-Task: nur wenn der Pausenschalter unbekannt ist (hoechstens 8 ms je Aufruf) */
static void master_pump(void)
{
    const uint32_t ms0 = fm1_millis();
    if (!gd_ready || gd_hold || gd_dsp_pause) return;
    if (ring_w - ring_r < GD_OUT_FILL && vq_w - vq_r < GD_VPB) ++gd_vstall;   /* Diagnose V: Stimmen fehlen */
    while (ring_w - ring_r < GD_OUT_FILL && vq_w - vq_r >= GD_VPB && fm1_millis() - ms0 < 8u) master_block();
}
#else
void gd_core0_render(void) {}
volatile uint32_t *volatile gd_dsp_pause;
void gd_irq_master(void) {}
static void master_pump(void) {}
/* Kern 1, einmal je Audioblock. Normal ein Block; nach dem Start oder einer Pause bis zu zwei (Ring auffuellen). */
void gd_core1_render(void)
{
    unsigned n = 0;
    if (!gd_ready || gd_hold) return;
    gd_in_render = 1;
    __asm__ volatile("csync" ::: "memory");
    if (!gd_hold)
        while (ring_w - ring_r < GD_FILL && n++ < 2u) {
            const uint32_t t0 = gd_audio_now(); uint32_t used;
            render_one_block();
            used = gd_audio_since(t0);
            gd_c1_sum += used; ++gd_c1_n;
            if (used > gd_c1_max) gd_c1_max = used;
        }
    ++gd_core1_blocks;
    __asm__ volatile("csync" ::: "memory");
    gd_in_render = 0;
}

#endif

/* Kern 0: Klangerzeugung kurz anhalten, um gd_state von hier aus zu aendern (Preset-Paket). */
void gd_render_hold(int on)
{
    gd_hold = on;
    __asm__ volatile("csync" ::: "memory");
    if (on) while (gd_in_render) __asm__ volatile("csync" ::: "memory");
}

/* ------------------------------------------------------------------ Bedienung */
/* SDK-Reihenfolge der Buttons (Bit 0..13) und Drehgeber (0..6) auf GrooveDeck */
static const uint8_t btn_map[14] = { GB_OCTDN, GB_OCTUP, GB_FX, GB_SEL, GB_ENV, GB_LFO, GB_EDIT, GB_GLO,
                                     GB_HOME, GB_SAVE, GB_ARP, GB_SEQ, GB_PLAY, GB_REC };
static const uint8_t enc_map[7] = { GE_SELECT, GE_ALGO, GE_K1, GE_K2, GE_K3, GE_K4, GE_PRESETS };

static uint32_t prev_keys, prev_buttons, last_ms, last_draw, last_bat, last_led;
static int knob_sent = -1000, drawn_stamp = -1, drawn_step = -2;

/* ------------------------------------------------------------------ Display */
static uint16_t strip[16 * GD_LCD_W];
static uint32_t strip_sum[GD_LCD_H / 16];
static int strips_valid;

static uint32_t strip_hash(void)
{
    uint32_t h = 2166136261u;
    unsigned i;
    for (i = 0; i < 16u * GD_LCD_W; ++i) h = (h ^ strip[i]) * 16777619u;
    return h;
}

/* Das Bild entsteht in 16-Pixel-Streifen; jeder Streifen rechnet die ganze Oberflaeche (gd_ui_draw) und schickt
   nur Geaendertes. Mit der Zwei-Kern-Pipeline zeichnet ein Control-Aufruf hoechstens GD_DRAW_STRIPS Streifen, damit
   der Master (master_pump) regelmaessig drankommt - ein ganzes Bild am Stueck dauerte laenger als der
   Ausgabepuffer (am Geraet: Aussetzer, um so mehr, je oefter neu gezeichnet wird). */
#if GD_SPLIT
#define GD_DRAW_STRIPS 3
#else
#define GD_DRAW_STRIPS (GD_LCD_H / 16)
#endif
static int draw_y = -1;   /* naechster Streifen des laufenden Bildes, -1 = kein Bild in Arbeit */

static void draw_strips(int max)
{
    while (draw_y >= 0 && max-- > 0) {
        gd_canvas c;
        uint32_t h;
        const int y0 = draw_y;
        c.px = strip; c.y0 = y0; c.h = 16;
        gd_ui_draw(&gd_state, &c);
        h = strip_hash();
        draw_y = y0 + 16 >= GD_LCD_H ? -1 : y0 + 16;
        if (!strips_valid || strip_sum[y0 / 16] != h) {   /* unveraenderte Streifen nicht senden */
            strip_sum[y0 / 16] = h;
            if (fm1_screen_blit(0, (unsigned)y0, GD_LCD_W, 16, strip, sizeof strip / sizeof strip[0]) != 0) {
                strips_valid = 0;
                draw_y = -1;
                return;
            }
        }
        if (draw_y < 0) strips_valid = 1;
        master_pump();
    }
}


GD_COLD static void update_leds(uint32_t now)
{
    uint8_t keys[GD_KEYS], btn[GB_COUNT], green;
    unsigned i;
    gd_leds_compute(&gd_state, now, keys, btn, &green);
    for (i = 0; i < 14; ++i) gd_led_level(i, btn[btn_map[i]]);
    for (i = 0; i < GD_KEYS; ++i) gd_led_level(14 + i, keys[i]);
    gd_led_green(green);
}

GD_COLD void groove_screen_init(void)
{
    unsigned i;
    for (i = 0; i < sizeof keep_runtime / sizeof keep_runtime[0]; ++i) if (!keep_runtime[i]) return;
    /* Die FM1-Open-Bibliothek legt beim Start ihre 8 Groove-Spuren an (DX7, 303, 808 ... ca. 70 KB Heap).
       GrooveDeck nutzt sie nicht; ohne Freigabe passt danach der Bluetooth-Stack nicht mehr in den Heap,
       task_create("btstack") scheitert und die Bibliothek loest einen Chip-Reset aus (Reset-Schleife). */
    for (i = 0; i < GROOVE_TRACKS; ++i) (void)groove_track_role_set(i, GROOVE_TRACK_OFF);
    fm1_controls_init();
    fm1_screen_init();
    gd_app_init(&gd_state, GD_ENGINE_RATE);
    gd_flash_load();
    gd_pack_init();
    gd_state.save_hook = gd_flash_save_hook;
    for (i = 0; i < 41; ++i) gd_led_level(i, 0);
    gd_led_green(0);
    prev_keys = prev_buttons = 0;
    last_ms = last_draw = last_bat = last_led = fm1_millis();
    strips_valid = 0;
    ring_w = ring_r = 0;
#if GD_SPLIT
    gd_dsp_pause = find_dsp_pause();
#endif
    __asm__ volatile("csync" ::: "memory");
    gd_ready = 1;
}

/* Bedienteil-Spiegel: jede Eingabe zusaetzlich per USB-MIDI auf Kanal 16 (fuer das Browser-Bedienfeld, web/):
   Note 0-26 = Taste, Note 32+n = Button n (GB_*), CC 1+n = Drehregler n relativ (1..63 / 65..127), CC 8 = MASTER */
GD_COLD static void mirror(uint8_t status, unsigned d1, unsigned d2)
{
    uint8_t m[3];
    if (!(fm1_midi_ready_ports() & (1u << FM1_MIDI_USB))) return;
    m[0] = status; m[1] = (uint8_t)(d1 & 0x7Fu); m[2] = (uint8_t)(d2 & 0x7Fu);
    (void)fm1_midi_send_port(FM1_MIDI_USB, m, sizeof m);
}

GD_COLD void groove_screen_control(void)
{
    struct fm1_controls in;
    const uint32_t now = fm1_millis();
    uint32_t diff;
    unsigned i;
    if (!gd_ready) return;
    fm1_controls_read(&in);

    diff = in.buttons ^ prev_buttons;
    for (i = 0; i < 14; ++i)
        if ((diff >> i) & 1u) {
            const unsigned down = (in.buttons >> i) & 1u;
            gd_app_post_button(&gd_state, btn_map[i], (int)down);
            mirror(down ? 0x9F : 0x8F, 32u + (unsigned)btn_map[i], down ? 127u : 0u);
        }
    prev_buttons = in.buttons;
    diff = in.keys ^ prev_keys;
    for (i = 0; i < GD_KEYS; ++i)
        if ((diff >> i) & 1u) {
            const unsigned down = (in.keys >> i) & 1u;
            gd_app_post_key(&gd_state, (int)i, (int)down);
            mirror(down ? 0x9F : 0x8F, i, down ? 100u : 0u);
        }
    prev_keys = in.keys;
    for (i = 0; i < 7; ++i)
        if (in.encoders[i]) {
            const int d = in.encoders[i] > 63 ? 63 : in.encoders[i] < -63 ? -63 : in.encoders[i];
            gd_app_post_encoder(&gd_state, enc_map[i], in.encoders[i]);
            mirror(0xBF, 1u + (unsigned)enc_map[i], (unsigned)(d & 0x7F));
        }

    /* MASTER: Rauschen unter 4/1023 ignorieren */
    if ((int)in.knob - knob_sent > 3 || knob_sent - (int)in.knob > 3) {
        knob_sent = in.knob;
        gd_app_post_master(&gd_state, (float)in.knob / 1023.0f);
        mirror(0xBF, 8u, (unsigned)in.knob >> 3);
    }

    /* Akku alle 2 s: PB1 ueber Spannungsteiler. Annahme (noch am Geraet zu pruefen): Teiler 1:2, Referenz 3,3 V;
       0 % bei 3,40 V, 100 % bei 4,15 V. USB angeschlossen = laedt. */
    if (now - last_bat >= 2000u) {
        const int mv = (int)in.battery * 6600 / 1023;
        last_bat = now;
        gd_app_set_battery(&gd_state, gd_clampi((mv - 3400) * 100 / (4150 - 3400), 0, 100), fm1_device_usb_connected() ? 1 : 0);
    }

    gd_app_tick(&gd_state, (int)(now - last_ms));
    last_ms = now;
    master_pump();
#if GD_DIAG
    {   /* jede Sekunde: U Aussetzer, C Kern-1-Aufrufe, I Audio-Interrupts mit Block, O/S Ueberlauf/zu kurz,
           L mittlere/hoechste Last von Kern 1 in % eines Blocks */
        static uint32_t d_ms, d_u, d_c, d_b, d_o, d_s;
        if (now - d_ms >= 1000u) {
            struct fm1_audio_stats st; char m[48];
            const uint32_t bt = gd_audio_block_ticks(), n = gd_c1_n, sum = gd_c1_sum, mx = gd_c1_max;
            fm1_audio_stats_read(&st);
            gd_c1_sum = gd_c1_n = gd_c1_max = 0;
#if GD_SPLIT
            const uint32_t n0 = gd_c0_n, s0 = gd_c0_sum, jm = gd_job_max, vs = gd_vstall, zi = gd_c1_idle,
                           busy = gd_c1_busy, blocks = st.blocks - d_b, sh = gd_shed_n;
            gd_c0_sum = gd_c0_n = gd_c0_max = 0; gd_job_max = 0; gd_vstall = 0; gd_c1_idle = 0; gd_c1_busy = 0; gd_shed_n = 0;
#endif
            {
                const int lavg = (int)(n && bt ? (uint32_t)((uint64_t)sum * 100u / ((uint64_t)n * bt)) : 0u);
                const int lmax = (int)(bt ? (uint32_t)((uint64_t)mx * 100u / bt) : 0u);
#if GD_SPLIT
                /* V Kern 0 wartet auf Stimmen (Kern 1 zu langsam), Z Kern 1 ohne Arbeit (Kern 0 zu langsam),
                   S Anteil der Bus-Bloecke mit Ueberlastschutz in % */
                (void)lmax; (void)lavg; (void)jm;
                gd_snprintf(m, sizeof m, "U%d C%d V%d Z%d L%d M%d S%d",
                            (int)(gd_underruns - d_u), (int)(gd_core1_blocks - d_c), (int)vs, (int)zi,
                            (int)(blocks && bt ? (uint32_t)((uint64_t)busy * 100u / ((uint64_t)blocks * bt)) : 0u),
                            (int)(n0 && bt ? (uint32_t)((uint64_t)s0 * 100u / ((uint64_t)n0 * bt)) : 0u),
                            (int)(blocks ? sh * 100u / (blocks * GD_VPB) : 0u));
#else
                gd_snprintf(m, sizeof m, "U%d C%d I%d O%d S%d L%d/%d", (int)(gd_underruns - d_u),
                            (int)(gd_core1_blocks - d_c), (int)(st.blocks - d_b), (int)(st.overruns - d_o),
                            (int)(st.short_intervals - d_s), lavg, lmax);
#endif
            }
            gd_app_message(&gd_state, m);
            d_ms = now; d_u = gd_underruns; d_c = gd_core1_blocks; d_b = st.blocks; d_o = st.overruns; d_s = st.short_intervals;
        }
    }
#else
    {   /* beim Spielen: Aussetzer und Anteil der Bloecke mit Ueberlastschutz je Sekunde melden, nur wenn sie vorkommen */
        static uint32_t d_ms, d_u;
        if (now - d_ms >= 1000u) {
            const uint32_t u = gd_underruns - d_u, sh = gd_shed_n, busy = gd_c1_busy;
            /* Last von Kern 1 in % (Takte der Stimmen-Berechnung je Sekunde / Takte einer Sekunde) */
            const float full = (float)gd_audio_block_ticks() * (GD_ENGINE_RATE / (float)FM1_BLOCK_FRAMES);
            const int load = full > 0.0f ? (int)(100.0f * (float)busy / full) : 0;
            char m[40];
            gd_shed_n = 0; gd_c1_busy = 0; d_u = gd_underruns; d_ms = now;
            /* K1 Last gesamt, davon D Drums, B Bass, L Lead (alles % von Kern 1), A Aussetzer/s, S Schutz % */
            if ((u || sh || load >= 80) && gd_state.seq.playing) {
                const float pc = full > 0.0f ? 100.0f / full : 0.0f;
                const uint32_t *pf = gd_state.eng.prof;
                gd_snprintf(m, sizeof m, "K1 %d D%d B%d L%d A%d S%d", load, (int)(pc * (float)pf[0]), (int)(pc * (float)pf[1]),
                            (int)(pc * (float)pf[2]), (int)u, (int)(sh * 100u / (uint32_t)(GD_ENGINE_RATE / GD_BLK)));
                gd_app_message(&gd_state, m);
            }
#if defined(GD_MESS) && GD_MESS
            if (gd_state.seq.playing && full > 0.0f) {   /* drei Zeilen im Wechsel, je zwei Sekunden */
                static unsigned line;
                const uint32_t *mt = gd_state.eng.mt, *mn = gd_state.eng.mn, *pf = gd_state.eng.prof;
                const float pc = 100.0f / full, bl = 10.0f * (float)GD_BLK / (float)GD_ENGINE_RATE, ns = 1e9f / full;
                if ((line & 7u) < 2u) {}
                else if ((line & 7u) < 4u) gd_snprintf(m, sizeof m, "1: %d %d %d REST %d", (int)(pc * (float)mt[0]), (int)(pc * (float)mt[1]), (int)(pc * (float)mt[2]),
                                                       (int)(pc * ((float)pf[0] - (float)mt[0] - (float)mt[1] - (float)mt[2])));
                else if ((line & 7u) < 6u) gd_snprintf(m, sizeof m, "2: %d %d %d MAX %d", (int)(bl * (float)mn[0]), (int)(bl * (float)mn[1]), (int)(bl * (float)mn[2]),
                                                       (int)(pc * (float)gd_mx * (float)GD_ENGINE_RATE / (float)GD_BLK));
                else gd_snprintf(m, sizeof m, "3: %d %d %d", (int)(ns * (float)gd_mb[0] / 256.0f), (int)(ns * (float)gd_mb[1] / 256.0f), (int)(ns * (float)gd_mb[2] / 128.0f));
                if (line & 6u) gd_app_message(&gd_state, m);
                ++line; gd_mx = 0;
            }
            memset(gd_state.eng.mt, 0, sizeof gd_state.eng.mt); memset(gd_state.eng.mn, 0, sizeof gd_state.eng.mn);
#endif
            memset(gd_state.eng.prof, 0, sizeof gd_state.eng.prof);
        }
    }
#endif
    gd_midi_poll();
    gd_flash_poll();
    gd_pack_poll();

    if (now - last_led >= 5u) { last_led = now; update_leds(now); }
    /* Mixer (HOME Seite 2): Pegelanzeige laufend neu zeichnen (~15 Bilder/s) */
    if (draw_y < 0 && ((int)gd_state.uiStamp != drawn_stamp || gd_state.seq.currentStep != drawn_step ||
                       (gd_state.page == PG_HOME && gd_state.sub == 1 && now - last_draw >= 66u)) &&
        now - last_draw >= 40u) {
        drawn_stamp = (int)gd_state.uiStamp;
        drawn_step = gd_state.seq.currentStep;
        last_draw = now;
        draw_y = 0;
    }
    draw_strips(GD_DRAW_STRIPS);
    master_pump();
}

/* Von der Bibliothek erwartet; GrooveDeck nutzt dafuer eigene Wege */
void groove_screen_tap(uint32_t now) { (void)now; }
GD_COLD void groove_screen_mmc(unsigned command)
{
    /* MIDI Machine Control: 1 Stop, 2 Play, 3 Deferred Play */
    if (command == 1u && gd_state.seq.playing) { gd_app_post_button(&gd_state, GB_PLAY, 1); gd_app_post_button(&gd_state, GB_PLAY, 0); }
    if ((command == 2u || command == 3u) && !gd_state.seq.playing) { gd_app_post_button(&gd_state, GB_PLAY, 1); gd_app_post_button(&gd_state, GB_PLAY, 0); }
}
