// Spec 043 (PluginAbi_QuietVerdict, FR-017, O-11, tasks.md T048): the quiet overload of checkPluginVersion.
//
// A library that must not print (libRSLCompile) asks the version question without a report: the overload taking
// EPluginReport::Quiet returns the verdict the reporting overload returns, raises no diagnostic, and keeps no state (no cache: two
// calls give the same answer, and a reporting call afterwards still reports, because the quiet one stored nothing).
//
// Cases (a family supporting 1.0.0, host version 1.0.0): the host's own MAJOR (Accept), a newer MINOR (AcceptNewerMinor), another
// MAJOR (Reject) and 0 (MAJOR 0, below the family's minimum: Reject). Each is compared with the reporting overload under its own
// origin name (the reporting overload caches per origin).
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "common/diagnostics.h"
#include "common/pluginAbi.h"

namespace {

    int failures = 0;
#define EXPECT(cond)                                                              \
    do {                                                                          \
        if (!(cond)) {                                                            \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

    class CCountingSink : public CDiagnosticSink {
        public:
            int reports = 0;
            void report(EErrorCode, EDiagnosticSeverity, const char *) override { ++reports; }
    };

    const uint32_t kSupported[] = {OR_ABI_VERSION(1, 0, 0)};
    const SPluginFamily kFamily = {"quietfamily", "orQuietFamilyVersion", OR_ABI_VERSION(1, 0, 0), kSupported, 1, false};

} // namespace

int main() {
    CCountingSink sink;
    CDiagnosticSink *previous = installDiagnosticSink(&sink);

    const struct {
            const char *name;
            uint32_t declared;
            EPluginVerdict expected;
    } cases[] = {
        {"supported MAJOR", OR_ABI_VERSION(1, 0, 0), EPluginVerdict::Accept},
        {"newer MINOR", OR_ABI_VERSION(1, 7, 0), EPluginVerdict::AcceptNewerMinor},
        {"other MAJOR", OR_ABI_VERSION(2, 0, 0), EPluginVerdict::Reject},
        {"below the family's minimum", 0u, EPluginVerdict::Reject},
    };

    for (const auto &c : cases) {
        sink.reports = 0;
        const SPluginVersionVerdict q1 = checkPluginVersion(kFamily, c.declared, EPluginReport::Quiet);
        const SPluginVersionVerdict q2 = checkPluginVersion(kFamily, c.declared, EPluginReport::Quiet);
        EXPECT(sink.reports == 0); // nothing reported, however often it is asked
        EXPECT(q1.verdict == c.expected);
        EXPECT(q2.verdict == q1.verdict && q2.pluginVersion == q1.pluginVersion && q2.versioned == q1.versioned);

        // the reporting overload, under an origin of its own, answers the same
        const std::string origin = std::string("quiet-verdict-") + c.name;
        const SPluginVersionVerdict loud = checkPluginVersion(kFamily, c.declared, origin.c_str());
        EXPECT(loud.verdict == q1.verdict);
        EXPECT(loud.pluginVersion == q1.pluginVersion);
        EXPECT(loud.versioned == q1.versioned);
        if (c.expected != EPluginVerdict::Accept)
            EXPECT(sink.reports == 1); // the reporting entry reports once, the quiet ones did not
        else
            EXPECT(sink.reports == 0);

        // no cache: a quiet call after the reporting one is still quiet, and a reporting call for a fresh origin still reports
        const int before = sink.reports;
        (void)checkPluginVersion(kFamily, c.declared, EPluginReport::Quiet);
        EXPECT(sink.reports == before);
    }

    installDiagnosticSink(previous);
    if (failures != 0)
        return 1;
    printf("PluginAbi_QuietVerdict: ok\n");
    return 0;
}
