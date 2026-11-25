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

} // namespace rslcapi
