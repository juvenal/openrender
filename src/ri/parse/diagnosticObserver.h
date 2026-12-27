/**
 * Project: openRender
 *
 * File: diagnosticObserver.h
 *
 * Description:
 *   The diagnostic observer of the Scene Interface (spec 067, research R2): a program that wants every message the renderer reports as data
 *   (orender's event stream) installs one observer; the active RI context calls it with the code, the severity, the text the error handler is
 *   about to get and the RIB file and line being read. The handler, RiLastError and the text on stderr are untouched. With no observer installed a
 *   report costs one pointer test.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef DIAGNOSTICOBSERVER_H
#define DIAGNOSTICOBSERVER_H

#include "common/diagnostics.h"

// One report. The strings are valid during the call only.
struct SDiagnosticReport {
        int code;            // RIE_*
        int severity;        // RIE_INFO .. RIE_SEVERE
        const char *message; // the handler's text, prefix and newline included
        const char *file;    // the RIB file being read, nullptr when none is
        int line;            // the line of the statement being read; meaningful when file is set
};

class IDiagnosticObserver {
    public:
        virtual ~IDiagnosticObserver() = default;

        // Called on any thread, just before the error handler of the context. It must not raise a diagnostic, throw or call back into the
        // renderer. Messages of RIE_LOG never reach it.
        virtual void report(const SDiagnosticReport &report) = 0;
};

// Installs the observer (nullptr removes it) and returns the previous one, null by default. Install it on the main thread before rendering.
IDiagnosticObserver *installDiagnosticObserver(IDiagnosticObserver *observer);

// The installed observer, or nullptr
IDiagnosticObserver *diagnosticObserver();

// The names of ri.h: "RIE_NOFILE", "RIE_INCAPABLE" (11 is both RIE_INCAPABLE and RIE_OPTIONAL: the first name is used) and so on, or nullptr
// for a number that has none
const char *rieCodeName(int code);
const char *rieSeverityName(int severity);

// The mappings the RI diagnostic sink uses, callable by a sink of a program that has no context yet
int rieCodeFor(EErrorCode code);
int rieSeverityFor(EDiagnosticSeverity severity);

#endif
