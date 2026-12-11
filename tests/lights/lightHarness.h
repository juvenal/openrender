/*
 * Spec 041 (light service), tasks.md T017: the in-process harness of the light_service tests (the static library light_harness).
 *
 *   LT_CHECK ...        a tiny check macro set (a failed check prints and the test goes on, so one run shows every failure)
 *   CRecorder           a recorder of float records keyed by (point key full, light key, ordinal, k): mutex guarded (consume() is called from
 *                       every render thread), bit patterns compared, sorted by key, and restricted to the first numRealVertices points of
 *                       each batch (the tail vertices of a derivative batch are not points)
 *   compareRecords      map comparison helpers that assert the number of compared entries is greater than 0 and equal to the number the
 *                       test expects (an empty map must not pass)
 *   CHarnessConsumer    an IClosureConsumer that counts what it is given and calls a std::function hook the test supplies; under
 *                       closuremode "closures" the surface step runs no light, so at consume() no light has run in the shading call
 *   runSession          one in-process session (RiBegin ... RiEnd) of a generated RIB archive or of a scene function, with the hider, the
 *                       thread count, the shader format and the closure mode a test varies, and the consumer installed as the process default
 *   CommandLine         the per-hider and -t:N selection of a test's main()
 *
 * No call of the light service is written here: the service does not exist before Phase 5. A test supplies its calls in the hook.
 */
#ifndef TESTS_LIGHTS_LIGHT_HARNESS_H
#define TESTS_LIGHTS_LIGHT_HARNESS_H

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "closureConsumer.h"
#include "common/diagnostics.h"
#include "libshader/shading/shading.h"

namespace lighttest {

    // ---- checks ------------------------------------------------------------------------------------------------------------------

    int &failureCount();
    void fail(const char *file, int line, const std::string &what);

    inline uint32_t bitsOf(float a) {
        uint32_t x;
        std::memcpy(&x, &a, 4);
        return x;
    }
    bool checkInt(const char *file, int line, const char *expr, long long a, long long b);
    bool checkBits(const char *file, int line, const char *expr, float a, float b);
    bool checkNear(const char *file, int line, const char *expr, double a, double b, double tolerance);
    int result(const char *name); // prints "<name>: ok" or the number of failed checks; the exit code of main()

} // namespace lighttest

