/**
 * Project: openRender
 *
 * File: api/detect.h
 *
 * Description:
 *   RSL 2.0 detection (spec 043, FR-014, FR-015, research R16; spec 044, R15): on the PREPROCESSED text (so a construct in an included header counts),
 *   skipping comments, string literals and preprocessor lines, every construct that RSL 1's grammar cannot parse, in source order, each with the file and
 *   line it is on (mapped through the #line markers the preprocessor writes), the layer it belongs to and the spec that adds it. The constructs and their
 *   phrases:
 *       struct IDENT {                                              "a struct definition"                  layer 1, spec 044
 *       TYPE IDENT [ ] then ; = or ,   in a function body           "a resizable array"                    layer 1, spec 044
 *       STRUCT IDENT [ ] then ; = or ,   (a struct seen before)     "a resizable array of structs"         layer 1, spec 044
 *       TYPE|STRUCT IDENT [ expr ]  with expr not one literal       "an array with a computed length"      layer 1, spec 044
 *       class IDENT (            at file scope                      "a class shader"                       spec 045
 *       public|private TYPE|void  outside a struct body             "a shader method"                      spec 045
 *       private inside a struct body                                "a private struct member"              spec 045
 *   Not keyed on builtin names; name[] in a formal parameter list or a shader parameter list (inside parentheses) is RSL 1 (RISpec 3.2 section 11.6).
 *   The scan goes on after the first construct: the construct a compile is refused for is not always the first one (a construct of spec 045 outranks
 *   one of spec 044 whatever the order in the source: contracts/language.md section 1).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLCOMPILE_API_DETECT_H
#define RSLCOMPILE_API_DETECT_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "public/RSLCompile.h"

class CScriptContext;

namespace rslcapi {

    struct SRsl2Construct {
            std::string phrase; // "a struct definition", ...
            std::string file;   // the file the line belongs to, as the #line marker names it (the first name when no marker precedes)
            uint32_t line = 0;
            int layer = 1; // 1 for a construct of layer 1, 0 for one that no layer of spec 044 builds
            int spec = 44; // the number of the spec that adds the construct: 44 or 45
    };

    struct SRsl2Detection {
            std::vector<SRsl2Construct> constructs; // every construct found, in source order

            // The first construct of layer 1, or null
            const SRsl2Construct *firstLayer1() const;
            // The construct a compile of this build is refused for, or null: the first construct of spec 045, else the first of layer 1 that this build does not
            // compile (layer1Compiled: no row in this phase, a row leaves the table when its phase builds the construct)
            const SRsl2Construct *firstUnsupported() const;
    };

    // True when `text` (preprocessed, `size` bytes) holds an RSL 2.0 construct; `out` then lists them all. `firstFile` is the name that applies until a #line
    // marker names another.
    bool detectRsl2(const char *text, size_t size, const std::string &firstFile, SRsl2Detection &out);

    // "not supported by this library version yet: <phrase> (planned for spec 044|045)" (contracts/diagnostics.md sections 1 and 4)
    std::string refusalMessage(const SRsl2Construct &construct);

    // The level a compile runs at (spec 044, R16): a forced level wins over the detection, `auto` takes what was detected (RSL1 or RSL2)
    OrRslcLanguage selectLevel(OrRslcLanguage requested, OrRslcLanguage detected);

    // Sets the context's language level for the parse (CScriptContext::languageLevel): the one place a compile's level reaches the front end. It sets nothing
    // else: the layer-1 flag is the parser's, set by the first layer-1 construct it accepts
    void applyLevel(CScriptContext &ctx, OrRslcLanguage level);

} // namespace rslcapi

#endif
