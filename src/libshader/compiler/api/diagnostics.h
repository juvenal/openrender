/**
 * Project: openRender
 *
 * File: api/diagnostics.h
 *
 * Description:
 *   The compiler library's diagnostics core (spec 043, FR-017, FR-018): the record every message becomes, the sinks that
 *   receive it, the one place that prints a record as the legacy command line did, and the thread-local capture of the
 *   messages libRIBCommon and libRIBShadeop raise while a compile runs. Internal: not installed.
 *
 *   A record carries today's whole line (`text`, no newline) and the stream it was printed on, so a command-line front end can
 *   reproduce the old output byte for byte by printing each record's `text` itself.
 *
 *   No other file of the library names stdout or stderr: the legacy printing sink in diagnostics.cpp is the only place.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLCOMPILE_API_DIAGNOSTICS_H
#define RSLCOMPILE_API_DIAGNOSTICS_H

#include <cstdarg>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "common/diagnostics.h"
#include "preproc/ppreport.h"
#include "public/RSLCompile.h"

namespace rslcapi {

    struct SDiagRecord {
            OrRslcSeverity severity = OR_RSLC_SEVERITY_INFO;
            OrRslcCategory category = OR_RSLC_CATEGORY_INTERNAL;
            OrRslcStream stream = OR_RSLC_STREAM_STDERR;
            std::string sourceName;
            uint32_t line = 0;
            std::string message; // the message alone
            std::string text;    // the whole line as the command line prints it, no trailing newline
    };

    // Where records go. The legacy sink prints; the API's collector stores and calls back.
    class IDiagSink {
        public:
            virtual ~IDiagSink() = default;
            virtual void report(const SDiagRecord &record) = 0;
    };

    // vsnprintf into a string that grows as needed: no truncation (the front end used a 1 KiB buffer).
    std::string vformat(const char *format, va_list args);

    // The sink that prints each record's `text` and a newline on its stream, as the compiler did before the library existed. The
    // default sink of a CScriptContext, so every internal user keeps its output.
    IDiagSink &legacySink();

    // The record of a message libRIBCommon (or libRIBShadeop) raised: category `io`, `text` what diagnosticsPrintDefault would
    // have printed (the message without its trailing newline), on the stream it would have printed it on. info is dropped unless
    // the log level asks for it, as the default rules do.
    bool commonRecord(EDiagnosticSeverity severity, const char *message, SDiagRecord &out);

    // A CDiagnosticSink that turns libRIBCommon's messages into records for `target`, installed for the compiling thread
    // (installThreadDiagnosticSink) for the duration of a compile.
    class CCommonCapture : public CDiagnosticSink {
        public:
            explicit CCommonCapture(IDiagSink &target) : target_(target) {}
            void report(EErrorCode code, EDiagnosticSeverity severity, const char *message) override;

        private:
            IDiagSink &target_;
    };

    // The API's sink: stores up to `maxStored` records, counts what it drops, and calls the session's callback for every record.
    class CCollector : public IDiagSink {
        public:
            CCollector(OrRslcDiagnosticFn callback, void *user, uint32_t maxStored) : callback_(callback), user_(user), maxStored_(maxStored == 0 ? 1000 : maxStored) {}
            void report(const SDiagRecord &record) override;

            const std::vector<SDiagRecord> &stored() const { return stored_; }
            uint32_t dropped() const { return dropped_; }
            // the callback is running: orRslcCompile and orRslcDetectLanguage must refuse a nested call
            bool inCallback() const { return inCallback_; }

        private:
            OrRslcDiagnosticFn callback_;
            void *user_;
            uint32_t maxStored_;
            std::vector<SDiagRecord> stored_;
            uint32_t dropped_ = 0;
            bool inCallback_ = false;
    };

    // The record a preprocessor message becomes (kind: PPK_*, pp.h).
    SDiagRecord preprocessorRecord(int kind, const char *file, unsigned line, const char *message, const char *text);

    // A record of an API-level message (category usage, language, ...): sourceName "" and line 0.
    SDiagRecord apiRecord(OrRslcSeverity severity, OrRslcCategory category, const std::string &message);

    // The refusal of a construct the grammar of this library version does not take yet (spec 044, phases 2 to 4; contracts/diagnostics.md): one ERROR record
    // of category language at the construct's file and line, "not supported by this library version yet: <construct> (planned for spec 044)"
    void reportInterimRefusal(IDiagSink &sink, const std::string &construct, const std::string &file, uint32_t line);

} // namespace rslcapi

// The preprocessor's default reporter (no hook installed): prints `text` and a newline on stdout for #message and on stderr for
// everything else, as pp7.c and pp6.c printed. extern "C": the preprocessor is C.
extern "C" void rslcLegacyReport(int kind, const char *text);

#endif
