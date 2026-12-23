/**
 * Project: openRender
 *
 * File: api/metadata.h
 *
 * Description:
 *   Compile-time metadata (spec 043, FR-022, FR-023, research R15): the compiler fills spec 033's ShaderMetadata (header-only use: no link to libRSLInfo)
 *   from its own data, per format exactly as that format's reader fills it from the file. The .rslo reader parses the default text the emitter writes; this
 *   file reproduces that parse (the inspection grammar, src/libshader/runtime/rslo.y), so the typed defaults are the reader's bit for bit. Compiler_MetadataEqualsReader
 *   is the oracle: 138 shaders x each format against describeShaderFile of the object just produced.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLCOMPILE_API_METADATA_H
#define RSLCOMPILE_API_METADATA_H

#include <string>
#include <vector>

#include "libshader/include/openrender/ShaderMetadata.h"

class CScriptContext;

namespace rslcapi {

    // What the compiler knows of one shader parameter (the lines of the .rslo "#!parameters:" section)
    struct SParamFacts {
            std::string name, typeName, storage;
            std::string defaultText; // the text after "=" in the .rslo, empty when none
            int numItems = 1;
            bool isArray = false;
            bool output = false;
    };

    struct SShaderFacts {
            std::string typeName; // "surface", ... as the reader names it ("" for a kind the .rslo reader has no name for)
            std::string name;
            bool layer1Used = false; // spec 044: the object carries the language marker, so the reader reports languageVersion "2.0"
            std::vector<SParamFacts> parameters;
    };

    // Reads the facts off a context that finished its parse and code generation
    void collectFacts(CScriptContext &ctx, SShaderFacts &facts);

    // The metadata the .rslo reader reports for the object written from these facts
    void buildRsloMetadata(const SShaderFacts &facts, openrender::shading::ShaderMetadata &out);

    // The same for a .slo (the facts come from the IR module's parameter list; see formats.cpp)
    void buildSloMetadata(const SShaderFacts &facts, const std::string &formatVersion, int usedParameters, bool hasJitEntry, openrender::shading::ShaderMetadata &out);

} // namespace rslcapi

#endif
