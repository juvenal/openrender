/**
 * Project: openRender
 *
 * File: api/frontObserver.h
 *
 * Description:
 *   The test seam of the front end (spec 044, Phase 2): an observer a test installs on the calling thread to see the compiler's context at its start and end, the
 *   calls it generates code for, and the array declarations, with the number of varying regions each is inside (contracts/language.md section 7). The
 *   library never sets, retains or reads it beyond a null test: in production the slot is null and every event is a no-op.
 *
 *   The events of onCall and onArrayDeclaration fire during the collecting traversal of the code generation only (CScriptContext::prepareCode), so each
 *   construct is seen once however often the traversal is repeated. The observer may throw CCompileAbort from onContextReady to abort a compile half built
 *   (Rsl2_Front_NoSharedState); the pipeline catches it as it does any compile abort and calls onCompiled afterwards, aborted or not.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLCOMPILE_API_FRONTOBSERVER_H
#define RSLCOMPILE_API_FRONTOBSERVER_H

class CScriptContext;

namespace rslcapi {

    class IFrontObserver {
        public:
            virtual ~IFrontObserver() = default;
            virtual void onContextReady(CScriptContext &) {}                                       // the context is made and its level applied, before the parse
            virtual void onCall(const char * /*callee*/, int /*depth*/, int /*line*/) {}           // a call generated: the callee's name, the varying depth, the line
            virtual void onArrayDeclaration(const char * /*name*/, int /*depth*/, int /*line*/) {} // an array declared without an initializer (a later phase: resizable)
            virtual void onCompiled(CScriptContext &) {}                                           // the compile is over (aborted or not), the context still alive
    };

    // The calling thread's observer; null in production. Defined once, in api/compile.cpp: a function-local thread_local in an inline function is a
    // symbol of every translation unit that includes this header, and the static co-link check (Link_CompilerStaticCoLink) counts it more than once
    IFrontObserver *&frontObserverSlot();

} // namespace rslcapi

#endif
