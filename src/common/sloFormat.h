/**
 * Project: openRender
 *
 * File: sloFormat.h
 *
 * Description:
 *   The version of the .slo (LLVM bitcode) shader format, separate from the
 *   .rslo one in rsloFormat.h and following the same rule (semantic versioning,
 *   see formatVersion.h): a loader reads a module when its MAJOR equals the
 *   loader's; a module with a greater MINOR loads with one warning; the PATCH is
 *   never checked. A MAJOR change is one an older or newer loader cannot survive: the
 *   op_* / rsl_* C ABI the module calls, or the layout it expects.
 *
 *   `oshader --jit` records the version in the named metadata node
 *   `openrender.slo.format`, one node of three i32 operands (major, minor,
 *   patch). The record is the lowest reader version the module needs: a module
 *   that uses nothing added by a later MINOR records SLO_FORMAT_MINOR_BASE, so
 *   an older loader still reads it, and only a module that uses an addition
 *   records SLO_FORMAT_MINOR. The JIT loader checks it before it adds or links a module; a module
 *   without the node (written before the format had a version) counts as 1.0.0.
 *   The unresolved-symbol failure at link time stays as a backstop for a module
 *   of the current format whose calls no longer resolve.
 *
 *   History:
 *     1.0  the format before spec 039 (no version record).
 *     2.0  spec 039, Phase 4: the stochastic runtime entries are the `_v2` ones,
 *          which take the call-site ordinal as a last argument. A MAJOR change.
 *     2.1  spec 038: DSO shadeop calls (`op_dso_call`, the `openrender.shader.shadeops`
 *          slots). A MINOR change: a module without a DSO call still records 2.0.
 *     2.2  spec 060: the named metadata `openrender.shader.timeglobals`, the time bits a shader's own read of `time`,
 *          `dtime` or `dPdtime` gave (not a builtin's row), which the renderer reads to decide that a frame is still. A
 *          MINOR change, written only for a module that reads one of the three: every other module records what it did
 *          (2.1 with a DSO call, 2.0 without). A module with the node records 2.2 whether or not it calls a DSO operand.
 *     2.3  spec 044: the named metadata `openrender.shader.format` ("2.0", the language marker, written only by a module
 *          that uses a feature exclusive to RSL 2.0) and the `resizable` storage kind in `openrender.shader.vars`. A MINOR
 *          change, written only for such a module: it records 2.3 whether or not it has the DSO or time-globals nodes (each
 *          of those is read by its node, not by the number); every other module records what it did.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef SLO_FORMAT_H
#define SLO_FORMAT_H

#include <stdio.h>

#include "common/formatVersion.h"

#define SLO_FORMAT_MAJOR 2
#define SLO_FORMAT_MINOR 3
// What a module that uses none of the MINOR additions records (spec 038).
#define SLO_FORMAT_MINOR_BASE 0
// What a module that calls a DSO operand records (spec 038).
#define SLO_FORMAT_MINOR_DSO 1
// What a module with the openrender.shader.timeglobals node records (spec 060).
#define SLO_FORMAT_MINOR_TIMEGLOBALS 2
// What a module that uses a layer-1 construct of RSL 2.0 records (spec 044).
#define SLO_FORMAT_MINOR_LAYER1 3
#define SLO_FORMAT_PATCH 0

// Named metadata node that holds the version.
#define SLO_FORMAT_KEY "openrender.slo.format"
// The warning for a module of the same major and a newer minor (it is loaded).
inline void sloFormatNewerMinorText(char *buffer, size_t size, int fileMajor, int fileMinor, int filePatch) {
    snprintf(buffer, size,
             "its .slo format is %d.%d.%d, newer than the %d.%d.%d this renderer reads (same major); "
             "it is loaded, and what it uses beyond %d.%d.%d may not run",
             fileMajor, fileMinor, filePatch, SLO_FORMAT_MAJOR, SLO_FORMAT_MINOR, SLO_FORMAT_PATCH, SLO_FORMAT_MAJOR, SLO_FORMAT_MINOR,
             SLO_FORMAT_PATCH);
}

// The refusal of a language level this renderer does not run: the marker node (spec 044).
inline void sloFormatMarkerText(char *buffer, size_t size, const char *level) {
    snprintf(buffer, size, "this renderer runs RSL format 2.0 and the module says format %s", level);
}

// A module with the marker node under a format minor that predates it (spec 044).
inline void sloFormatNodeTooOldText(char *buffer, size_t size, int fileMajor, int fileMinor, int filePatch) {
    snprintf(buffer, size, "a module with the node %s needs .slo format %d.%d.0 or newer (the module says %d.%d.%d)", "openrender.shader.format", SLO_FORMAT_MAJOR,
             SLO_FORMAT_MINOR_LAYER1, fileMajor, fileMinor, filePatch);
}

// Named metadata node that holds the language marker (spec 044): one string operand, "2.0".
#define SLO_FORMAT_MARKER_KEY "openrender.shader.format"

#endif
