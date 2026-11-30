// Compiler_OutOfMemory (spec 043, research R8, FR-019; tasks.md T069): the n-th allocation of a compile fails, for n = 1 to N (N counted
// by a first, unarmed compile). The C++ allocations fail through the replaced global operator new (a std::bad_alloc), the preprocessor's
// C allocations through its test hook ppAllocFailHook (NULL from ppMalloc); one counter covers both, so n runs over the compile's allocations
// in the order they happen. The failure is one-shot (only the n-th allocation fails), so the recovery path can allocate.
//
// Every compile must answer OR_STATUS_OUT_OF_MEMORY, or OR_STATUS_ERROR with at least one record, or OR_STATUS_OK with the fresh-process
// bytes; never a crash or a hang (the ctest timeout); and the NEXT compile in the same session must succeed with the same bytes.
// A null result is accepted with OUT_OF_MEMORY: the refusal itself may be what ran out.
//
// Scope: the .rslo route. LLVM is built without exceptions and an injected failure inside its allocations aborts the process; the .slo
// emission is outside this sweep (recorded in validation.md as a limit, not a pass).
//
// Linked against libRSLCompile_internal, so the C hook and the replaced operator new live in one process image.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "RSLCompile.h"
#include "preproc/ppreport.h"

namespace {
    bool armed = false;
    long counter = 0, failAt = 0;
    bool fired = false;

    bool shouldFail() {
        if (!armed)
            return false;
        ++counter;
        if (failAt > 0 && counter == failAt && !fired) {
            fired = true;
            return true;
        }
        return false;
    }

    int cHook() { return shouldFail() ? 1 : 0; }

    int failures = 0;
#define EXPECT_MSG(cond, ...)                                               \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                   \
            fprintf(stderr, "\n");                                          \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

    struct SRun {
            OrStatus status = OR_STATUS_ERROR;
            bool haveResult = false;
            size_t records = 0;
            std::string object;
    };

    bool pathRoute = false; // RSLC_TEST_ROUTE=path: path to path, the route the Phase 2 pipeline supports (red evidence of the unchanged library)

    SRun compileTiny(OrRslcSession *s, const std::string &source) {
        OrRslcInput in{};
        in.structSize = sizeof(in);
        in.kind = OR_RSLC_INPUT_MEMORY;
        in.data = source.data();
        in.size = source.size();
        in.name = "tiny.sl";
        OrRslcOutput out{};
        out.structSize = sizeof(out);
        out.kind = OR_RSLC_OUTPUT_PATH;
        out.path = "oom-out.rslo";
        if (pathRoute) {
            in.kind = OR_RSLC_INPUT_PATH;
            in.path = "oom-tiny.sl";
        }
        OrRslcResult *r = nullptr;
        SRun run;
        run.status = orRslcCompile(s, nullptr, &in, pathRoute ? &out : nullptr, &r);
        armed = false; // the injection covers the library call only: the test's own allocations below are not under test
        if (r != nullptr) {
            run.haveResult = true;
            run.records = orRslcResultDiagnosticCount(r);
            const void *d = nullptr;
            size_t n = 0;
            if (pathRoute) {
                if (run.status == OR_STATUS_OK) {
                    FILE *f = fopen("oom-out.rslo", "rb");
                    if (f != nullptr) {
                        char buf[4096];
                        size_t got;
                        while ((got = fread(buf, 1, sizeof(buf), f)) > 0)
                            run.object.append(buf, got);
                        fclose(f);
                    }
                }
            }
            else if (orRslcResultObject(r, &d, &n) == OR_STATUS_OK && d != nullptr)
                run.object.assign((const char *)d, n);
            orRslcResultRelease(r);
        }
        return run;
    }
} // namespace

