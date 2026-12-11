/*
 * Spec 041 (light service), tasks.md T017: the in-process harness (see lightHarness.h).
 */
#include "lightHarness.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "ri/parse/ri.h"
#include "support/scopedTempDir.h"

namespace lighttest {

    // ---- checks ------------------------------------------------------------------------------------------------------------------

    int &failureCount() {
        static int n = 0;
        return n;
    }

    void fail(const char *file, int line, const std::string &what) {
        // a test that loops over thousands of samples can fail thousands of times: the first kMaxPrinted are shown, the rest are counted
        constexpr int kMaxPrinted = 40;
        const int n = ++failureCount();
        if (n <= kMaxPrinted)
            std::printf("FAIL %s:%d: %s\n", file, line, what.c_str());
        else if (n == kMaxPrinted + 1)
            std::printf("  ... further failed checks are counted and not printed\n");
    }

    bool checkInt(const char *file, int line, const char *expr, long long a, long long b) {
        if (a == b)
            return true;
        char text[256];
        std::snprintf(text, sizeof(text), "%s: %lld != %lld", expr, a, b);
        fail(file, line, text);
        return false;
    }

    bool checkBits(const char *file, int line, const char *expr, float a, float b) {
        if (bitsOf(a) == bitsOf(b))
            return true;
        char text[256];
        std::snprintf(text, sizeof(text), "%s: %.9g (0x%08x) != %.9g (0x%08x)", expr, (double)a, bitsOf(a), (double)b, bitsOf(b));
        fail(file, line, text);
        return false;
    }

    bool checkNear(const char *file, int line, const char *expr, double a, double b, double tolerance) {
        const double d = a > b ? a - b : b - a;
        if (d <= tolerance)
            return true;
        char text[256];
        std::snprintf(text, sizeof(text), "%s: %.9g != %.9g (tolerance %.3g)", expr, a, b, tolerance);
        fail(file, line, text);
        return false;
    }

    int result(const char *name) {
        if (failureCount() == 0) {
            std::printf("%s: ok\n", name);
            return 0;
        }
        std::printf("%s: %d check(s) failed\n", name, failureCount());
        return 1;
    }

    // ---- the recorder ------------------------------------------------------------------------------------------------------------

    void CRecorder::record(const RecordKey &key, const float *values, int count) {
        std::vector<uint32_t> bits((size_t)(count > 0 ? count : 0));
        for (int i = 0; i < count; ++i)
            bits[(size_t)i] = bitsOf(values[i]);
        std::lock_guard<std::mutex> lock(mutex_);
        auto inserted = map_.emplace(key, bits);
        if (!inserted.second) {
            ++duplicates_;
            if (inserted.first->second != bits)
                ++conflicts_;
        }
    }

    bool CRecorder::recordPoint(const openrender::shading::ClosureBatch &batch, int index, uint64_t lightKey, int ordinal, int k, const float *values, int count) {
        if (index < 0 || index >= batch.numPoints) {
            std::lock_guard<std::mutex> lock(mutex_);
            ++outOfRange_;
            return false;
        }
        RecordKey key;
        key.pointKey = batch.keys[index].full;
        key.lightKey = lightKey;
        key.ordinal = ordinal;
        key.k = k;
        record(key, values, count);
        return true;
    }

