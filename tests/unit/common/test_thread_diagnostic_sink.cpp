// Spec 043 (Common_ThreadDiagnosticSink, FR-017, O-10, tasks.md T049): the thread-local diagnostic sink of libRIBCommon.
//
// installThreadDiagnosticSink(sink) installs a sink for the calling thread only and returns the previous thread sink. A message
// raised on that thread reaches it and not the process sink; a message raised on another thread reaches the process sink;
// installing nullptr restores the process sink for that thread.
#include <cstdio>
#include <string>
#include <thread>

#include "common/diagnostics.h"

namespace {

    int failures = 0;
#define EXPECT(cond)                                                              \
    do {                                                                          \
        if (!(cond)) {                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

    class CRecordingSink : public CDiagnosticSink {
        public:
            int reports = 0;
            std::string last;
            void report(EErrorCode, EDiagnosticSeverity, const char *message) override {
                ++reports;
                last = message;
            }
    };

} // namespace

int main() {
    CRecordingSink process, mine, other;
    CDiagnosticSink *previousProcess = installDiagnosticSink(&process);

    EXPECT(installThreadDiagnosticSink(&mine) == nullptr); // nothing was installed on this thread
    error(CODE_BADTOKEN, "on the installing thread\n");
    EXPECT(mine.reports == 1 && mine.last == "on the installing thread\n");
    EXPECT(process.reports == 0); // not the process sink

    // another thread: the process sink, not this thread's
    std::thread t([&] {
        warning(CODE_BADTOKEN, "on another thread\n");
        EXPECT(installThreadDiagnosticSink(&other) == nullptr); // that thread had none
        info(CODE_BADTOKEN, "on another thread, with its own sink\n");
        EXPECT(installThreadDiagnosticSink(nullptr) == &other);
    });
    t.join();
    EXPECT(process.reports == 1 && process.last == "on another thread\n");
    EXPECT(other.reports == 1);
    EXPECT(mine.reports == 1); // the other thread never reached this thread's sink

    // nesting: the previous thread sink comes back from the install
    EXPECT(installThreadDiagnosticSink(&other) == &mine);
    error(CODE_BADTOKEN, "nested\n");
    EXPECT(other.reports == 2 && mine.reports == 1);
    EXPECT(installThreadDiagnosticSink(&mine) == &other);

    // nullptr restores the process sink for this thread
    EXPECT(installThreadDiagnosticSink(nullptr) == &mine);
    error(CODE_BADTOKEN, "back to the process sink\n");
    EXPECT(process.reports == 2 && process.last == "back to the process sink\n");
    EXPECT(mine.reports == 1);

    installDiagnosticSink(previousProcess);
    if (failures != 0)
        return 1;
    printf("Common_ThreadDiagnosticSink: ok\n");
    return 0;
}
