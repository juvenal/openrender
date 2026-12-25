/**
 * Project: openRender
 *
 * File: display_sigterm.c
 *
 * Description:
 *   Spec 067 (T040, D3), a fixture display module for the capability report tests. Its initialiser raises SIGTERM, so the signal arrives while
 *   `orender --capabilities` loads the module: with no handler installed the process ends by the signal. (An addition to the fixtures
 *   tasks.md lists: a deterministic "signal during the query", with no sleep and no race.)
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <signal.h>

#include "orplugin.h"

OR_DECLARE_ABI_VERSION_SYMBOL(orDisplayAbiVersion, OR_ABI_VERSION(2, 0, 0))

__attribute__((constructor)) static void displaySigtermInit(void) {
    raise(SIGTERM);
}
