// Spec 052 Phase 5: the diagnostics of libRSLShade (FR-025, D4), against the static archive libRSLShade_internal and its seam
// (api/testSeam.h). The seam is what the first public surface leaves out: no public call of this phase raises records by the hundred or
// carries an engine message, so the tests open the library's own per-call scope (the object every public entry will construct) and raise the
// records the engine would, through libRIBCommon's error(), warning() and info(). One program, one mode per ctest entry:
//
//   cap          Shade_DiagnosticCap   the session callback sees every record of a call; the stored result list stops at the cap (default 1,000,
//                                      also a small value) and orRslsResultDroppedCount is right; the severity, category, object and engine code
//                                      of each record are the documented ones, and an ENGINE record's text is the engine's, whole
//   sinkrestore  Shade_SinkRestore     a thread diagnostic sink the host installed is the installed one again when a call returns, on success,
//                                      on a refused argument and after a failure; two threads capture only their own records; nothing reaches
//                                      stdout or stderr
//
// The seam this fixes (T082 implements it; src/libshader/shade/api/testSeam.h, not installed):
//
//     namespace openrender::rsls::internal {
//         class CCallScope {                                   // one per public entry: RAII
//             public:
//                 CCallScope(OrRslsSession *session, OrRslsResult **result, const char *object);
//                 ~CCallScope();                               // restores the thread's previous diagnostic sink
//                 void record(OrRslsSeverity, OrRslsCategory, const std::string &message, int32_t engineCode = 0); // the library's own record
//         };
//     }
//
// The constructor installs the per-call capture as the calling thread's sink (installThreadDiagnosticSink) and, when `result` is not null, makes
// the result and stores it in *result (usable after the scope has ended). While the scope lives, every engine report of the thread becomes one
// record (category ENGINE, the engine's EErrorCode in engineCode, the severity mapped: info to INFO, warning to WARNING, error and severe to
// ERROR, the text unchanged) with `object` as its object, goes to the session's callback at once, and is stored while the result holds fewer
// than the session's maxStoredDiagnostics (the rest are counted as dropped).
#include <algorithm>
#include <atomic>
#include <thread>

#include "rsls_test_support.h"

#include "api/testSeam.h"
#include "common/diagnostics.h"

using namespace rslstest;
using openrender::rsls::internal::CCallScope;

namespace {

    // The engine's report numbering: info, warning, error in turn, each with its own EErrorCode, so that the mapping is visible
    struct SExpected {
            OrRslsSeverity severity;
            OrRslsCategory category;
            int32_t engineCode;
            std::string message;
    };

    SExpected raiseEngine(int i) {
        char text[64];
        switch (i % 3) {
            case 0:
                snprintf(text, sizeof(text), "engine error number %d\n", i);
                error(CODE_BADFILE, "engine error number %d\n", i);
                return {OR_RSLS_ERROR, OR_RSLS_CAT_ENGINE, (int32_t)CODE_BADFILE, text};
            case 1:
                snprintf(text, sizeof(text), "engine warning number %d\n", i);
                warning(CODE_RANGE, "engine warning number %d\n", i);
                return {OR_RSLS_WARNING, OR_RSLS_CAT_ENGINE, (int32_t)CODE_RANGE, text};
            default:
                snprintf(text, sizeof(text), "engine info number %d\n", i);
                info(CODE_CONSISTENCY, "engine info number %d\n", i);
                return {OR_RSLS_INFO, OR_RSLS_CAT_ENGINE, (int32_t)CODE_CONSISTENCY, text};
        }
    }

    OrRslsSession *makeSession(SLog *log, uint32_t maxStored) {
        OrRslsSessionDesc desc = defaultDesc(log);
        desc.maxStoredDiagnostics = maxStored;
        OrRslsSession *s = nullptr;
        EXPECT(orRslsSessionCreate(&desc, &s, nullptr) == OR_STATUS_OK && s != nullptr);
        if (log != nullptr)
            log->records.clear(); // whatever the create said is not this test's
        return s;
    }