    RecordMap CRecorder::snapshot() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_;
    }
    size_t CRecorder::size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return map_.size();
    }
    long CRecorder::duplicates() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return duplicates_;
    }
    long CRecorder::conflicts() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return conflicts_;
    }
    long CRecorder::outOfRange() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return outOfRange_;
    }
    void CRecorder::clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        map_.clear();
        duplicates_ = conflicts_ = outOfRange_ = 0;
    }

    namespace {
        std::string describe(const RecordKey &k) {
            char text[160];
            std::snprintf(text, sizeof(text), "(point 0x%016llx, light 0x%016llx, ordinal %d, k %d)", (unsigned long long)k.pointKey, (unsigned long long)k.lightKey, k.ordinal,
                          k.k);
            return text;
        }
    } // namespace

    RecordComparison compareRecords(const RecordMap &a, const RecordMap &b) {
        RecordComparison c;
        auto ia = a.begin();
        auto ib = b.begin();
        auto note = [&c](const std::string &s) {
            if (c.firstDifference.empty())
                c.firstDifference = s;
        };
        while (ia != a.end() || ib != b.end()) {
            if (ib == b.end() || (ia != a.end() && ia->first < ib->first)) {
                ++c.onlyInA;
                note("only in the first map: " + describe(ia->first));
                ++ia;
            }
            else if (ia == a.end() || ib->first < ia->first) {
                ++c.onlyInB;
                note("only in the second map: " + describe(ib->first));
                ++ib;
            }
            else {
                ++c.compared;
                if (ia->second != ib->second) {
                    ++c.differing;
                    note("differs: " + describe(ia->first));
                }
                ++ia;
                ++ib;
            }
        }
        return c;
    }

    bool checkRecordsEqual(const char *file, int line, const char *what, const RecordMap &a, const RecordMap &b, size_t expectedCount) {
        bool ok = true;
        char text[320];
        if (expectedCount == 0) {
            std::snprintf(text, sizeof(text), "%s: the expected entry count is 0 (an empty comparison proves nothing)", what);
            fail(file, line, text);
            ok = false;
        }
        if (a.size() != expectedCount || b.size() != expectedCount) {
            std::snprintf(text, sizeof(text), "%s: %zu and %zu entries, expected %zu", what, a.size(), b.size(), expectedCount);
            fail(file, line, text);
            ok = false;
        }
        const RecordComparison c = compareRecords(a, b);
        if (!c.equal()) {
            std::snprintf(text, sizeof(text), "%s: %zu compared, %zu only in the first, %zu only in the second, %zu differing; first: %s", what, c.compared, c.onlyInA, c.onlyInB,
                          c.differing, c.firstDifference.c_str());
            fail(file, line, text);
            ok = false;
        }
        if (ok)
            std::printf("  %s: %zu entries compared, equal bit for bit\n", what, c.compared);
        return ok;
    }

    // ---- the consumer double ----------------------------------------------------------------------------------------------------

    void CHarnessConsumer::consume(CShadingContext &context, const openrender::shading::ClosureBatch &batch) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ++batches_;
            points_ += batch.numPoints;
            threads_.insert(std::this_thread::get_id());
        }
        if (hook_)
            hook_(context, batch, recorder_);
    }
    long CHarnessConsumer::batches() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return batches_;
    }
    long CHarnessConsumer::points() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return points_;
    }
    size_t CHarnessConsumer::threadCount() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return threads_.size();
    }
    void CHarnessConsumer::reset() {
        std::lock_guard<std::mutex> lock(mutex_);
        batches_ = points_ = 0;
        threads_.clear();
        recorder_.clear();
    }

    // ---- the session ------------------------------------------------------------------------------------------------------------

    namespace {
        struct SessionState {
                std::mutex lock;
                SessionResult result;
                int samples = 0;
        };
        SessionState &state() {
            static SessionState s;
            return s;
        }
        int g_displayHandle;

        void *displayStart(const char *, int width, int height, int numSamples, const char *, RtDisplayParameterFunction) {
            SessionState &s = state();
            std::lock_guard<std::mutex> lock(s.lock);
            s.result.width = width;
            s.result.height = height;
            s.result.rgba.assign((size_t)width * height * 4, -1.0f);
            s.samples = numSamples;
            return &g_displayHandle;
        }
        int displayData(void *handle, int x, int y, int w, int h, float *data) {
            if (handle != &g_displayHandle)
                return 0;
            SessionState &s = state();
            std::lock_guard<std::mutex> lock(s.lock);
            ++s.result.dataCalls;
            for (int j = 0; j < h; ++j)
                for (int i = 0; i < w; ++i)
                    for (int k = 0; k < 4 && k < s.samples; ++k)
                        s.result.rgba[((size_t)(y + j) * s.result.width + (x + i)) * 4 + k] = data[(j * w + i) * s.samples + k];
            return 1;
        }
        void displayFinish(void *handle) {
            if (handle != &g_displayHandle)
                return;
            SessionState &s = state();
            std::lock_guard<std::mutex> lock(s.lock);
            ++s.result.finishCalls;
        }
        void errorHandler(RtInt, RtInt severity, const char *message) {
            SessionState &s = state();
            std::lock_guard<std::mutex> lock(s.lock);
            if (severity == RIE_WARNING) {
                ++s.result.warnings;
                s.result.warningTexts.push_back(message);
            }
            else if (severity >= RIE_ERROR) {
                ++s.result.errors;
                s.result.errorTexts.push_back(message);
            }
        }
    } // namespace

    SessionResult runSession(const SessionOptions &o) {
        {
            SessionState &s = state();
            std::lock_guard<std::mutex> lock(s.lock);
            s.result = SessionResult();
            s.samples = 0;
        }
        // the archive is written to a scratch file that ScopedTempDir removes on every exit path
        ScopedTempDir scratch("light_harness");
        std::string archivePath;
        if (!o.rib.empty() && scratch.ok()) {
            archivePath = scratch.file("scene.rib");
            std::ofstream out(archivePath);
            out << o.rib;
        }

        if (o.consumer != nullptr)
            CShadingContext::setDefaultClosureConsumer(o.consumer);

        RtInt threads = o.threads;
        const char *format = o.format.c_str();
        RiBegin(RI_NULL);
        RiErrorHandler(errorHandler);
        RiOption(RI_LIMITS, RI_NUMTHREADS, &threads, RI_NULL);
        RiOption(RI_SHADERFORMAT, "default", &format, RI_NULL);
        if (!o.closureMode.empty()) {
            const char *m = o.closureMode.c_str();
            RiOption(RI_SHADE, RI_CLOSUREMODE, &m, RI_NULL);
        }
        RiHider(o.hider.c_str(), RI_NULL);
        if (o.hider == "raytrace") { // the raytrace hider's camera hits are cell shaded by default (spec 054): a test names its own choice
            RtString hitsMode = (RtString)o.cameraHits.c_str();
            RiOption((RtToken) "shadingrate", (RtToken) "string camerahits", &hitsMode, RI_NULL);
        }
        RiFormat(o.size, o.size, 1);
        RiPixelSamples((RtFloat)o.pixelSamples, (RtFloat)o.pixelSamples);
        RiPixelFilter(RiBoxFilter, 1, 1);
        RiCustomDisplay("lt-harness", RI_RGBA, displayStart, displayData, displayFinish, RI_NULL);
        if (!archivePath.empty())
            RiReadArchive(const_cast<RtString>(archivePath.c_str()), nullptr, RI_NULL);
        else if (o.scene)
            o.scene();
        RiEnd();

        if (o.consumer != nullptr)
            CShadingContext::setDefaultClosureConsumer(nullptr);

        SessionState &s = state();
        std::lock_guard<std::mutex> lock(s.lock);
        return s.result;
    }

    std::string readSourceFile(const std::string &relativePath) {
        std::ifstream in(std::string(LT_SOURCE_DIR) + "/" + relativePath);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        return text;
    }

    std::string workDir() {
        std::error_code ec;
        return std::filesystem::current_path(ec).string();
    }

    // ---- the per-hider and -t:N selection --------------------------------------------------------------------------------------

    std::vector<std::string> CommandLine::hiders() const {
        if (!hider.empty())
            return {hider};
        return std::vector<std::string>(std::begin(kHiders), std::end(kHiders));
    }

    CommandLine parseCommandLine(int argc, char **argv) {
        CommandLine c;
        for (int i = 1; i < argc; ++i) {
            const std::string a = argv[i];
            if (a.rfind("-t:", 0) == 0) {
                const int n = std::atoi(a.c_str() + 3);
                if (n > 0)
                    c.threads = n;
            }
            else if (a == "reyes" || a == "zbuffer" || a == "raytrace") {
                c.hider = a;
            }
            else if (c.section.empty()) {
                c.section = a;
            }
        }
        return c;
    }

} // namespace lighttest