#define LT_CHECK(cond)                                            \
    do {                                                          \
        if (!(cond))                                              \
            lighttest::fail(__FILE__, __LINE__, "check: " #cond); \
    } while (0)
#define LT_CHECK_INT(a, b) lighttest::checkInt(__FILE__, __LINE__, #a " == " #b, (long long)(a), (long long)(b))
#define LT_CHECK_BITS(a, b) lighttest::checkBits(__FILE__, __LINE__, #a " == " #b, (a), (b))
#define LT_CHECK_NEAR(a, b, tol) lighttest::checkNear(__FILE__, __LINE__, #a " ~ " #b, (double)(a), (double)(b), (double)(tol))
#define LT_RESULT(name) lighttest::result(name)

namespace lighttest {

    // ---- diagnostics ------------------------------------------------------------------------------------------------------------

    // Records every diagnostic reported through common/diagnostics.h while it is installed (process wide) and restores the previous sink on
    // destruction. Thread safe: report() may be called from any thread.
    class CaptureSink : public CDiagnosticSink {
        public:
            struct Record {
                    EErrorCode code;
                    EDiagnosticSeverity severity;
                    std::string message;
            };
            CaptureSink() : previous_(installDiagnosticSink(this)) {}
            ~CaptureSink() override { installDiagnosticSink(previous_); }
            CaptureSink(const CaptureSink &) = delete;
            CaptureSink &operator=(const CaptureSink &) = delete;

            void report(EErrorCode code, EDiagnosticSeverity severity, const char *message) override {
                std::lock_guard<std::mutex> lock(mutex_);
                records_.push_back({code, severity, message});
            }
            int total() const {
                std::lock_guard<std::mutex> lock(mutex_);
                return (int)records_.size();
            }
            int countContaining(const char *text) const {
                std::lock_guard<std::mutex> lock(mutex_);
                int n = 0;
                for (const Record &r : records_)
                    if (r.message.find(text) != std::string::npos)
                        ++n;
                return n;
            }
            int countOfSeverity(EDiagnosticSeverity severity) const {
                std::lock_guard<std::mutex> lock(mutex_);
                int n = 0;
                for (const Record &r : records_)
                    if (r.severity == severity)
                        ++n;
                return n;
            }
            // The first record (code and severity -1 when there is none)
            Record first() const {
                std::lock_guard<std::mutex> lock(mutex_);
                if (records_.empty())
                    return Record{(EErrorCode)-1, (EDiagnosticSeverity)-1, ""};
                return records_.front();
            }
            void clear() {
                std::lock_guard<std::mutex> lock(mutex_);
                records_.clear();
            }

        private:
            mutable std::mutex mutex_;
            std::vector<Record> records_;
            CDiagnosticSink *previous_;
    };

    // The text of a source file of the tree (LT_SOURCE_DIR is the repository root, defined by tests/lights/CMakeLists.txt); "" when it cannot be read
    std::string readSourceFile(const std::string &relativePath);

    // ---- the recorder ------------------------------------------------------------------------------------------------------------

    // (point key full, light key, ordinal, k): k names the quantity of the record (a test's own numbering)
    struct RecordKey {
            uint64_t pointKey = 0, lightKey = 0;
            int ordinal = 0, k = 0;
            bool operator<(const RecordKey &o) const {
                if (pointKey != o.pointKey)
                    return pointKey < o.pointKey;
                if (lightKey != o.lightKey)
                    return lightKey < o.lightKey;
                if (ordinal != o.ordinal)
                    return ordinal < o.ordinal;
                return k < o.k;
            }
            bool operator==(const RecordKey &o) const { return !(*this < o) && !(o < *this); }
    };

    using RecordMap = std::map<RecordKey, std::vector<uint32_t>>; // the bit patterns of the floats, sorted by key

    class CRecorder {
        public:
            // Thread safe. A key recorded twice keeps its first value; the second call counts as a duplicate, and as a conflict when its
            // bits differ (two threads recording one point must record the same numbers).
            void record(const RecordKey &key, const float *values, int count);
            // The point-record form: index must be below batch.numPoints (= numRealVertices); a larger index is counted in outOfRange()
            // and recorded nowhere. The point key is batch.keys[index].full.
            bool recordPoint(const openrender::shading::ClosureBatch &batch, int index, uint64_t lightKey, int ordinal, int k, const float *values, int count);

            RecordMap snapshot() const;
            size_t size() const;
            long duplicates() const;
            long conflicts() const;
            long outOfRange() const;
            void clear();

        private:
            mutable std::mutex mutex_;
            RecordMap map_;
            long duplicates_ = 0, conflicts_ = 0, outOfRange_ = 0;
    };

    struct RecordComparison {
            size_t compared = 0;             // keys present in both maps
            size_t onlyInA = 0, onlyInB = 0; // keys present in one map only
            size_t differing = 0;            // keys present in both whose bits differ
            std::string firstDifference;     // the first difference found, for the failure message
            bool equal() const { return onlyInA == 0 && onlyInB == 0 && differing == 0; }
    };
    RecordComparison compareRecords(const RecordMap &a, const RecordMap &b);

    // Fails unless both maps hold exactly `expectedCount` entries, expectedCount is greater than 0, and the maps are equal bit for bit.
    bool checkRecordsEqual(const char *file, int line, const char *what, const RecordMap &a, const RecordMap &b, size_t expectedCount);

    // ---- the consumer double ----------------------------------------------------------------------------------------------------

    class CHarnessConsumer : public openrender::shading::IClosureConsumer {
        public:
            using Hook = std::function<void(CShadingContext &, const openrender::shading::ClosureBatch &, CRecorder &)>;
            explicit CHarnessConsumer(Hook hook = nullptr) : hook_(std::move(hook)) {}
            void setHook(Hook hook) { hook_ = std::move(hook); }

            // Counts the batch under a lock, then calls the hook outside it (the hook is concurrent: it must be thread safe, and the
            // recorder is).
            void consume(CShadingContext &context, const openrender::shading::ClosureBatch &batch) override;

            CRecorder &recorder() { return recorder_; }
            long batches() const;
            long points() const; // the sum of numPoints (= numRealVertices) over the batches
            size_t threadCount() const;
            void reset();

        private:
            Hook hook_;
            CRecorder recorder_;
            mutable std::mutex mutex_;
            long batches_ = 0, points_ = 0;
            std::set<std::thread::id> threads_;
    };

    // ---- the session ------------------------------------------------------------------------------------------------------------

    struct SessionOptions {
            std::string hider = "raytrace"; // raytrace, zbuffer or reyes
            std::string format = "rslo";    // Option "shaderformat" "default": rslo or slo
            int threads = 1;
            int size = 8; // the frame is size x size
            int pixelSamples = 1;
            std::string closureMode = "closures"; // Option "shade" "closuremode"; "" = no statement
            std::string cameraHits = "hits";      // Option "shadingrate" "camerahits" of a raytrace session ("hits" or "cells")
            std::string rib;                      // an archive read after the options (Projection, WorldBegin ... WorldEnd, or whole frames); written to a scratch file
            std::function<void()> scene;          // when `rib` is empty: Ri* calls made after the options and the display
            CHarnessConsumer *consumer = nullptr; // installed as the process default consumer for the session; null: none
    };

    struct SessionResult {
            int warnings = 0, errors = 0;
            std::vector<std::string> warningTexts, errorTexts;
            int width = 0, height = 0;
            std::vector<float> rgba; // 4 samples per pixel, row major; -1 where nothing was written
            int dataCalls = 0, finishCalls = 0;
    };

    // Runs one session. The harness installs a custom display, a box filter and the options above; the archive or the scene function sets
    // its own Projection and the world. Sessions run one after another in a process.
    SessionResult runSession(const SessionOptions &options);

    // The working directory of the running test (ctest sets it to build/tests/lights/work/<ctest name>)
    std::string workDir();

    // ---- the per-hider and -t:N selection --------------------------------------------------------------------------------------

    inline const char *const kHiders[] = {"reyes", "zbuffer", "raytrace"};

    struct CommandLine {
            std::string hider;                       // "" when no hider was named: the test runs every hider
            int threads = 1;                         // -t:N
            std::string section;                     // the first argument that is neither a hider nor -t:N
            std::vector<std::string> hiders() const; // {hider} or every hider
    };
    CommandLine parseCommandLine(int argc, char **argv);

} // namespace lighttest

#endif
