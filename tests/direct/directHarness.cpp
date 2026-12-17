/*
 * Spec 042, tasks.md T018: the harness of the direct tests. See directHarness.h.
 */
#include "directHarness.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>

#include "mcSeeds.h" // compiled here so that the header is built with the library, whether or not a test includes it yet

namespace directtest {

    std::string readSourceFile(const std::string &relativePath) {
        std::ifstream in(std::string(DR_SOURCE_DIR) + "/" + relativePath);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }

    std::string readSceneFile(const std::string &name) { return readSourceFile("tests/direct/scenes/" + name); }

    std::unique_ptr<ScopedTempDir> scratchDir(const std::string &prefix) { return std::make_unique<ScopedTempDir>(prefix); }

    float pixelAt(const SessionResult &image, int x, int y, int c) {
        if (x < 0 || y < 0 || c < 0 || c > 3 || x >= image.width || y >= image.height)
            return -1.0f;
        const size_t at = ((size_t)y * image.width + x) * 4 + c;
        return at < image.rgba.size() ? image.rgba[at] : -1.0f;
    }

    double blockMean(const SessionResult &image, int x, int y, int w, int h, int c) {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        if (w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > image.width || y + h > image.height)
            return nan;
        double sum = 0;
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
                sum += pixelAt(image, x + i, y + j, c);
        return sum / ((double)w * h);
    }

    int toByte(float sample) {
        if (!(sample > 0.0f))
            return 0; // also NaN
        if (sample >= 1.0f)
            return 255;
        return (int)std::lround(sample * 255.0f);
    }

    ImageComparison compareImages(const SessionResult &a, const SessionResult &b) {
        ImageComparison r;
        r.sameSize = a.width == b.width && a.height == b.height && a.rgba.size() == b.rgba.size();
        if (!r.sameSize)
            return r;
        const size_t pixels = a.rgba.size() / 4;
        for (size_t p = 0; p < pixels; ++p) {
            bool differs = false;
            for (int c = 0; c < 4; ++c) {
                const float x = a.rgba[p * 4 + c], y = b.rgba[p * 4 + c];
                if (std::memcmp(&x, &y, sizeof(float)) != 0) {
                    differs = true;
                    r.maxAbsolute = std::max(r.maxAbsolute, std::fabs((double)x - (double)y));
                }
            }
            ++r.compared;
            if (differs)
                ++r.differing;
        }
        return r;
    }

    bool checkImagesWithin(const char *file, int line, const char *what, const SessionResult &a, const SessionResult &b, size_t expectedPixels, double tolerance) {
        const ImageComparison c = compareImages(a, b);
        char text[320];
        if (!c.sameSize) {
            std::snprintf(text, sizeof(text), "%s: the images differ in size (%dx%d against %dx%d)", what, a.width, a.height, b.width, b.height);
            fail(file, line, text);
            return false;
        }
        if (expectedPixels == 0 || c.compared != expectedPixels) {
            std::snprintf(text, sizeof(text), "%s: compared %zu pixels, expected %zu (an empty comparison proves nothing)", what, c.compared, expectedPixels);
            fail(file, line, text);
            return false;
        }
        const bool ok = tolerance > 0.0 ? c.maxAbsolute <= tolerance : c.differing == 0;
        if (!ok) {
            std::snprintf(text, sizeof(text), "%s: %zu of %zu pixels differ, largest difference %.9g (tolerance %.9g)", what, c.differing, c.compared, c.maxAbsolute, tolerance);
            fail(file, line, text);
        }
        return ok;
    }

} // namespace directtest