void *operator new(size_t n) {
    if (shouldFail())
        throw std::bad_alloc();
    if (void *p = malloc(n != 0 ? n : 1))
        return p;
    throw std::bad_alloc();
}
void *operator new[](size_t n) { return operator new(n); }
void *operator new(size_t n, const std::nothrow_t &) noexcept {
    if (shouldFail())
        return nullptr;
    return malloc(n != 0 ? n : 1);
}
void *operator new[](size_t n, const std::nothrow_t &t) noexcept { return operator new(n, t); }
void operator delete(void *p) noexcept { free(p); }
void operator delete[](void *p) noexcept { free(p); }
void operator delete(void *p, size_t) noexcept { free(p); }
void operator delete[](void *p, size_t) noexcept { free(p); }
void operator delete(void *p, const std::nothrow_t &) noexcept { free(p); }
void operator delete[](void *p, const std::nothrow_t &) noexcept { free(p); }

int main(int argc, char **argv) {
    setvbuf(stderr, nullptr, _IOLBF, 0);
    pathRoute = getenv("RSLC_TEST_ROUTE") != nullptr && !strcmp(getenv("RSLC_TEST_ROUTE"), "path");
    (void)argc;
    (void)argv;
    ppAllocFailHook = &cHook;
    const std::string source = "surface tiny(float Kd = 0.5) { Ci = Kd * Cs; Oi = Os; }\n";
    if (pathRoute) {
        FILE *f = fopen("oom-tiny.sl", "wb");
        fwrite(source.data(), 1, source.size(), f);
        fclose(f);
    }
    OrRslcSessionDesc desc{};
    desc.structSize = sizeof(desc);
    desc.apiVersion = OR_RSLC_API_VERSION;
    OrRslcSession *s = nullptr;
    if (orRslcSessionCreate(&desc, &s) != OR_STATUS_OK)
        return 2;

    SRun fresh = compileTiny(s, source);
    if (fresh.status != OR_STATUS_OK || fresh.object.empty()) {
        fprintf(stderr, "the baseline compile failed (%d)\n", (int)fresh.status);
        return 2;
    }
    armed = true;
    counter = 0;
    failAt = 0;
    SRun counted = compileTiny(s, source);
    armed = false;
    const long total = counter;
    if (counted.object != fresh.object || total < 50) {
        fprintf(stderr, "the counting compile differs or counted too little (%ld allocations)\n", total);
        return 2;
    }
    const long stride = total > 20000 ? total / 20000 + 1 : 1;
    // RSLC_OOM_ONLY=n runs the one injection n (a debugging aid for a failure the sweep reports)
    const long only = getenv("RSLC_OOM_ONLY") != nullptr ? atol(getenv("RSLC_OOM_ONLY")) : 0;
    long outOfMemory = 0, errors = 0, ok = 0, nullResults = 0, ran = 0;
    for (long n = only > 0 ? only : 1; n <= (only > 0 ? only : total); n += stride) {
        fprintf(stderr, "n=%ld\n", n); // the last line printed names the injection a crash belongs to (stderr is shown only on failure)
        counter = 0;
        failAt = n;
        fired = false;
        armed = true;
        SRun r = compileTiny(s, source);
        armed = false;
        ++ran;
        if (r.status == OR_STATUS_OUT_OF_MEMORY) {
            ++outOfMemory;
            if (!r.haveResult)
                ++nullResults;
        }
        else if (r.status == OR_STATUS_ERROR) {
            ++errors;
            EXPECT_MSG(r.haveResult && r.records > 0, "n=%ld: ERROR with no record", n);
        }
        else if (r.status == OR_STATUS_OK) {
            ++ok;
            EXPECT_MSG(r.object == fresh.object, "n=%ld: OK with other bytes", n);
        }
        else
            EXPECT_MSG(false, "n=%ld: status %d", n, (int)r.status);
        SRun next = compileTiny(s, source);
        EXPECT_MSG(next.status == OR_STATUS_OK && next.object == fresh.object, "n=%ld: the next compile in the session failed (status %d)", n, (int)next.status);
        if (failures > 20)
            break;
    }
    printf("Compiler_OutOfMemory: %ld allocations per compile, %ld injected (stride %ld): %ld out-of-memory (%ld without a result), %ld error with record, %ld ok\n", total, ran, stride, outOfMemory,
           nullResults, errors, ok);
    orRslcSessionDestroy(s);
    if (failures != 0) {
        fprintf(stderr, "test_oom: %d failure(s)\n", failures);
        return 1;
    }
    return 0;
}
