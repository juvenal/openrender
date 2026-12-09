// Spec 043 (Compiler_CxxWrapper, FR-008, tasks.md T053): a compile through RSLCompile.hpp. The header alone is also compiled as C++20
// with -Wall -Wextra -Werror by check_header.cmake; this program is built with the same flags and runs a file compile through the
// wrapper: RAII session and result, the options, the diagnostics as values, the callback adaptor (an exception thrown by the user's
// callable is dropped, never unwinding into the library) and the Phase 2 refusals of memory input.
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "RSLCompile.hpp"

namespace {
    int failures = 0;
#define EXPECT(cond)                                                          \
    do {                                                                      \
        if (!(cond)) {                                                        \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
            ++failures;                                                       \
        }                                                                     \
    } while (0)
} // namespace

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: test_cxx_wrapper <clean.sl> <two_records.sl>\n");
        return 2;
    }
    using namespace openrender::rslc;
    EXPECT(apiVersion() == OR_RSLC_API_VERSION);
    EXPECT((capabilities().formats & (1u << OR_RSLC_FORMAT_RSLO)) != 0);

    std::vector<Diagnostic> seen;
    int thrown = 0;
    Session session = Session::create({}, [&](const Diagnostic &d) {
        seen.push_back(d);
        ++thrown;
        throw std::runtime_error("a user callback that throws"); // dropped by the adaptor
    });
    EXPECT(session.status() == OR_STATUS_OK);

    Result ok = session.compileFileToFile(argv[1], "cxx-wrapper-out.rslo");
    EXPECT(ok.status() == OR_STATUS_OK && static_cast<bool>(ok));
    EXPECT(ok.shaderName() == "cleandiag");
    EXPECT(ok.shaderType() == OR_RSLC_SHADER_SURFACE);
    EXPECT(ok.errors() == 0 && ok.warnings() == 0);
    EXPECT(ok.diagnostics().empty());

    Result bad = session.compileFileToFile(argv[2], "cxx-wrapper-bad.rslo");
    EXPECT(bad.status() == OR_STATUS_ERROR);
    EXPECT(!bad);
    EXPECT(bad.errors() >= 1 && bad.warnings() == 1);
    const std::vector<Diagnostic> list = bad.diagnostics();
    EXPECT(list.size() >= 2);
    EXPECT(list.size() == seen.size()); // the callback saw each record, although it threw every time
    EXPECT(thrown == (int)seen.size());
    EXPECT(!list.empty() && list[0].severity == OR_RSLC_SEVERITY_WARNING && list[0].line == 4);

    // memory input and output (Phase 3): the object is in the result; language detection answers a level (Phase 5)
    Result memory = session.compileMemory("surface s() { Ci = 1; Oi = 1; }", "mem.sl");
    EXPECT(memory.status() == OR_STATUS_OK);
    EXPECT(!memory.object().empty());
    auto detected = session.detect("surface s() { Ci = 1; Oi = 1; }", "mem.sl");
    EXPECT(detected.second.status() == OR_STATUS_OK);
    EXPECT(detected.first == OR_RSLC_LANGUAGE_RSL1);

    // a session that failed to create is a value too
    Session none;
    EXPECT(none.status() != OR_STATUS_OK);
    Result nothing = none.compileFile(argv[1]);
    EXPECT(nothing.status() != OR_STATUS_OK);

    if (failures != 0)
        return 1;
    printf("Compiler_CxxWrapper: ok\n");
    return 0;
}