    // One call that raises 1 library record and `engineRecords` engine reports; `maxStored` is the session's cap (0 = the default, 1000)
    void capCase(uint32_t maxStored, int engineRecords) {
        SLog log;
        OrRslsSession *s = makeSession(&log, maxStored);
        if (s == nullptr)
            return;
        const size_t cap = maxStored == 0 ? 1000 : maxStored;
        const size_t total = 1 + (size_t)engineRecords;
        std::vector<SExpected> expected;
        expected.push_back({OR_RSLS_WARNING, OR_RSLS_CAT_PARAMETER, 0, "the library's own record"});
        OrRslsResult *r = nullptr;
        {
            CCallScope scope(openrender::rsls::internal::sessionObject(s), &r, "probe_shader");
            scope.record(OR_RSLS_WARNING, OR_RSLS_CAT_PARAMETER, "the library's own record");
            for (int i = 0; i < engineRecords; ++i)
                expected.push_back(raiseEngine(i));
        }
        EXPECT(r != nullptr);
        // the callback saw every record, in the order they happened, each as documented
        EXPECT_MSG(log.records.size() == total, "the callback saw " << log.records.size() << " of " << total);
        for (size_t i = 0; i < log.records.size() && i < expected.size(); ++i) {
            const SRecord &got = log.records[i];
            const SExpected &want = expected[i];
            if (got.severity != want.severity || got.category != want.category || got.engineCode != want.engineCode || got.message != want.message ||
                got.object != "probe_shader") {
                EXPECT_MSG(false, "record " << i << ": severity " << got.severity << " category " << got.category << " engine " << got.engineCode << " object ["
                                            << got.object << "] message [" << got.message << "]");
                break; // one report per case is enough
            }
        }
        // the result stored the first `cap` of them and counted the rest
        const size_t stored = r != nullptr ? orRslsResultDiagnosticCount(r) : 0;
        const size_t dropped = r != nullptr ? orRslsResultDroppedCount(r) : 0;
        EXPECT_MSG(stored == std::min(cap, total), "stored " << stored << ", cap " << cap << ", total " << total);
        EXPECT_MSG(dropped == total - std::min(cap, total), "dropped " << dropped << ", total " << total << ", cap " << cap);
        const std::vector<SRecord> kept = storedRecords(r);
        EXPECT(kept.size() == stored);
        for (size_t i = 0; i < kept.size() && i < log.records.size(); ++i) {
            if (kept[i].message != log.records[i].message || kept[i].severity != log.records[i].severity || kept[i].category != log.records[i].category) {
                EXPECT_MSG(false, "stored record " << i << " differs from what the callback saw");
                break;
            }
        }
        // a result outlives its session, and releasing it afterwards is sound
        orRslsSessionDestroy(s);
        EXPECT(r == nullptr || orRslsResultDiagnosticCount(r) == stored);
        orRslsResultRelease(r);
    }

    void modeCap() {
        capCase(3, 11);      // a small cap: 12 records, 3 stored, 9 dropped
        capCase(3, 1);       // 2 records, under the cap: 2 stored, 0 dropped
        capCase(3, 2);       // 3 records, exactly the cap: 3 stored, 0 dropped
        capCase(0, 1499);    // the default cap (1000): 1500 records, 1000 stored, 500 dropped
        capCase(0, 5);       // under the default cap
        capCase(2000, 1500); // a cap above the default: 1501 records, nothing dropped

        // a message of 4 KiB and more is kept whole (the stored copy and the callback's): the library's own record has no limit. The engine's own
        // report is cut by the engine at OS_MAX_PATH_LENGTH (512) bytes before any sink sees it, so an engine text is unchanged up to that.
        {
            SLog log;
            OrRslsSession *s = makeSession(&log, 0);
            const std::string name(4200, 'q');
            const std::string engineText(400, 'e');
            OrRslsResult *r = nullptr;
            {
                CCallScope scope(openrender::rsls::internal::sessionObject(s), &r, "");
                scope.record(OR_RSLS_ERROR, OR_RSLS_CAT_LOAD, name);
                error(CODE_BADFILE, "%s\n", engineText.c_str());
            }
            bool whole = false;
            for (const SRecord &rec : log.records)
                if (rec.message.size() > 4096 && rec.message.find(name) != std::string::npos)
                    whole = true;
            EXPECT(whole);
            const std::vector<SRecord> kept = storedRecords(r);
            EXPECT(kept.size() == 2 && kept[0].message == name && kept[0].object.empty());
            EXPECT(kept.size() == 2 && kept[1].message == engineText + "\n" && kept[1].category == OR_RSLS_CAT_ENGINE);
            orRslsResultRelease(r);
            orRslsSessionDestroy(s);
        }

        // no result asked for: the callback still sees everything
        {
            SLog log;
            OrRslsSession *s = makeSession(&log, 2);
            {
                CCallScope scope(openrender::rsls::internal::sessionObject(s), nullptr, "x");
                for (int i = 0; i < 7; ++i)
                    raiseEngine(i);
            }
            EXPECT(log.records.size() == 7);
            orRslsSessionDestroy(s);
        }
        // no callback: the result alone
        {
            OrRslsSession *s = makeSession(nullptr, 4);
            OrRslsResult *r = nullptr;
            {
                CCallScope scope(openrender::rsls::internal::sessionObject(s), &r, "x");
                for (int i = 0; i < 9; ++i)
                    raiseEngine(i);
            }
            EXPECT(r != nullptr && orRslsResultDiagnosticCount(r) == 4 && orRslsResultDroppedCount(r) == 5);
            orRslsResultRelease(r);
            orRslsSessionDestroy(s);
        }
    }

