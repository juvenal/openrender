/**
 * Project: openRender
 *
 * File: display_noversion.c
 *
 * Description:
 *   Spec 067 (T040), a fixture display module for the capability report tests.
 *   An old driver: no `orDisplayAbiVersion`, but the version 1 entry point `displayStart`. The report takes it as 1.0.0 and
 *   lists it with status `unversioned`.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "orplugin.h"

OR_PLUGIN_EXPORT int displayStart(void);
OR_PLUGIN_EXPORT int displayStart(void) {
    return 0;
}
