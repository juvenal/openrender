/**
 * Project: openRender
 *
 * File: rsloFormat.h
 *
 * Description:
 *   The version of the .rslo (interpreter bytecode) text format. The compiler
 *   writes it in the `#!version` line and the loaders check it, so a file from an
 *   incompatible format is refused with a diagnostic and never misread. The
 *   .slo format has its own version (sloFormat.h) and follows the same rule.
 *
 *   The rule (semantic versioning, see formatVersion.h):
 *     MAJOR  a loader of another major cannot read the file: the operand layout,
 *            the JIT ABI or an op_* signature changed. Older loaders cannot read
 *            newer files and newer loaders cannot read older ones.
 *     MINOR  additive: a file may use more than an older one, but everything an
 *            older file uses still means what it did. A loader reads a file when
 *            file.major == supported.major; a file with a greater minor loads
 *            with one warning (rsloFormatNewerMinorText).
 *     PATCH  no effect on the format; never checked.
 *
 *   History:
 *     1.0  the format before spec 039.
 *     2.0  spec 039, Phase 4: every stochastic instruction (random, urandom,
 *          trace, transmission, visibility, gatherHeader, occlusion,
 *          indirectdiffuse, illuminance, texture, environment, shadow) carries
 *          its call-site ordinal as a trailing operand, and the JIT entries
 *          that take one are the `_v2` ones. A MAJOR change.
 *     2.1  spec 044: the `#!format` line (the language marker) and the `resizable` storage word. Since GitHub #405 every
 *          object the compiler writes records 2.1 and a `#!format` line, "1.0" when it stays within RISpec 3.2 and "2.0"
 *          when it uses anything beyond, so the minor says only that an oshader of format 2.1 or later compiled it, and
 *          the marker carries the language level. An object with no marker (written before) is RSL 1.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RSLO_FORMAT_H
#define RSLO_FORMAT_H

#define RSLO_FORMAT_MAJOR 2
#define RSLO_FORMAT_MINOR 1
// What an object written before spec 044 records, and what a hand-made old object in the tests says.
#define RSLO_FORMAT_MINOR_BASE 0
// What every object the compiler writes records (spec 044; every object since GitHub #405).
#define RSLO_FORMAT_MINOR_LAYER1 1
#define RSLO_FORMAT_PATCH 0

#include <stdio.h>

#include "common/formatVersion.h"

// The text of the refusal of a file whose `#!version` line says
// fileMajor.fileMinor.filePatch: what the file is, what this loader reads, and
// the remedy.
inline void rsloFormatMismatchText(char *buffer, size_t size, int fileMajor, int fileMinor, int filePatch) {
    snprintf(buffer, size,
             "Version mismatch: this file is .rslo format %d.%d.%d, this renderer reads format %d.%d.%d "
             "(same major; a newer minor loads with a warning); recompile the shader with oshader",
             fileMajor, fileMinor, filePatch, RSLO_FORMAT_MAJOR, RSLO_FORMAT_MINOR, RSLO_FORMAT_PATCH);
}

// The warning for a file of the same major and a newer minor (it is loaded).
inline void rsloFormatNewerMinorText(char *buffer, size_t size, int fileMajor, int fileMinor, int filePatch) {
    snprintf(buffer, size,
             "this file is .rslo format %d.%d.%d, newer than the .rslo format %d.%d.%d this renderer reads (same major); "
             "it is loaded, and what it uses beyond %d.%d.%d may not run",
             fileMajor, fileMinor, filePatch, RSLO_FORMAT_MAJOR, RSLO_FORMAT_MINOR, RSLO_FORMAT_PATCH, RSLO_FORMAT_MAJOR, RSLO_FORMAT_MINOR,
             RSLO_FORMAT_PATCH);
}

// A `#!format` line or a `resizable` variable in an object whose format minor predates them (spec 044).
inline void rsloFormatLineTooOldText(char *buffer, size_t size, int fileMajor, int fileMinor, int filePatch) {
    snprintf(buffer, size, "a #!format line needs .rslo format %d.%d.0 or newer (the object says %d.%d.%d)", RSLO_FORMAT_MAJOR, RSLO_FORMAT_MINOR_LAYER1,
             fileMajor, fileMinor, filePatch);
}
inline void rsloResizableTooOldText(char *buffer, size_t size, int fileMajor, int fileMinor, int filePatch) {
    snprintf(buffer, size, "a resizable variable needs .rslo format %d.%d.0 or newer (the object says %d.%d.%d)", RSLO_FORMAT_MAJOR, RSLO_FORMAT_MINOR_LAYER1,
             fileMajor, fileMinor, filePatch);
}

// The refusal of a language level this renderer does not run: the `#!format` marker (spec 044).
inline void rsloFormatMarkerText(char *buffer, size_t size, const char *level) {
    snprintf(buffer, size, "this renderer runs RSL format 1.0 and 2.0 and the object says format %s", level);
}

#endif
