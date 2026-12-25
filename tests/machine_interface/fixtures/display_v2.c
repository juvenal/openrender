/**
 * Project: openRender
 *
 * File: display_v2.c
 *
 * Description:
 *   Spec 067 (T040), a fixture display module for the capability report tests.
 *   A display with a valid version, 2.0.0: the report lists it with status `ok`. Only the version symbol matters to the
 *   report, which never starts a display, so the module has no table.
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

OR_DECLARE_ABI_VERSION_SYMBOL(orDisplayAbiVersion, OR_ABI_VERSION(2, 0, 0))
