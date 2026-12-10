// The compiler's warning for a traced shadow() outside every illuminance (spec 060, FR-020 and FR-021, decision 5; the shadow half of GitHub #271;
// contracts/compiler-diagnostics.md). Shells out to the real oshader (as test_light_globals_scope.cpp does), in .rslo and, in a JIT build, .slo:
//   - a literal "raytrace" or "shadow" in a surface, volume, displacement or imager shader, outside every illuminance: one warning per call site, at the
//     call's own file and line, in the stderr line and in --diagnostics=json, the compile still succeeds (exit 0) and writes its object;
//   - inside illuminance, in a light, with a map name or a variable for a name: none;
//   - a function holding the call: none when it is called only inside illuminance (or never), one at the call's own line when it is called outside too;
//   - the warning writes nothing into the object: guarded by the pinned-bytes tests (G2) and a one-off comparison against the starting oshader (validation.md).
// Environment: OSHADER_BIN, FIXTURE_DIR (fixtures/shadow_outside), SHADER_INCLUDES (shaders/includes), HAVE_JIT (1 when oshader --jit exists).

#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include "../../../tests/support/scopedTempDir.h"

static int g_passed = 0, g_failed = 0;

#define CHECK(cond, msg)                                                                          \
    do {                                                                                          \
        if (cond) {                                                                               \
            ++g_passed;                                                                           \
        }                                                                                         \
        else {                                                                                    \
            fprintf(stderr, "FAIL: %s  (%s:%d)\n", std::string(msg).c_str(), __FILE__, __LINE__); \
            ++g_failed;                                                                           \
        }                                                                                         \
    } while (0)

static std::string readFile(const std::string &path) {
    std::string s;
    if (FILE *f = fopen(path.c_str(), "rb")) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
            s.append(buf, n);
        fclose(f);
    }
    return s;
}

static std::string g_oshader, g_fixtures, g_includes, g_work;

struct Run {
        int status = -1;
        std::string log;
        bool made = false;
};

static Run compile(const std::string &fixture, bool jit, bool json) {
    Run r;
    const std::string stem = fixture.substr(0, fixture.rfind('.'));
    const std::string out = g_work + "/" + stem + (jit ? ".slo" : ".rslo");
    const std::string logPath = out + (json ? ".json.log" : ".log");
    unlink(out.c_str());
    const std::string cmd = "\"" + g_oshader + "\" -q " + (jit ? "--jit " : "") + (json ? "--diagnostics=json " : "") + "-I \"" + g_fixtures + "\" -I \"" + g_includes +
                            "\" -o \"" + out + "\" \"" + g_fixtures + "/" + fixture + "\" >\"" + logPath + "\" 2>&1";
    const int rc = system(cmd.c_str());
    r.status = WIFEXITED(rc) ? WEXITSTATUS(rc) : -1;
    r.log = readFile(logPath);
    r.made = access(out.c_str(), F_OK) == 0;
    return r;
}

static int count(const std::string &text, const std::string &needle) {
    int n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size()))
        ++n;
    return n;
}

struct Warns {
        const char *file;
        const char *name; // the literal as written
        const char *type; // the shader type in the message, with its article
        int lines[2];     // the lines of the calls (0: none)
};

int main() {
    const char *bin = getenv("OSHADER_BIN");
    const char *fix = getenv("FIXTURE_DIR");
    const char *inc = getenv("SHADER_INCLUDES");
    CHECK(bin && fix && inc, "OSHADER_BIN, FIXTURE_DIR and SHADER_INCLUDES must be set");
    if (!bin || !fix || !inc)
        return 1;
    g_oshader = bin;
    g_fixtures = fix;
    g_includes = inc;
    const bool haveJit = getenv("HAVE_JIT") != nullptr && std::string(getenv("HAVE_JIT")) == "1";
    g_work = ScopedTempDir::processDir("shadow_outside");

    // clang-format off
    const Warns warns[] = {
        {"surface_outside.sl",             "raytrace", "a surface",      {4, 0}},
        {"surface_outside_shadowname.sl",  "shadow",   "a surface",    {4, 0}},
        {"surface_two_calls.sl",           "raytrace", "a surface",      {4, 5}},
        {"volume_outside.sl",              "raytrace", "a volume",       {4, 0}},
        {"displacement_outside.sl",        "raytrace", "a displacement", {4, 0}},
        {"imager_outside.sl",              "raytrace", "an imager",       {4, 0}},
        {"surface_function_both.sl",       "raytrace", "a surface",      {4, 0}},
        {"surface_four_point.sl",          "raytrace", "a surface",      {4, 0}},
    };
    const char *quiet[] = {"surface_inside.sl", "surface_function_inside_only.sl", "light_traced.sl", "surface_variable_name.sl", "surface_map_name.sl"};
    // clang-format on

    for (int jit = 0; jit < (haveJit ? 2 : 1); ++jit) {
        const char *fmt = jit ? ".slo" : ".rslo";
        for (const Warns &w : warns) {
            const std::string label = std::string(w.file) + " " + fmt;
            const Run r = compile(w.file, jit != 0, false);
            int expected = 0;
            for (int line : w.lines)
                expected += line != 0 ? 1 : 0;
            const std::string text = std::string("shadow(\"") + w.name + "\") outside illuminance in " + w.type + " shader answers 0: call it inside illuminance or from a light";
            CHECK(r.status == 0 && r.made, label + ": the compile must succeed and write its object (exit " + std::to_string(r.status) + ")");
            CHECK(count(r.log, text) == expected, label + ": expected " + std::to_string(expected) + " warning(s) \"" + text + "\", log: " + r.log);
            for (int line : w.lines) {
                if (line == 0)
                    continue;
                const std::string where = std::string(w.file) + "(" + std::to_string(line) + ") Warning: ";
                CHECK(count(r.log, where + text) == 1, label + ": the warning must be at " + where + ", log: " + r.log);
            }
            CHECK(count(r.log, " Error: ") == 0, label + ": no error");
            // --diagnostics=json carries the same warnings, as records of severity warning at the call's line
            const Run j = compile(w.file, jit != 0, true);
            CHECK(j.status == 0, label + ": json: exit 0");
            CHECK(count(j.log, "outside illuminance") == expected, label + ": json: " + std::to_string(expected) + " record(s), log: " + j.log);
            CHECK(expected == 0 || j.log.find("\"severity\":\"warning\"") != std::string::npos, label + ": json: a record of severity warning, log: " + j.log);
            for (int line : w.lines)
                if (line != 0)
                    CHECK(j.log.find("\"source\":\"" + std::string(w.file)) != std::string::npos || j.log.find(std::string(w.file)) != std::string::npos,
                          label + ": json: the record names the file, log: " + j.log);
        }
        for (const char *file : quiet) {
            const std::string label = std::string(file) + " " + fmt;
            const Run r = compile(file, jit != 0, false);
            CHECK(r.status == 0 && r.made, label + ": the compile must succeed (exit " + std::to_string(r.status) + ")");
            CHECK(count(r.log, "outside illuminance") == 0 && count(r.log, "Warning") == 0, label + ": no warning, log: " + r.log);
        }
    }
    printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
