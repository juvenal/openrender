/**
 * Project: openRender
 *
 * File: api/formats.cpp
 *
 * Description:
 *   The format dispatch of the compiler library (spec 043, O-1): the one part that depends on LLVM. It is compiled twice, with
 *   RSLCOMPILE_WITH_SLO 1 into the shared library and the internal archive (the LLVM emitter is there) and 0 into the static
 *   archive, which is .rslo only, so the archive carries no LLVM undefined symbol.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "api/internal.h"
#include "common/formatVersion.h"
#include "ir.h"
#include "rslo.h"

#if RSLCOMPILE_WITH_SLO
#include "llvmEmitter.h"
#endif

namespace rslcapi {

    bool sloAvailable() {
#if RSLCOMPILE_WITH_SLO
        return true;
#else
        return false;
#endif
    }

    bool emitSlo(const IRModule &module, const std::string &shaderName, bool dumpIR, std::string &bitcode, IDiagSink &sink) {
#if RSLCOMPILE_WITH_SLO
        SEmitterHost host;
        host.dumpIR = dumpIR;
        host.report = [&sink](const std::string &text, bool isDump) {
            sink.report(apiRecord(isDump ? OR_RSLC_SEVERITY_INFO : OR_RSLC_SEVERITY_ERROR, isDump ? OR_RSLC_CATEGORY_INTERNAL : OR_RSLC_CATEGORY_EMIT, text));
        };
        return emitLLVMBitcodeToBuffer(module, shaderName, bitcode, &host);
#else
        (void)module;
        (void)shaderName;
        (void)dumpIR;
        (void)bitcode;
        (void)sink;
        return false;
#endif
    }

    bool describeSlo(const IRModule &module, const std::string &shaderName, openrender::shading::ShaderMetadata &out) {
#if RSLCOMPILE_WITH_SLO
        SShaderFacts facts;
        facts.typeName = module.shaderType;
        facts.name = shaderName;
        facts.layer1Used = module.layer1Used;
        for (const IRVarInfo &v : module.vars) { // the parameters the emitter embeds (embedMetadata): parameters, not globals, in the list's order
            if ((v.slcType & SLC_PARAMETER) == 0 || (v.slcType & SLC_GLOBAL))
                continue;
            SParamFacts p;
            p.name = v.symbolName;
            p.typeName = (v.slcType & SLC_FLOAT)     ? "float"
                         : (v.slcType & SLC_MATRIX)  ? "matrix"
                         : (v.slcType & SLC_STRING)  ? "string"
                         : (v.slcType & SLC_VPOINT)  ? "point"
                         : (v.slcType & SLC_VNORMAL) ? "normal"
                         : (v.slcType & SLC_VCOLOR)  ? "color"
                         : (v.slcType & SLC_VECTOR)  ? "vector"
                                                     : "float";
            p.storage = (v.slcType & SLC_UNIFORM) ? "uniform" : "varying";
            p.output = (v.slcType & SLC_OUTPUT) != 0;
            p.numItems = v.numItems;
            p.isArray = v.numItems > 1;
            p.defaultText = v.defaultValue;
            facts.parameters.push_back(std::move(p));
        }
        SFormatVersion parsed;
        int major = 1; // the reader keeps the major number of the record, 1 when it does not parse
        if (parseFormatVersion(module.version.c_str(), parsed))
            major = parsed.major;
        buildSloMetadata(facts, std::to_string(major), (int)computeUsedParameters(module), true, out);
        return true;
#else
        (void)module;
        (void)shaderName;
        (void)out;
        return false;
#endif
    }

} // namespace rslcapi
