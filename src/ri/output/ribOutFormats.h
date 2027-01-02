/**
 * Project: openRender
 *
 * File: ribOutFormats.h
 *
 * Description:
 *   Spec 073 (binary RIB), FR-028: the one list of what a RIB writer of this build offers, read by the writer's controls and by the
 *   compiled-in help of the tools that name them (orender -h, --capabilities). The formats and the ascii styles are always there; the
 *   compressions hold gzip when the build has zlib and are empty when it has not. Included after ri_config.h (HAVE_ZLIB); it holds
 *   internal-linkage constants only, so two translation units that include it agree without sharing a definition.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RIBOUTFORMATS_H
#define RIBOUTFORMATS_H

namespace openrender {
    namespace ribout {

        // Option "rib" "format", RIFORMAT
        constexpr const char *kFormats[] = {"ascii", "binary"};
        constexpr int kNumFormats = 2;

        // Option "rib" "compression", RICOMPRESSION ("none" is always accepted and is not listed)
#ifdef HAVE_ZLIB
        constexpr const char *kCompressions[] = {"gzip"};
        constexpr int kNumCompressions = 1;
#else
        constexpr const char *kCompressions[] = {""};
        constexpr int kNumCompressions = 0;
#endif

        // Option "rib" "asciistyle", RIASCIISTYLE
        constexpr const char *kAsciiStyles[] = {"indented", "wide"};
        constexpr int kNumAsciiStyles = 2;

    } // namespace ribout
} // namespace openrender

#endif
