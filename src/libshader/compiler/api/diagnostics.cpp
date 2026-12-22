/**
 * Project: openRender
 *
 * File: api/diagnostics.cpp
 *
 * Description:
 *   The compiler library's diagnostics core (spec 043): records, the collector, the legacy printing sink and the capture of
 *   libRIBCommon's messages. This is the only file of the library that writes to stdout or stderr.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "api/diagnostics.h"

#include <cstdio>
#include <cstring>

#include "include/logging.hpp"

namespace rslcapi {

    std::string vformat(const char *format, va_list args) {
        va_list copy;
        va_copy(copy, args);
        const int n = vsnprintf(nullptr, 0, format, copy);
        va_end(copy);
        if (n < 0)
            return std::string();
        std::string out(static_cast<size_t>(n), '\0');
        vsnprintf(out.data(), out.size() + 1, format, args);
        return out;
    }

    namespace {

        // The one place that prints a record (FR-018): its text and a newline on its stream. Not flushed: stdout stays buffered
        // exactly as the printf it replaces was.
        class CLegacySink : public IDiagSink {
            public:
                void report(const SDiagRecord &record) override {
                    FILE *stream = record.stream == OR_RSLC_STREAM_STDOUT ? stdout : stderr;
                    fputs(record.text.c_str(), stream);
                    fputc('\n', stream);
                }
        };

    } // namespace

    IDiagSink &legacySink() {
        static CLegacySink sink;
        return sink;
    }

    bool commonRecord(EDiagnosticSeverity severity, const char *message, SDiagRecord &out) {
        out = SDiagRecord();
        out.category = OR_RSLC_CATEGORY_IO;
        switch (severity) {
            case DIAGNOSTIC_SEVERE:
            case DIAGNOSTIC_ERROR:
                out.severity = OR_RSLC_SEVERITY_ERROR;
                out.stream = OR_RSLC_STREAM_STDERR;
                break;
            case DIAGNOSTIC_WARNING:
                out.severity = OR_RSLC_SEVERITY_WARNING;
                out.stream = OR_RSLC_STREAM_STDOUT;
                break;
            default: // info: the default rules print it only at INFO verbosity or more
                if (!(current_log_level <= LogLevel::INFO))
                    return false;
                out.severity = OR_RSLC_SEVERITY_INFO;
                out.stream = OR_RSLC_STREAM_STDOUT;
                break;
        }
        out.message = message != nullptr ? message : "";
        while (!out.message.empty() && out.message.back() == '\n')
            out.message.pop_back();
        out.text = out.message;
        return true;
    }

    void CCommonCapture::report(EErrorCode, EDiagnosticSeverity severity, const char *message) {
        SDiagRecord record;
        if (commonRecord(severity, message, record))
            target_.report(record);
    }

    void CCollector::report(const SDiagRecord &record) {
        if (stored_.size() < maxStored_)
            stored_.push_back(record);
        else
            ++dropped_;
        if (callback_ != nullptr) {
            OrRslcDiagnostic d{};
            d.structSize = sizeof(OrRslcDiagnostic);
            d.severity = record.severity;
            d.category = record.category;
            d.stream = record.stream;
            d.sourceName = record.sourceName.c_str();
            d.line = record.line;
            d.column = 0;
            d.message = record.message.c_str();
            d.text = record.text.c_str();
            inCallback_ = true;
            callback_(user_, &d);
            inCallback_ = false;
        }
    }

    SDiagRecord preprocessorRecord(int kind, const char *file, unsigned line, const char *message, const char *text) {
        SDiagRecord r;
        r.sourceName = file != nullptr ? file : "";
        r.line = line;
        r.message = message != nullptr ? message : "";
        r.text = text != nullptr ? text : "";
        r.stream = OR_RSLC_STREAM_STDERR;
        switch (kind) {
            case PPK_WARNING:
                r.severity = OR_RSLC_SEVERITY_WARNING;
                r.category = OR_RSLC_CATEGORY_PREPROCESS;
                break;
            case PPK_FATAL:
                r.severity = OR_RSLC_SEVERITY_ERROR;
                r.category = r.message.rfind("Failed to open input file", 0) == 0 ? OR_RSLC_CATEGORY_IO : OR_RSLC_CATEGORY_PREPROCESS;
                break;
            case PPK_USAGE:
                r.severity = OR_RSLC_SEVERITY_ERROR;
                r.category = OR_RSLC_CATEGORY_USAGE;
                break;
            case PPK_MESSAGE:
                r.severity = OR_RSLC_SEVERITY_INFO;
                r.category = OR_RSLC_CATEGORY_MESSAGE;
                r.stream = OR_RSLC_STREAM_STDOUT;
                break;
            default: // PPK_ERROR
                r.severity = OR_RSLC_SEVERITY_ERROR;
                r.category = r.message.rfind("Failed to open include file", 0) == 0 ? OR_RSLC_CATEGORY_IO : OR_RSLC_CATEGORY_PREPROCESS;
                break;
        }
        return r;
    }

    SDiagRecord apiRecord(OrRslcSeverity severity, OrRslcCategory category, const std::string &message) {
        SDiagRecord r;
        r.severity = severity;
        r.category = category;
        r.stream = OR_RSLC_STREAM_STDERR;
        r.message = message;
        r.text = message;
        return r;
    }

    void reportInterimRefusal(IDiagSink &sink, const std::string &construct, const std::string &file, uint32_t line) {
        SDiagRecord r;
        r.severity = OR_RSLC_SEVERITY_ERROR;
        r.category = OR_RSLC_CATEGORY_LANGUAGE;
        r.stream = OR_RSLC_STREAM_STDERR;
        r.sourceName = file;
        r.line = line;
        r.message = "not supported by this library version yet: " + construct + " (planned for spec 044)";
        r.text = file + "(" + std::to_string(line) + ") Error: " + r.message;
        sink.report(r);
    }

} // namespace rslcapi

extern "C" void rslcLegacyReport(int kind, const char *text) {
    FILE *stream = kind == PPK_MESSAGE ? stdout : stderr;
    fputs(text != nullptr ? text : "", stream);
    fputc('\n', stream);
}
