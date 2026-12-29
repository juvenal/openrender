// Spec 044, Phase 3: what the format tests share. Header only.
//
//   - the refusal texts of the layer-1 stamp (contracts/diagnostics.md section 5), written out here so that the three loaders and libRSLShade are
//     pinned to one text each (the maintainer, 2026-12-22: one message per case, in the same form for the .rslo and .slo loaders and for libRSLShade);
//   - the hand-written .rslo objects of tests/rsl2/objects (RSL2_OBJECT_DIR);
//   - small file helpers.
#ifndef TESTS_RSL2_FORMAT_SUPPORT_H
#define TESTS_RSL2_FORMAT_SUPPORT_H

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace rsl2fmt {

    // ---- the pinned texts -------------------------------------------------------------------------------------------------------------------
    // `objectVersion` is the version the object or module itself records ("2.0.0", "2.1.0", "2.2.0").
    inline std::string rsloFormatTooOld(const std::string &objectVersion) {
        return "a #!format line needs .rslo format 2.1.0 or newer (the object says " + objectVersion + ")";
    }
    inline std::string rsloResizableTooOld(const std::string &objectVersion) {
        return "a resizable variable needs .rslo format 2.1.0 or newer (the object says " + objectVersion + ")";
    }
    // The marker's value is a language level the reader does not run
    inline std::string rsloFormatUnknown(const std::string &level) {
        return "this renderer runs RSL format 1.0 and 2.0 and the object says format " + level;
    }
    inline std::string sloFormatUnknown(const std::string &level) {
        return "this renderer runs RSL format 1.0 and 2.0 and the module says format " + level;
    }
    inline std::string sloFormatTooOld(const std::string &moduleVersion) {
        return "a module with the node openrender.shader.format needs .slo format 2.3.0 or newer (the module says " + moduleVersion + ")";
    }

    // ---- files ------------------------------------------------------------------------------------------------------------------------------
    inline std::string readFile(const std::string &path) {
        std::ifstream f(path, std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }
    inline bool writeFile(const std::string &path, const std::string &text) {
        std::ofstream f(path, std::ios::binary);
        f << text;
        return static_cast<bool>(f);
    }
    inline std::string objectPath(const std::string &file) {
        const char *dir = std::getenv("RSL2_OBJECT_DIR");
        return std::string(dir != nullptr ? dir : ".") + "/" + file;
    }
    inline std::string objectBytes(const std::string &file) {
        return readFile(objectPath(file));
    }

    // One failure counter and a report line, as the other rsl2 programs do
    inline int &failures() {
        static int n = 0;
        return n;
    }
#define RSL2_EXPECT(cond)                                                      \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL: %s  (%s:%d)\n", #cond, __FILE__, __LINE__); \
            ++rsl2fmt::failures();                                             \
        }                                                                      \
    } while (0)
#define RSL2_EXPECT_MSG(cond, msg)                                                                   \
    do {                                                                                             \
        if (!(cond)) {                                                                               \
            std::ostringstream _o;                                                                   \
            _o << msg;                                                                               \
            fprintf(stderr, "FAIL: %s: %s  (%s:%d)\n", #cond, _o.str().c_str(), __FILE__, __LINE__); \
            ++rsl2fmt::failures();                                                                   \
        }                                                                                            \
    } while (0)

    inline bool contains(const std::string &haystack, const std::string &needle) {
        return haystack.find(needle) != std::string::npos;
    }

} // namespace rsl2fmt

#endif
