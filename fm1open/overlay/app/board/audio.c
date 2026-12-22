/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * Geaendert (2026-11-18 bis 2026-12-19, acidstefan) fuer GrooveDeck FM-1: rendert gd_render_block statt fm1_engine_render. */
#include "fm1_audio.h"
#include "fm1_gpio.h"
#include "fm1_engine_control.h"
#include "audio_output.h"
#include "gd_fm1open.h"
#include <string.h>

#define DMA_ALIGNED __attribute__((aligned(32)))
static int32_t receive[2][FM1_BLOCK_WORDS] DMA_ALIGNED;
static int32_t transmit[2][FM1_BLOCK_WORDS] DMA_ALIGNED;
static int32_t rendered[FM1_BLOCK_WORDS] DMA_ALIGNED;
static struct fm1_audio_stats statistics;
static uint32_t block_ticks, previous_tick;
static uint8_t initialized, previous_valid;
static volatile unsigned mute_depth;
/* Die Engine der Bibliothek hat keine Spuren (screen.c schaltet sie ab); ihr Aufruf stoesst nur den DSP-Worker auf
   Kern 1 an, der GrooveDeck rechnen laesst (groove_midi_clock). Ihr Ausgang wird verworfen. */
static int32_t engine_out[FM1_BLOCK_WORDS] DMA_ALIGNED;