    // ---- the sink ---------------------------------------------------------------------------------------------------------------------

    class CCountingSink : public CDiagnosticSink {
        public:
            void report(EErrorCode, EDiagnosticSeverity, const char *message) override { messages.push_back(message); }
            std::vector<std::string> messages;
    };

    // The thread's sink is `expected` again: installing nullptr returns the installed one, and the next install puts it back
    void expectInstalled(CDiagnosticSink *expected, const char *when) {
        CDiagnosticSink *now = installThreadDiagnosticSink(nullptr);
        EXPECT_MSG(now == expected, when << ": the thread's sink is not the host's");
        installThreadDiagnosticSink(now);
    }

    void restoreCases() {
        CCountingSink host;
        EXPECT(installThreadDiagnosticSink(&host) == nullptr);
        SLog log;
        OrRslsSessionDesc desc = defaultDesc(&log);

        // success
        OrRslsSession *s = nullptr;
        OrRslsResult *r = nullptr;
        EXPECT(orRslsSessionCreate(&desc, &s, &r) == OR_STATUS_OK && s != nullptr);
        expectInstalled(&host, "after a successful create");
        orRslsResultRelease(r);
        r = nullptr;
        // a refused argument (no session, a record)
        {
            OrRslsSessionDesc bad = desc;
            bad.maxGridSize = 127;
            OrRslsSession *none = nullptr;
            EXPECT(orRslsSessionCreate(&bad, &none, &r) == OR_STATUS_BAD_ARGUMENT && none == nullptr);
            expectInstalled(&host, "after a refused argument");
            orRslsResultRelease(r);
            r = nullptr;
        }
        // a failure (another MAJOR)
        {
            OrRslsSessionDesc bad = desc;
            bad.apiVersion = OR_ABI_VERSION(2, 0, 0);
            OrRslsSession *none = nullptr;
            EXPECT(orRslsSessionCreate(&bad, &none, &r) == OR_STATUS_VERSION && none == nullptr);
            expectInstalled(&host, "after a failure");
            orRslsResultRelease(r);
            r = nullptr;
        }
        // a call that raises engine reports, and a call with no result
        {
            {
                CCallScope scope(openrender::rsls::internal::sessionObject(s), &r, "probe");
                error(CODE_BADFILE, "inside the scope\n");
            }
            expectInstalled(&host, "after a scope that raised an engine error");
            orRslsResultRelease(r);
            r = nullptr;
            OrRslsCapabilities c{};
            c.structSize = sizeof(c);
            EXPECT(orRslsCapabilities(&c) == OR_STATUS_OK);
            expectInstalled(&host, "after orRslsCapabilities");
        }
        orRslsSessionDestroy(s);
        expectInstalled(&host, "after orRslsSessionDestroy");

        // what the calls raised went to the library's capture and not to the host's sink; a report after the calls goes to the host's again
        EXPECT_MSG(host.messages.empty(), "the host's sink received " << host.messages.size() << " report(s) raised inside library calls");
        warning(CODE_RANGE, "after the calls\n");
        EXPECT(host.messages.size() == 1 && host.messages[0] == "after the calls\n");

        // no thread sink installed before the call: none installed after it
        installThreadDiagnosticSink(nullptr);
        {
            OrRslsSessionDesc bad = desc;
            bad.maxConcurrentEvaluations = 257;
            OrRslsSession *none = nullptr;
            EXPECT(orRslsSessionCreate(&bad, &none, nullptr) == OR_STATUS_BAD_ARGUMENT);
            EXPECT(installThreadDiagnosticSink(nullptr) == nullptr);
        }
    }

