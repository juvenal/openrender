/**
 * src/libshader/tests/test_light_globals_scope.cpp
 *
 * Spec 059 (L, Cl and Ol in light blocks), Phase 2: the compiler's light-construct and
 * global-scope checks (contracts/compiler-light-constructs.md, FR-001 to FR-006, FR-023,
 * US2 and the compile half of US3).
 *
 * Shells out to the real oshader (subprocess, as test_oshader_cli_args.cpp does) so the test
 * sees the text and the exit status a user sees, for `.rslo` and, when the build has the JIT,
 * `--jit` (`.slo`): both formats go through the same front end, so every rule holds for both.
 *
 * Order of the table: the accepted fixtures first (a driver that refuses everything fails
 * them), then the refusals, then the byte-equality pairs.
 *
 * Environment (set by CMakeLists.txt):
 *   OSHADER_BIN      the oshader executable
 *   FIXTURE_DIR      src/libshader/tests/fixtures/light_globals
 *   SHADER_INCLUDES  shaders/includes (the shipped loc_illum_*.slh and standard.slh)
 *   HAVE_JIT         "1" when oshader can emit .slo
 */

#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#include "../../../tests/support/scopedTempDir.h"

static int g_passed = 0;
static int g_failed = 0;

#define CHECK(cond, ...)         \
    do {                         \
        if (cond) {              \
            ++g_passed;          \
        }                        \
        else {                   \
            printf("FAIL: ");    \
            printf(__VA_ARGS__); \
            printf("\n");        \
            ++g_failed;          \
        }                        \
    } while (0)

static std::string readFile(const std::string &path) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return {};
    std::string s;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        s.append(buf, n);
    fclose(f);
    return s;
}

static bool fileExists(const std::string &path) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    fclose(f);
    return true;
}

// One compile of one fixture in one format.
struct Run {
        int status = -1;    // oshader's exit status
        std::string log;    // stdout and stderr
        std::string output; // path of the output file
        bool made = false;  // the output file exists
        std::string bytes;  // its content
};

static std::string g_oshader, g_fixtures, g_includes, g_work;
static bool g_jit = false;

static Run compile(const std::string &fixture, bool jit) {
    Run r;
    const std::string stem = fixture.substr(0, fixture.rfind('.'));
    r.output = g_work + "/" + (jit ? "slo" : "rslo") + "/" + stem + (jit ? ".slo" : ".rslo");
    std::string logPath = r.output + ".log";
    unlink(r.output.c_str());
    std::string cmd = "\"" + g_oshader + "\" -q " + (jit ? "--jit " : "") + "-I \"" + g_fixtures + "\" -I \"" +
                      g_includes + "\" -o \"" + r.output + "\" \"" + g_fixtures + "/" + fixture + "\" >\"" + logPath +
                      "\" 2>&1";
    int rc = system(cmd.c_str());
    r.status = WIFEXITED(rc) ? WEXITSTATUS(rc) : -1;
    r.log = readFile(logPath);
    r.made = fileExists(r.output);
    if (r.made)
        r.bytes = readFile(r.output);
    return r;
}

// The lines of a log that carry " Error: ".
static int countErrors(const std::string &log) {
    int n = 0;
    size_t pos = 0;
    while ((pos = log.find(" Error: ", pos)) != std::string::npos) {
        ++n;
        pos += 8;
    }
    return n;
}

static bool hasDiagnostics(const std::string &log) {
    return log.find("Error") != std::string::npos || log.find("Warning") != std::string::npos;
}

// `loc` ("name.ext(line)") appears in the log as a whole path component: preceded by the start
// of a line or a '/'.
static bool hasLocation(const std::string &log, const std::string &loc) {
    size_t pos = 0;
    while ((pos = log.find(loc, pos)) != std::string::npos) {
        if (pos == 0 || log[pos - 1] == '/' || log[pos - 1] == '\n')
            return true;
        ++pos;
    }
    return false;
}

struct Refusal {
        const char *file;
        const char *text; // the message, from the keyword or the name on
        const char *loc;  // "<file>(<line>)" of the keyword, the call or the read
};

// Accepted fixtures: they must compile, in both formats, with no error. quiet: no Warning or
// Error line at all.
struct Accepted {
        const char *file;
        bool quiet;
};

