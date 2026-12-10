// GitHub #284: the RIB writer's "##CreationDate" header is the wall-clock time to the second, so two writes of one scene that
// straddle a second boundary differ in that one line. The round-trip tests that check "the writer's output is stable" compare
// through ribTextWithoutCreationDate() (tests/support/ribTextCompare.h).
//
// This test makes the straddle deterministic instead of waiting for it: it writes one scene twice with 1.1 s between the
// writes and checks that
//   1. the two texts differ, and only in the ##CreationDate line (the control: the race is real, and the writer is not wrong);
//   2. ribTextWithoutCreationDate() removes exactly that line, so the texts are then byte for byte equal;
//   3. the helper changes nothing else (a text without the header, and a header-like line that is not at a line start).

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include <unistd.h>

#include "common/memory.h"
#include "renderer.h"
#include "ri.h"
#include "riInterface.h"
#include "rib.h"

#include "../../support/ribTextCompare.h"
#include "../../support/scopedTempDir.h"

static int failures = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                                   \
        }                                                                                 \
    } while (0)

namespace {

    std::string slurp(const std::string &path) {
        std::ifstream f(path);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    void parseIntoWriter(const std::string &rib, const std::string &out) {
        RiBegin((RtToken)out.c_str());
        CRenderer::initDeclarations();
        globalArena.init();
        ribParse(rib.c_str(), nullptr);
        globalArena.tini();
        CRenderer::shutdownDeclarations();
        RiEnd();
    }

    // The line of `text` that starts with ##CreationDate, with its newline.
    std::string creationLine(const std::string &text) {
        const std::string::size_type p = text.find("##CreationDate");
        if (p == std::string::npos)
            return "";
        const std::string::size_type e = text.find('\n', p);
        return text.substr(p, e == std::string::npos ? std::string::npos : e - p + 1);
    }

} // namespace

int main() {
    ScopedTempDir scratch("ribout_creationdate");
    const std::string dir = scratch.path();
    const std::string source = dir + "/source.rib", first = dir + "/first.rib", second = dir + "/second.rib";
    {
        std::ofstream f(source);
        f << "Option \"limits\" \"bucketsize\" [16 16]\n";
    }

    parseIntoWriter(source, first);
    usleep(1100000); // the next write is in another second, whatever the clock's phase
    parseIntoWriter(source, second);

    const std::string a = slurp(first), b = slurp(second);
    CHECK(!creationLine(a).empty() && !creationLine(b).empty());
    CHECK(creationLine(a) != creationLine(b)); // the header is what moved
    CHECK(a != b);                             // so the unmasked comparison is what failed in #284
    std::string aRest = a, bRest = b;
    aRest.erase(aRest.find(creationLine(a)), creationLine(a).size());
    bRest.erase(bRest.find(creationLine(b)), creationLine(b).size());
    CHECK(aRest == bRest); // and nothing else differs
    CHECK(ribTextWithoutCreationDate(a) == aRest);
    CHECK(ribTextWithoutCreationDate(a) == ribTextWithoutCreationDate(b));
    CHECK(ribTextWithoutCreationDate(a).find("bucketsize") != std::string::npos); // the control: the rest is kept
    CHECK(ribTextWithoutCreationDate(a).find("##Creator") != std::string::npos);  // the other header comments are kept

    // The helper drops that line only.
    CHECK(ribTextWithoutCreationDate("") == "");
    CHECK(ribTextWithoutCreationDate("A\nB\n") == "A\nB\n");
    CHECK(ribTextWithoutCreationDate("A\n##CreationDate x\nB\n") == "A\nB\n");
    CHECK(ribTextWithoutCreationDate("##CreationDate x") == "");                         // no trailing newline
    CHECK(ribTextWithoutCreationDate("A ##CreationDate x\n") == "A ##CreationDate x\n"); // not at a line start
    CHECK(ribTextWithoutCreationDate("##CreationDate a\n##CreationDate b\n") == "");

    unlink(source.c_str());
    unlink(first.c_str());
    unlink(second.c_str());
    rmdir(dir.c_str());

    if (failures) {
        std::fprintf(stderr, "FAILED: %d check(s)\n", failures);
        return 1;
    }
    return 0;
}