    // Two threads, each with a host sink, a session and a callback of its own: each captures only its own records
    void threadCase() {
        constexpr int kRounds = 200;
        std::atomic<bool> go{false};
        std::atomic<int> ready{0};
        struct SWorker {
                const char *tag;   // the message tag of the engine reports
                const char *field; // the field its refused session create names
                bool wrongGrid;    // true: maxGridSize 127, false: maxConcurrentEvaluations 257
                SLog log;
                CCountingSink host;
                bool hostSawNothingInCalls = false;
        };
        SWorker workers[2] = {{"thread-A", "maxGridSize", true, {}, {}, false}, {"thread-B", "maxConcurrentEvaluations", false, {}, {}, false}};
        auto run = [&](SWorker *w) {
            installThreadDiagnosticSink(&w->host);
            ++ready;
            while (!go.load())
                std::this_thread::yield();
            for (int i = 0; i < kRounds; ++i) {
                OrRslsSessionDesc desc = defaultDesc(&w->log);
                OrRslsSessionDesc bad = desc;
                if (w->wrongGrid)
                    bad.maxGridSize = 127;
                else
                    bad.maxConcurrentEvaluations = 257;
                OrRslsSession *none = nullptr;
                if (orRslsSessionCreate(&bad, &none, nullptr) != OR_STATUS_BAD_ARGUMENT)
                    fail(__FILE__, __LINE__, "a refused create was not refused");
                OrRslsSession *s = nullptr;
                orRslsSessionCreate(&desc, &s, nullptr);
                if (s != nullptr) {
                    {
                        CCallScope scope(openrender::rsls::internal::sessionObject(s), nullptr, w->tag);
                        error(CODE_BADFILE, "%s error %d\n", w->tag, i);
                        warning(CODE_RANGE, "%s warning %d\n", w->tag, i);
                    }
                    orRslsSessionDestroy(s);
                }
            }
            w->hostSawNothingInCalls = w->host.messages.empty();
            warning(CODE_RANGE, "%s after\n", w->tag);
        };
        std::thread a(run, &workers[0]), b(run, &workers[1]);
        while (ready.load() < 2)
            std::this_thread::yield();
        go = true;
        a.join();
        b.join();
        for (int k = 0; k < 2; ++k) {
            SWorker &w = workers[k];
            const SWorker &other = workers[1 - k];
            // per round: one refusal, two engine records
            EXPECT_MSG(w.log.records.size() == (size_t)kRounds * 3, w.tag << " saw " << w.log.records.size() << " records, expected " << kRounds * 3);
            size_t refusals = 0, engine = 0;
            for (const SRecord &rec : w.log.records) {
                if (rec.message.find(other.tag) != std::string::npos || rec.message.find(other.field) != std::string::npos) {
                    EXPECT_MSG(false, w.tag << " received the other thread's record: " << rec.message);
                    break;
                }
                if (rec.category == OR_RSLS_CAT_ENGINE && rec.message.find(w.tag) != std::string::npos)
                    ++engine;
                if (rec.severity == OR_RSLS_ERROR && rec.message.find(w.field) != std::string::npos)
                    ++refusals;
            }
            EXPECT_MSG(engine == (size_t)kRounds * 2, w.tag << ": " << engine << " engine records of its own");
            EXPECT_MSG(refusals == (size_t)kRounds, w.tag << ": " << refusals << " refusals naming " << w.field);
            EXPECT(w.hostSawNothingInCalls);
            EXPECT_MSG(w.host.messages.size() == 1 && w.host.messages[0] == std::string(w.tag) + " after\n", w.tag << "'s host sink holds " << w.host.messages.size());
        }
    }

    void modeSinkRestore() {
        restoreCases();
        threadCase();
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_diagnostics <cap|sinkrestore>\n");
        return 2;
    }
    const std::string mode = argv[1];
    std::string out, err;
    {
        CStreamCapture capture; // the library writes nothing to stdout or stderr, whatever it is told
        if (mode == "cap")
            modeCap();
        else if (mode == "sinkrestore")
            modeSinkRestore();
        else {
            capture.finish(out, err);
            fprintf(failStream(), "unknown mode %s\n", mode.c_str());
            return 2;
        }
        capture.finish(out, err);
    }
    EXPECT_MSG(out.empty(), "the library wrote to stdout: [" << out << "]");
    EXPECT_MSG(err.empty(), "the library wrote to stderr: [" << err << "]");
    return finish(mode.c_str());
}
