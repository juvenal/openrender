/**
 * Project: openRender
 *
 * File: api/detect.h
 *
 * Description:
 *   RSL 2.0 detection (spec 043, FR-014, FR-015, research R16): on the PREPROCESSED text (so a construct in an included header counts), skipping comments,
 *   string literals and preprocessor lines, the first construct that RSL 1's grammar cannot parse, with the file and line it is on (mapped through the
 *   #line markers the preprocessor writes). The constructs and their phrases:
 *       struct IDENT {                                              "a struct definition"
 *       class IDENT (            at file scope                      "a class shader"
 *       public|private TYPE|void                                    "a public/private shader method"
 *       TYPE IDENT [ ] then ; = or ,   in a function body           "a resizable array"
 *   Not keyed on builtin names; name[] in a formal parameter list or a shader parameter list (inside parentheses) is RSL 1 (RISpec 3.2 section 11.6).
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

#include "public/RSLCompile.h"

class CScriptContext;

namespace rslcapi {

    struct SRsl2Construct {
            std::string phrase; // "a struct definition", ...
            std::string file;   // the file the line belongs to, as the #line marker names it (the first name when no marker precedes)
            uint32_t line = 0;
    };

    // True when `text` (preprocessed, `size` bytes) holds an RSL 2.0 construct; `out` then names the first one. `firstFile` is the name that applies
    // until a #line marker names another.
    bool detectRsl2(const char *text, size_t size, const std::string &firstFile, SRsl2Construct &out);

    // The level a compile runs at (spec 044, R16): a forced level wins over the detection, `auto` takes what was detected (RSL1 or RSL2)
    OrRslcLanguage selectLevel(OrRslcLanguage requested, OrRslcLanguage detected);

    // Sets the context's language level for the parse (CScriptContext::languageLevel): the one place a compile's level reaches the front end. It sets nothing
    // else: the layer-1 flag is the parser's, set by the first layer-1 construct it accepts
    void applyLevel(CScriptContext &ctx, OrRslcLanguage level);

} // namespace rslcapi

#endif
