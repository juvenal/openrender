/**
 * Project: openRender
 *
 * File: display_noisy.c
 *
 * Description:
 *   Spec 067 (T040), a fixture display module for the capability report tests.
 *   A display whose initialiser prints on standard output (D12). It has a valid version, so the report lists it; what it prints
 *   must reach standard error and never the JSON on standard output.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <stdio.h>

#include "orplugin.h"

OR_DECLARE_ABI_VERSION_SYMBOL(orDisplayAbiVersion, OR_ABI_VERSION(2, 0, 0))

__attribute__((constructor)) static void displayNoisyInit(void) {
    printf("display_noisy: the module was loaded\n");
    fflush(stdout);
}