static inline __attribute__((always_inline)) uint32_t elapsed(uint32_t start, uint32_t end)
{
    return end >= start ? end - start : end + FM1_AUDIO_TIMER_PERIOD + 1U - start;
}
/* Diagnose (screen.c): Takte je Block und vergangene Takte */
uint32_t gd_audio_block_ticks(void) { return block_ticks; }
FM1_AUDIO_CODE uint32_t gd_audio_now(void) { return FM1_AUDIO_TIMER_COUNT; }
FM1_AUDIO_CODE uint32_t gd_audio_since(uint32_t start) { return elapsed(start, FM1_AUDIO_TIMER_COUNT); }
/* No libc calls in the DMA commit window, including during Flash writes. */
static FM1_AUDIO_CODE void fm1_audio_copy(volatile int32_t *out, const int32_t *in)
{
    for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) out[i] = in[i];
    __asm__ volatile("csync" ::: "memory");
}
FM1_AUDIO_CODE __attribute__((interrupt(""))) void fm1_audio_irq(void)
{
    uint8_t pending = fm1_audio_pending();
    unsigned rx = pending & 1U;
    uint32_t start = FM1_AUDIO_TIMER_COUNT, interval, used;
    unsigned half, committed = 0;
    fm1_audio_ack(pending);
#if GD_EMU
    /* fm1-emulator: ohne Empfangskanal meldet der Interrupt nur den Sendekanal; Zeitpruefung entfaellt */
    rx = pending != 0; (void)interval;
    if (!rx || mute_depth) return;
#else
    if (!rx || mute_depth) return;
    if (!previous_valid) { previous_tick = start; previous_valid = 1; return; }
    interval = elapsed(previous_tick, start);
    if (interval < 80000U) { ++statistics.short_intervals; return; }
    previous_tick = start;
    if (interval < block_ticks - (block_ticks >> 3)) { ++statistics.short_intervals; return; }
    if (interval > block_ticks + (block_ticks >> 3)) { ++statistics.overruns; return; }
#endif
    half = fm1_audio_free_half();
    (void)fm1_engine_render(engine_out, FM1_BLOCK_FRAMES);   /* Kern 1 anstossen */
    /* GrooveDeck-Master (Flash-Code) nur, wenn die Bibliothek gerade keinen Flash-Zugriff faehrt: dann haelt sie
       ihren DSP an (gd_dsp_pause, beim Start aus ihrem Code ermittelt, screen.c). Unbekannt: Master im Control-Task. */
    if (gd_dsp_pause && *gd_dsp_pause == 0u) gd_irq_master();
    /* GrooveDeck-Block aus dem Ring (auf Kern 1 gerechnet); APP mischt USB/Bluetooth dazu. */
    if (gd_render_block(rendered) != 0) {
        ++statistics.overruns;
        return;
    }
    fm1_output_mix(rendered);
    uint32_t flags = fm1_audio_irq_save();
    if (fm1_audio_half_owned(half) &&
        (GD_EMU || elapsed(start, FM1_AUDIO_TIMER_COUNT) < block_ticks - (block_ticks >> 3))) {
        fm1_audio_copy(transmit[half], rendered);
        committed = fm1_audio_half_owned(half);
    }
    fm1_audio_irq_restore(flags);
    if (!committed) ++statistics.overruns;
    pending = fm1_audio_pending();
    if (pending) {
        fm1_audio_ack(pending);
        if (pending & 1U) ++statistics.overruns;
    }
    used = elapsed(start, FM1_AUDIO_TIMER_COUNT);
    if (used > statistics.peak_ticks) statistics.peak_ticks = used;
    ++statistics.blocks;
}
void fm1_audio_suspend(void)
{
    uint32_t flags = fm1_device_irq_save();
    if (mute_depth++ == 0) {
        for (unsigned half = 0; half < 2; ++half)
            for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) transmit[half][i] = 0;
        fm1_output_reset();
        fm1_device_fence();
    }
    fm1_device_irq_restore(flags);
}
void fm1_audio_resume(void)
{
    uint32_t flags = fm1_device_irq_save();
    if (mute_depth && --mute_depth == 0) previous_valid = 0;
    fm1_device_irq_restore(flags);
}
int fm1_audio_start(void)
{
    if (initialized) return 0;
    uint32_t clock = fm1_device_clock();
    if (!clock) return -1;
    block_ticks = (uint32_t)((uint64_t)clock * FM1_BLOCK_FRAMES / FM1_AUDIO_HARDWARE_RATE);
    if (!block_ticks) return -1;
    memset(receive, 0, sizeof receive);
    memset(transmit, 0, sizeof transmit);
    fm1_output_reset();
    FM1_ALNK_CON0 = 0; FM1_ALNK_CON1 = 0; FM1_ALNK_CON2 = 0; FM1_ALNK_CON3 = 0;
    FM1_AUDIO_PORT_ROUTE &= ~(3U << 6); /* fixed port C route */
    const uint32_t outputs = (1U << 0) | (1U << 1) | (1U << 2) | (1U << 6);
    FM1_PR(FM1_PC, FM1_OUT) |= outputs;
    FM1_PR(FM1_PC, FM1_DIE) |= 1U << 3;
    FM1_PR(FM1_PC, FM1_DIR) = (FM1_PR(FM1_PC, FM1_DIR) & ~outputs) | (1U << 3);
    FM1_PR(FM1_PC, FM1_PD) &= ~(1U << 3);
    FM1_PR(FM1_PC, FM1_PU) |= 1U << 3;
    FM1_AUDIO_CLOCK_SEL &= ~(15U << 8); /* 11.2896 MHz, 256 fs */
    FM1_ALNK_CON3 = 3U | (4U << 5);
    FM1_ALNK_CON0 = (1U << 8) | (1U << 7);
    FM1_ALNK_LEN = FM1_BLOCK_WORDS;
#if GD_EMU
    /* fm1-emulator: bildet nur die Ausgabe der Werks-Firmware nach (ohne Empfangskanal 0) */
    FM1_ALNK_ADR3 = (uint32_t)(uintptr_t)transmit;
    FM1_ALNK_CON1 = (1U << 12) | (1U << 14);
#else
    FM1_ALNK_ADR0 = (uint32_t)(uintptr_t)receive;
    FM1_ALNK_ADR3 = (uint32_t)(uintptr_t)transmit;
    FM1_ALNK_CON1 = 1U | (1U << 2) | (1U << 3) | (1U << 12) | (1U << 14);
#endif
    fm1_device_fence();
    fm1_device_irq_attach(FM1_AUDIO_IRQ, fm1_audio_irq, FM1_AUDIO_PRIORITY);
    FM1_ALNK_CON0 |= 1U << 11;
    initialized = 1;
    return 0;
}
void fm1_audio_stats_read(struct fm1_audio_stats *out)
{
    if (!out) return;
    uint32_t flags = fm1_device_irq_save();
    *out = statistics;
    fm1_device_irq_restore(flags);
}