int main() {
    printf("Spec 059: light constructs, global scope and builtin masks (the compiler's checks)\n");

    const char *bin = getenv("OSHADER_BIN");
    const char *fix = getenv("FIXTURE_DIR");
    const char *inc = getenv("SHADER_INCLUDES");
    const char *jit = getenv("HAVE_JIT");
    CHECK(bin && fix && inc, "OSHADER_BIN, FIXTURE_DIR and SHADER_INCLUDES must be set");
    if (!bin || !fix || !inc)
        return 1;
    g_oshader = bin;
    g_fixtures = fix;
    g_includes = inc;
    g_jit = jit && std::string(jit) == "1";

    ScopedTempDir scratch("light_globals_scope");
    const char *tmp = scratch.ok() ? scratch.path().c_str() : nullptr;
    CHECK(tmp != nullptr, "the scratch directory could not be made");
    if (!tmp)
        return 1;
    g_work = tmp;
    CHECK(system(("mkdir -p \"" + g_work + "/rslo\" \"" + g_work + "/slo\"").c_str()) == 0, "cannot create the work directories");

    std::vector<bool> formats = {false};
    if (g_jit)
        formats.push_back(true);

    // ------------------------------------------------------------------------------------
    // 1. Accepted: the positive controls and the cases that were never errors
    // ------------------------------------------------------------------------------------
    static const Accepted accepted[] = {
        // C1: the constructs where they belong
        {"surface_illuminance.sl", false},
        {"light_illuminate.sl", false},
        {"light_solar.sl", false},
        // US3.1: illuminance in the three volume shaders (the globals L, Cl, Ol are visible there)
        {"volume_illuminance_interior.sl", false},
        {"volume_illuminance_exterior.sl", false},
        {"volume_illuminance_atmosphere.sl", false},
        // FR-003: a function that is never called is never checked
        {"surface_with_unused_header.sl", false},
        {"surface_control.sl", false},
        // FR-004, FR-005: the same functions compile from a surface and when they are never called
        {"surface_calls_read_L_direct.sl", false},
        {"surface_calls_read_L_extern.sl", false},
        {"displacement_includes_unused_read_L_direct.sl", false},
        {"displacement_includes_unused_read_L_extern.sl", false},
        // US2.7: L, Cl, Ol outside any block compile and say nothing
        {"surface_reads_globals_outside_block.sl", true},
        // US2.6: the shipped headers
        {"surface_loc_illum_cel_diffuse.sl", false},
        {"surface_loc_illum_glossy.sl", false},
        {"surface_loc_illum_oren_nayar.sl", false},
        {"surface_loc_illum_ward_anisotropic.sl", false},
        {"surface_standard.sl", false},
        // FR-023: an unused builtin call in a header, mask 0 builtins, the corrected masks, a control
        {"displacement_with_unused_diffuse.sl", false},
        {"displacement_diffuse_control.sl", false},
        {"displacement_calls_bake3d.sl", false},
        {"displacement_calls_texture3d.sl", false},
        {"displacement_calls_attribute.sl", false},
        {"light_calls_Du.sl", false},
        {"light_calls_specularbrdf.sl", false},
        {"volume_calls_diffuse.sl", false},
        {"displacement_calls_Du.sl", false},
    };
    for (const Accepted &a : accepted) {
        for (bool useJit : formats) {
            Run r = compile(a.file, useJit);
            const char *fmt = useJit ? "slo" : "rslo";
            bool ok = r.status == 0 && r.made && countErrors(r.log) == 0 && (!a.quiet || !hasDiagnostics(r.log));
            CHECK(ok, "%s [%s] must compile quietly: status %d, output %s, %d error line(s)%s", a.file, fmt, r.status,
                  r.made ? "made" : "absent", countErrors(r.log), a.quiet && hasDiagnostics(r.log) ? ", diagnostics printed" : "");
            if (!ok && !r.log.empty())
                printf("      first output: %s\n", r.log.substr(0, r.log.find('\n', r.log.find('\n') + 1)).c_str());
        }
    }

    // ------------------------------------------------------------------------------------
    // 2. Refused: exactly one error, the message, the location, no output file
    // ------------------------------------------------------------------------------------
    static const Refusal refusals[] = {
        // C1, SC-002's five
        {"refuse_surface_illuminate.sl", "\"illuminate\" is valid only in light shaders, not in a surface shader",
         "refuse_surface_illuminate.sl(4)"},
        {"refuse_surface_solar.sl", "\"solar\" is valid only in light shaders, not in a surface shader",
         "refuse_surface_solar.sl(4)"},
        {"refuse_displacement_illuminance.sl",
         "\"illuminance\" is valid only in surface and volume shaders, not in a displacement shader",
         "refuse_displacement_illuminance.sl(5)"},
        {"refuse_light_illuminance.sl", "\"illuminance\" is valid only in surface and volume shaders, not in a light shader",
         "refuse_light_illuminance.sl(4)"},
        {"refuse_volume_illuminate.sl", "\"illuminate\" is valid only in light shaders, not in a volume shader",
         "refuse_volume_illuminate.sl(4)"},
        // US2.2 names imager (the article is the implementation's: only the head and the type are pinned)
        {"refuse_imager_illuminance.sl", "\"illuminance\" is valid only in surface and volume shaders, not in a", "refuse_imager_illuminance.sl(4)"},
        {"refuse_imager_illuminance.sl", "imager shader", "refuse_imager_illuminance.sl(4)"},
        // FR-003, US2.4: a function with illuminance called twice from a displacement: one error, at the keyword
        {"displacement_calls_illuminance_twice.sl",
         "\"illuminance\" is valid only in surface and volume shaders, not in a displacement shader",
         "displacement_calls_illuminance_twice.sl(6)"},
        // FR-004, FR-005, US2.5: a displacement reading L through a function, at the read's own file and line
        {"displacement_calls_read_L_direct.sl", "Variable \"L\" is not valid in this shader type", "read_L_direct.slh(4)"},
        {"displacement_calls_read_L_extern.sl", "Variable \"L\" is not valid in this shader type", "read_L_extern.slh(4)"},
        // FR-023, US2.8 and the corrected masks
        {"displacement_calls_diffuse.sl",
         "Function \"diffuse\" is valid only in surface and volume shaders, not in a displacement shader",
         "displacement_calls_diffuse.sl(4)"},
        {"displacement_calls_lightsource.sl",
         "Function \"lightsource\" is valid only in surface and volume shaders, not in a displacement shader",
         "displacement_calls_lightsource.sl(5)"},
        {"light_calls_ambient.sl", "Function \"ambient\" is valid only in surface and volume shaders, not in a light shader",
         "light_calls_ambient.sl(4)"},
    };
    std::string lastFile;
    for (const Refusal &c : refusals) {
        for (bool useJit : formats) {
            Run r = compile(c.file, useJit);
            const char *fmt = useJit ? "slo" : "rslo";
            int errors = countErrors(r.log);
            // A fixture that appears twice in the table (a message in two pieces) is compiled twice:
            // the error count is asserted on the first row only.
            bool firstRow = lastFile != c.file;
            if (firstRow) {
                CHECK(r.status != 0, "%s [%s] must be refused: exit status %d", c.file, fmt, r.status);
                CHECK(!r.made, "%s [%s] must leave no output file", c.file, fmt);
                CHECK(errors == 1, "%s [%s] must print exactly one error, printed %d", c.file, fmt, errors);
            }
            CHECK(r.log.find(c.text) != std::string::npos, "%s [%s] must say: %s", c.file, fmt, c.text);
            CHECK(hasLocation(r.log, c.loc), "%s [%s] must name the location %s", c.file, fmt, c.loc);
            if (firstRow && (r.status == 0 || errors != 1) && !r.log.empty())
                printf("      output: %s\n", r.log.substr(0, 300).c_str());
        }
        lastFile = c.file;
    }

    // ------------------------------------------------------------------------------------
    // 3. Byte equality: an uncalled function leaves no byte (FR-003, FR-023, US2.4, US2.9)
    // ------------------------------------------------------------------------------------
    static const char *const pairs[][2] = {
        {"surface_with_unused_header.sl", "surface_control.sl"},
        {"displacement_with_unused_diffuse.sl", "displacement_diffuse_control.sl"},
    };
    for (auto &p : pairs) {
        for (bool useJit : formats) {
            Run a = compile(p[0], useJit);
            Run b = compile(p[1], useJit);
            const char *fmt = useJit ? "slo" : "rslo";
            CHECK(a.made && b.made, "%s and %s [%s] must both compile", p[0], p[1], fmt);
            CHECK(a.made && b.made && a.bytes == b.bytes, "%s and %s [%s] must compile to the same bytes", p[0], p[1], fmt);
        }
    }

    printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
