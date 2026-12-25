/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * GrooveDeck, Versuch (Zweig exp-groove): Bearbeitungsfunktionen der FM1-Open-Groovebox, die GrooveDeck nicht benutzt,
 * durch leere eigene ersetzen. Der Linker nimmt die erste Definition (--allow-multiple-definition) und laesst die
 * der Bibliothek samt ihrer Unterfunktionen weg; die Bibliotheksdatei selbst bleibt unveraendert.
 * NICHT ersetzen: groove_track_role_set und groove_project_capture (geben beim Start ~70 KB Heap frei) und alles,
 * was fm1_app_init beim Start aufruft. */
#include "instrument.h"

__attribute__((used)) int groove_project_apply_edit(const struct groove_project *p, unsigned operation)
{
    (void)p; (void)operation;
    return -1;   /* abgelehnt: M-VAVE-Projekte lassen sich mit GrooveDeck nicht bearbeiten */
}

/* Bearbeitungsschlange und Pruefsumme der Workbench */
__attribute__((used)) void groove_edit_poll(void) { }
__attribute__((used)) void groove_edit_checkpoint(unsigned operation) { (void)operation; }
