// Spec 052 (libRSLShade) tests: what the rslshade programs share. Header only, no engine type: a test that needs the library's own seam
// includes api/testSeam.h itself, under RSLS_TEST_INTERNAL.
#ifndef TESTS_RSLSHADE_RSLS_TEST_SUPPORT_H
#define TESTS_RSLSHADE_RSLS_TEST_SUPPORT_H

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include "../support/scopedTempDir.h"

#include "RSLShade.h"

namespace rslstest {

    // Failures are written to a stream of their own, a dup of stderr taken before any capture starts: a test that captures stdout and
    // stderr (the library must write nothing there) can still say what failed.
    inline FILE *&failStream() {
        static FILE *stream = fdopen(dup(2), "w");
        return stream;
    }
    inline std::mutex &failMutex() {
        static std::mutex m;
        return m;
    }
    inline int &failures() {
        static int n = 0;
        return n;
    }
    inline void fail(const char *file, int line, const std::string &what) {
        std::lock_guard<std::mutex> lock(failMutex());
        fprintf(failStream(), "FAIL %s:%d: %s\n", file, line, what.c_str());
        fflush(failStream());
        ++failures();
    }
    // Takes the dup now: call once at the top of main, before any capture
    inline void initFailStream() { (void)failStream(); }

#define EXPECT(cond)                                   \
    do {                                               \
        if (!(cond))                                   \
            rslstest::fail(__FILE__, __LINE__, #cond); \
    } while (0)
#define EXPECT_MSG(cond, msg)                             \
    do {                                                  \
        if (!(cond)) {                                    \
            std::ostringstream _o;                        \
            _o << #cond << ": " << msg;                   \
            rslstest::fail(__FILE__, __LINE__, _o.str()); \
        }                                                 \
    } while (0)

    inline int finish(const char *name) {
        if (failures() != 0) {
            fprintf(failStream(), "%s: %d failure(s)\n", name, failures());
            return 1;
        }
        printf("%s: ok\n", name);
        return 0;
    }

    // One record as a session callback saw it
    struct SRecord {
            OrRslsSeverity severity;
            OrRslsCategory category;
            int32_t engineCode;
            std::string object, message;
    };
    struct SLog {
            std::mutex lock;
            std::vector<SRecord> records;
    };
    inline void onDiagnostic(void *user, const OrRslsDiagnostic *d) {
        SLog *log = static_cast<SLog *>(user);
        std::lock_guard<std::mutex> guard(log->lock);
        log->records.push_back({d->severity, d->category, d->engineCode, d->object != nullptr ? d->object : "<null>", d->message != nullptr ? d->message : "<null>"});
    }

    // The stored records of a result
    inline std::vector<SRecord> storedRecords(const OrRslsResult *r) {
        std::vector<SRecord> out;
        const size_t n = orRslsResultDiagnosticCount(r);
        for (size_t i = 0; i < n; ++i) {
            OrRslsDiagnostic d{};
            d.structSize = sizeof(d);
            if (orRslsResultDiagnostic(r, i, &d) == OR_STATUS_OK)
                out.push_back({d.severity, d.category, d.engineCode, d.object != nullptr ? d.object : "<null>", d.message != nullptr ? d.message : "<null>"});
        }
        return out;
    }

    // RSLS_TEST_FILLED_HOST=1: every session of the program is made with a host table that has all five members and answers "not found" / "no image" to
    // everything (Phase 8: the parity and compile-and-run tests must stay green with a host table filled)
    inline const OrRslsHostServices &emptyHost() {
        static OrRslsHostServices table = [] {
            OrRslsHostServices t;
            std::memset(&t, 0, sizeof(t));
            t.structSize = sizeof(t);
            t.getAttribute = [](void *, OrRslsScope, const char *, OrRslsValueType, OrRslsValue *out) { out->status = OR_RSLS_NOT_FOUND; };
            t.getMatrix = [](void *, const char *, OrRslsMatrixAnswer *out) { out->status = OR_RSLS_NOT_FOUND; };
            t.resolveTexture = [](void *, const char *, char *, size_t) -> int32_t { return 0; };
            t.describeImage = [](void *, const char *, OrRslsImageInfo *) -> int32_t { return 0; };
            t.readImage = [](void *, const char *, void *, size_t) -> int32_t { return 0; };
            return t;
        }();
        return table;
    }

    inline OrRslsSessionDesc defaultDesc(SLog *log) {
        OrRslsSessionDesc desc{};
        desc.structSize = sizeof(desc);
        desc.apiVersion = OR_RSLS_API_VERSION;
        desc.diagnostic = log != nullptr ? onDiagnostic : nullptr;
        desc.diagnosticUser = log;
        const char *filled = std::getenv("RSLS_TEST_FILLED_HOST");
        if (filled != nullptr && filled[0] == '1')
            desc.host = &emptyHost();
        return desc;
    }

    // A buffer whose end is the end of a readable page and whose next page cannot be touched: a library that reads or writes a byte past
    // what the caller said it owns faults (the compiler tests' device).
    struct SGuarded {
            unsigned char *base = nullptr;
            size_t page = 0;
            size_t mapped = 0;
            unsigned char *at = nullptr;
            // `bytes` end exactly at the start of a PROT_NONE page; the mapping before it is as many pages as `bytes` needs (a buffer larger than one page, as 16
            // floats a point over 256 points is on a 4 KiB-page machine, used to start below the mapping: Linux, found by the Linux run of Phase 9)
            explicit SGuarded(size_t bytes) {
                page = (size_t)sysconf(_SC_PAGESIZE);
                const size_t pages = (bytes + page - 1) / page;
                mapped = (pages + 1) * page;
                base = (unsigned char *)mmap(nullptr, mapped, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
                mprotect(base + pages * page, page, PROT_NONE);
                at = base + pages * page - bytes;
                std::memset(at, 0, bytes);
            }
            ~SGuarded() { munmap(base, mapped); }
            SGuarded(const SGuarded &) = delete;
            SGuarded &operator=(const SGuarded &) = delete;
    };

    // stdout and stderr redirected to files of a ScopedTempDir for a scope: the library must write nothing to either
    class CStreamCapture {
        public:
            CStreamCapture() : dir_("rslshade_streams") {
                fflush(stdout);
                fflush(stderr);
                savedOut_ = dup(1);
                savedErr_ = dup(2);
                outPath_ = dir_.path() + "/out.txt";
                errPath_ = dir_.path() + "/err.txt";
                redirect(1, outPath_);
                redirect(2, errPath_);
            }
            ~CStreamCapture() { restore(); }
            // Restores the streams; returns what each received
            void finish(std::string &out, std::string &err) {
                restore();
                out = read(outPath_);
                err = read(errPath_);
            }

        private:
            static void redirect(int fd, const std::string &path) {
                const int f = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
                dup2(f, fd);
                close(f);
            }
            static std::string read(const std::string &path) {
                std::ifstream in(path, std::ios::binary);
                std::stringstream ss;
                ss << in.rdbuf();
                return ss.str();
            }
            void restore() {
                if (savedOut_ < 0)
                    return;
                fflush(stdout);
                fflush(stderr);
                dup2(savedOut_, 1);
                dup2(savedErr_, 2);
                close(savedOut_);
                close(savedErr_);
                savedOut_ = savedErr_ = -1;
            }
            ScopedTempDir dir_;
            int savedOut_ = -1, savedErr_ = -1;
            std::string outPath_, errPath_;
    };

    inline std::string readFile(const std::string &path) {
        std::ifstream in(path, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

} // namespace rslstest

#endif
