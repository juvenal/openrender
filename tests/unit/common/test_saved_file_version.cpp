/**
 * Project: openRender
 *
 * File: test_saved_file_version.cpp
 *
 * Description:
 *   GitHub #427: the saved files of ropen() and the network handshake carry versions of their own, independent of
 *   openRender's, read by the semver rule of formatVersionVerdict(): the reader's major and an equal or older minor
 *   load, a newer minor of the same major loads with one warning, another major is refused with an error naming
 *   both versions. At format 1.0.0 the header bytes are what openRender 1.0.0 wrote before.
 *     verdict      the rule itself, for the saved files' and the protocol's numbers
 *     header       a file ropen() writes holds magic, 1, 0, 0, sizeof(int *), whatever openRender's own version is
 *     read         both ropen() overloads on a file patched to an equal, a newer-minor and two other majors
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <unistd.h>

#include "common/diagnostics.h"
#include "common/fileResource.h"
#include "common/formatVersion.h"
#include "common/rendererc.h"

namespace {

    int failures = 0;
#define EXPECT(cond)                                                              \
    do {                                                                          \
        if (!(cond)) {                                                            \
            ++failures;                                                           \
            fprintf(stderr, "%s:%d: expectation failed: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                         \
    } while (0)

    struct SReport {
            EErrorCode code;
            EDiagnosticSeverity severity;
            std::string message;
    };

    class CRecordingSink : public CDiagnosticSink {
        public:
            std::vector<SReport> reports;
            void report(EErrorCode code, EDiagnosticSeverity severity, const char *message) override { reports.push_back({code, severity, message != nullptr ? message : ""}); }
    };

    void verdicts() {
        // the saved files' own numbers
        EXPECT(kSavedFileFormatMajor == 1 && kSavedFileFormatMinor == 0 && kSavedFileFormatPatch == 0);
        EXPECT(OR_NET_PROTOCOL_MAJOR == 1 && OR_NET_PROTOCOL_MINOR == 0 && OR_NET_PROTOCOL_PATCH == 0);
        // equal and older minors are readable, a newer minor of the same major is read with a warning, other majors are not
        EXPECT(formatVersionVerdict(1, 0, 1, 0) == EFormatVerdict::Readable);
        EXPECT(formatVersionVerdict(1, 3, 1, 4) == EFormatVerdict::Readable);
        EXPECT(formatVersionVerdict(1, 0, 1, 4) == EFormatVerdict::Readable);
        EXPECT(formatVersionVerdict(1, 5, 1, 4) == EFormatVerdict::NewerMinor);
        EXPECT(formatVersionVerdict(1, 12, 1, 11) == EFormatVerdict::NewerMinor);
        EXPECT(formatVersionVerdict(2, 0, 1, 4) == EFormatVerdict::Unreadable);
        EXPECT(formatVersionVerdict(0, 9, 1, 0) == EFormatVerdict::Unreadable);
        EXPECT(formatVersionVerdict(-1, 0, 1, 0) == EFormatVerdict::Unreadable);
        EXPECT(formatVersionVerdict(1, -1, 1, 0) == EFormatVerdict::Unreadable);
        // the shader formats (.rslo, .slo) ask this same verdict since spec 044 (2026-12-23): a newer minor is read, another major is not
        EXPECT(formatVersionVerdict(2, 1, 2, 0) == EFormatVerdict::NewerMinor);
        EXPECT(formatVersionVerdict(3, 0, 2, 0) == EFormatVerdict::Unreadable);
    }

    std::string scratchFile(const char *tag) {
        char path[256];
        snprintf(path, sizeof(path), "saved_file_version_%s_%d.bin", tag, (int)getpid());
        return path;
    }

    void writeFile(const std::string &path) {
        FILE *f = ropen(path.c_str(), "wb", filePointCloud);
        EXPECT(f != nullptr);
        if (f == nullptr)
            return;
        const int payload = 42;
        fwrite(&payload, sizeof(int), 1, f);
        fclose(f);
    }

    void patchVersion(const std::string &path, int major, int minor, int patch) {
        FILE *f = fopen(path.c_str(), "r+b");
        EXPECT(f != nullptr);
        if (f == nullptr)
            return;
        const int v[3] = {major, minor, patch};
        fseek(f, sizeof(int), SEEK_SET);
        fwrite(v, sizeof(int), 3, f);
        fclose(f);
    }

    void header() {
        const std::string path = scratchFile("header");
        writeFile(path);
        FILE *f = fopen(path.c_str(), "rb");
        EXPECT(f != nullptr);
        if (f != nullptr) {
            unsigned int magic = 0;
            int v[4] = {-1, -1, -1, -1};
            EXPECT(fread(&magic, sizeof(int), 1, f) == 1);
            EXPECT(fread(v, sizeof(int), 4, f) == 4);
            fclose(f);
            EXPECT(magic == magicNumber);
            EXPECT(v[0] == 1 && v[1] == 0 && v[2] == 0 && v[3] == (int)sizeof(int *));
        }
        remove(path.c_str());
    }

    bool hasText(const SReport &r, const char *text) { return r.message.find(text) != std::string::npos; }

    // Opens `path` with the overload `typed` (true: ropen(name, mode, type), false: ropen(name, type-out)) and
    // returns whether it opened; the sink holds what it reported.
    bool openWith(bool typed, const std::string &path, CRecordingSink &sink) {
        sink.reports.clear();
        CDiagnosticSink *previous = installDiagnosticSink(&sink);
        FILE *f = nullptr;
        char type[64] = {0};
        if (typed)
            f = ropen(path.c_str(), "rb", filePointCloud);
        else
            f = ropen(path.c_str(), type);
        installDiagnosticSink(previous);
        if (f == nullptr)
            return false;
        int payload = 0;
        EXPECT(fread(&payload, sizeof(int), 1, f) == 1);
        EXPECT(payload == 42); // the header was read to its end, the body follows
        if (!typed)
            EXPECT(strcmp(type, filePointCloud) == 0);
        fclose(f);
        return true;
    }

    void reads(bool typed) {
        const std::string path = scratchFile(typed ? "typed" : "untyped");
        CRecordingSink sink;

        writeFile(path);
        EXPECT(openWith(typed, path, sink));
        EXPECT(sink.reports.empty());

        // a newer minor of the same major: read, one warning naming the file and both versions
        patchVersion(path, 1, 7, 3);
        EXPECT(openWith(typed, path, sink));
        EXPECT(sink.reports.size() == 1);
        if (sink.reports.size() == 1) {
            EXPECT(sink.reports[0].code == CODE_VERSION);
            EXPECT(sink.reports[0].severity == DIAGNOSTIC_WARNING);
            EXPECT(hasText(sink.reports[0], path.c_str()));
            EXPECT(hasText(sink.reports[0], "1.7.3"));
            EXPECT(hasText(sink.reports[0], "1.0"));
        }

        // a later major and an earlier one: refused, one error naming the file and both versions
        const int majors[2] = {2, 0};
        for (int major : majors) {
            patchVersion(path, major, 0, 0);
            EXPECT(!openWith(typed, path, sink));
            EXPECT(sink.reports.size() == 1);
            if (sink.reports.size() == 1) {
                EXPECT(sink.reports[0].code == CODE_BADFILE);
                EXPECT(sink.reports[0].severity == DIAGNOSTIC_ERROR);
                EXPECT(hasText(sink.reports[0], path.c_str()));
                EXPECT(hasText(sink.reports[0], "incompatible version"));
                EXPECT(hasText(sink.reports[0], (std::to_string(major) + ".0.0").c_str()));
                EXPECT(hasText(sink.reports[0], "format 1.x"));
            }
        }
        remove(path.c_str());
    }

} // namespace

int main() {
    verdicts();
    header();
    reads(true);
    reads(false);
    if (failures != 0) {
        fprintf(stderr, "Common_SavedFileVersion: %d failure(s)\n", failures);
        return 1;
    }
    printf("Common_SavedFileVersion: ok\n");
    return 0;
}
