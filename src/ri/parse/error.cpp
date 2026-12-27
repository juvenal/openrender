/**
 * Project: openRender
 *
 * File: error.cpp
 *
 * Description:
 *   Routes the common diagnostics service (common/diagnostics.h) to the
 *   active RI context's error handler: translates diagnostic codes into RI
 *   error codes and installs the RI diagnostic sink while a context exists.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	error.cpp
//  Classes				:	CRiDiagnosticSink
//  Description			:	Diagnostics routing into the RI error handler
//
////////////////////////////////////////////////////////////////////////
#include <stdarg.h>

#include <atomic>

#include "common/diagnostics.h"
#include "diagnosticObserver.h"
#include "ri.h"
#include "riDiagnostics.h"
#include "riInterface.h"
#include "ri_config.h"

///////////////////////////////////////////////////////////////////////
// Function				:	rieCodeFor
// Description			:	Translate an error code
// Return Value			:
// Comments				:	Callable since spec 067 (the sink of a program with no context yet)
int rieCodeFor(EErrorCode c) {
    int code;

    switch (c) {
        case CODE_NOERROR:
            code = RIE_NOERROR;
            break;
        case CODE_NOMEM:
            code = RIE_NOMEM;
            break;
        case CODE_SYSTEM:
            code = RIE_SYSTEM;
            break;
        case CODE_NOFILE:
            code = RIE_NOFILE;
            break;
        case CODE_BADFILE:
            code = RIE_BADFILE;
            break;
        case CODE_VERSION:
            code = RIE_VERSION;
            break;
        case CODE_INCAPABLE:
            code = RIE_INCAPABLE;
            break;
        case CODE_OPTIONAL:
            code = RIE_OPTIONAL;
            break;
        case CODE_UNIMPLEMENT:
            code = RIE_UNIMPLEMENT;
            break;
        case CODE_LIMIT:
            code = RIE_LIMIT;
            break;
        case CODE_BUG:
            code = RIE_BUG;
            break;
        case CODE_NOTSTARTED:
            code = RIE_NOTSTARTED;
            break;
        case CODE_NESTING:
            code = RIE_NESTING;
            break;
        case CODE_NOTOPTIONS:
            code = RIE_NOTOPTIONS;
            break;
        case CODE_NOTATTRIBS:
            code = RIE_NOTATTRIBS;
            break;
        case CODE_NOTPRIMS:
            code = RIE_NOTPRIMS;
            break;
        case CODE_ILLSTATE:
            code = RIE_ILLSTATE;
            break;
        case CODE_BADMOTION:
            code = RIE_BADMOTION;
            break;
        case CODE_BADSOLID:
            code = RIE_BADSOLID;
            break;
        case CODE_BADTOKEN:
            code = RIE_BADTOKEN;
            break;
        case CODE_RANGE:
            code = RIE_RANGE;
            break;
        case CODE_CONSISTENCY:
            code = RIE_CONSISTENCY;
            break;
        case CODE_BADHANDLE:
            code = RIE_BADHANDLE;
            break;
        case CODE_NOSHADER:
            code = RIE_NOSHADER;
            break;
        case CODE_MISSINGDATA:
            code = RIE_MISSINGDATA;
            break;
        case CODE_SYNTAX:
            code = RIE_SYNTAX;
            break;
        case CODE_MATH:
            code = RIE_MATH;
            break;
        case CODE_LOG:
            code = RIE_LOG;
            break;
        case CODE_SCRIPT:
            code = RIE_SCRIPT;
            break;
        case CODE_PRINTF:
            code = RIE_PRINTF;
            break;
        case CODE_RESOLUTION:
            code = RIE_LOG;
            break;
        case CODE_STATS:
            code = RIE_STATS;
            break;
        case CODE_PROGRESS:
            code = RIE_PROGRESS;
            break;
        default:
            error(CODE_BUG, "Unknown error code used\n");
            code = RIE_NOERROR;
            break;
    }

    return code;
}

///////////////////////////////////////////////////////////////////////
// Function				:	rieSeverityFor
// Description			:	Map a diagnostic severity onto the RI severity
// Return Value			:
// Comments				:	Callable since spec 067
int rieSeverityFor(EDiagnosticSeverity severity) {
    switch (severity) {
        case DIAGNOSTIC_INFO:
            return RIE_INFO;
        case DIAGNOSTIC_WARNING:
            return RIE_WARNING;
        case DIAGNOSTIC_ERROR:
            return RIE_ERROR;
        case DIAGNOSTIC_SEVERE:
        default:
            return RIE_SEVERE;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRiDiagnosticSink
// Description			:	Forwards diagnostics to the active RI context's
//							error handler, exactly as error()/warning()/
//							fatal()/info() used to do themselves
// Comments				:	renderMan is read on every report: when no context is
//							installed (before riInstallContext, after the last
//							riUninstallContext) it is NULL, and the default rules
//							apply instead.
class CRiDiagnosticSink : public CDiagnosticSink {
    public:
        void report(EErrorCode code, EDiagnosticSeverity severity, const char *message) override {
            if (renderMan != NULL)
                renderMan->RiError(rieCodeFor(code), rieSeverityFor(severity), message);
            else
                diagnosticsPrintDefault(severity, message);
        }
};

static CRiDiagnosticSink riSink;
static bool riSinkAttached = false;
static CDiagnosticSink *sinkBeforeAttach = NULL;

///////////////////////////////////////////////////////////////////////
// Function				:	riDiagnosticsAttach
// Description			:	Route diagnostics to the RI context
// Return Value			:
// Comments				:	Idempotent: called by riInstallContext and
//							RiContext, it saves the previously installed
//							sink only the first time.
void riDiagnosticsAttach() {
    if (riSinkAttached)
        return;
    sinkBeforeAttach = installDiagnosticSink(&riSink);
    riSinkAttached = true;
}

///////////////////////////////////////////////////////////////////////
// Function				:	riDiagnosticsDetach
// Description			:	Restore the sink installed before the first
//							RI context
// Return Value			:
// Comments				:	Called by riUninstallContext (riInterface.cpp) when no
//							context is left active.
void riDiagnosticsDetach() {
    if (!riSinkAttached)
        return;
    installDiagnosticSink(sinkBeforeAttach);
    sinkBeforeAttach = NULL;
    riSinkAttached = false;
}

///////////////////////////////////////////////////////////////////////
// The diagnostic observer (spec 067)
static std::atomic<IDiagnosticObserver *> theObserver{nullptr};

IDiagnosticObserver *installDiagnosticObserver(IDiagnosticObserver *observer) {
    return theObserver.exchange(observer);
}

IDiagnosticObserver *diagnosticObserver() {
    return theObserver.load(std::memory_order_acquire);
}

const char *rieCodeName(int code) {
    switch (code) {
#define RIE_NAME(name) \
    case name:         \
        return #name;
        RIE_NAME(RIE_NOERROR)
        RIE_NAME(RIE_NOMEM)
        RIE_NAME(RIE_SYSTEM)
        RIE_NAME(RIE_NOFILE)
        RIE_NAME(RIE_BADFILE)
        RIE_NAME(RIE_VERSION)
        RIE_NAME(RIE_INCAPABLE) // 11, which RIE_OPTIONAL shares
        RIE_NAME(RIE_UNIMPLEMENT)
        RIE_NAME(RIE_LIMIT)
        RIE_NAME(RIE_BUG)
        RIE_NAME(RIE_NOTSTARTED)
        RIE_NAME(RIE_NESTING)
        RIE_NAME(RIE_NOTOPTIONS)
        RIE_NAME(RIE_NOTATTRIBS)
        RIE_NAME(RIE_NOTPRIMS)
        RIE_NAME(RIE_ILLSTATE)
        RIE_NAME(RIE_BADMOTION)
        RIE_NAME(RIE_BADSOLID)
        RIE_NAME(RIE_BADTOKEN)
        RIE_NAME(RIE_RANGE)
        RIE_NAME(RIE_CONSISTENCY)
        RIE_NAME(RIE_BADHANDLE)
        RIE_NAME(RIE_NOSHADER)
        RIE_NAME(RIE_MISSINGDATA)
        RIE_NAME(RIE_SYNTAX)
        RIE_NAME(RIE_MATH)
        RIE_NAME(RIE_LOG)
        RIE_NAME(RIE_PROGRESS)
        RIE_NAME(RIE_PRINTF)
        RIE_NAME(RIE_SCRIPT)
        RIE_NAME(RIE_BEGIN)
        RIE_NAME(RIE_END)
        RIE_NAME(RIE_STATS)
#undef RIE_NAME
        default:
            return nullptr;
    }
}

const char *rieSeverityName(int severity) {
    switch (severity) {
        case RIE_INFO:
            return "RIE_INFO";
        case RIE_WARNING:
            return "RIE_WARNING";
        case RIE_ERROR:
            return "RIE_ERROR";
        case RIE_SEVERE:
            return "RIE_SEVERE";
        default:
            return nullptr;
    }
}
