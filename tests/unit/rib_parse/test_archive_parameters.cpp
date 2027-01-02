// GitHub #559: the parameter lists of ReadArchive and ArchiveBegin are reserved. RISpec 3.2 and the 3.3 draft define no parameter
// for either call; PRMan's "string __handleid" on ArchiveBegin replaces the archive's name.
//
//   renderer_handleid      the renderer names the archive file by __handleid, not by the name argument, and warns about nothing
//   renderer_archivebegin  any other ArchiveBegin parameter gets one warning that names it (and nothing else)
//   renderer_readarchive   the same for RiReadArchiveV (the RIB grammar gives ReadArchive no list; this is the C API)
//   ribout_handleid        the RIB writer writes ArchiveBegin "<handleid>" and does not echo __handleid
//   renderer_bare          the bare "__handleid" of the C form counts too; "float __handleid" is an ignored parameter
//   ribout_bare            the same through the RIB parser into the writer
//   ribout_plain           without __handleid the writer is unchanged: the name and every parameter

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "common/memory.h"
#include "renderer.h"
#include "ri.h"
#include "riInterface.h"
#include "rib.h"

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

    std::vector<std::string> g_messages;

    void recordingHandler(int, int, const char *message) { g_messages.push_back(message != nullptr ? message : ""); }

    std::string slurp(const std::string &path) {
        std::ifstream f(path);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    bool exists(const std::string &path) { return std::ifstream(path).good(); }

    int countContaining(const char *text) {
        int n = 0;
        for (const std::string &m : g_messages)
            if (m.find(text) != std::string::npos)
                ++n;
        return n;
    }

    void rendererHandleId() {
        RiBegin(RI_NULL);
        RiErrorHandler(recordingHandler);
        const std::string dir = CRenderer::temporaryPath;
        std::remove((dir + "nameargument559.rib").c_str());
        std::remove((dir + "handleid559.rib").c_str());

        const char *handle = "handleid559.rib";
        RiArchiveBegin((RtToken) "nameargument559.rib", (RtToken) "string __handleid", &handle, RI_NULL);
        RiSphere(1, -1, 1, 360, RI_NULL);
        RiArchiveEnd();

        CHECK(exists(dir + "handleid559.rib"));
        CHECK(!exists(dir + "nameargument559.rib"));
        CHECK(slurp(dir + "handleid559.rib").find("Sphere 1 -1 1 360") != std::string::npos);
        CHECK(countContaining("defines no parameters") == 0);
        std::remove((dir + "handleid559.rib").c_str());
        RiEnd();
    }

    // PRMan's C form: the bare "__handleid" with an RtString value; another declared type is an ordinary ignored parameter
    void rendererBareHandleId() {
        RiBegin(RI_NULL);
        RiErrorHandler(recordingHandler);
        const std::string dir = CRenderer::temporaryPath;
        std::remove((dir + "barename559.rib").c_str());
        std::remove((dir + "barehandle559.rib").c_str());

        const char *handle = "barehandle559.rib";
        RiArchiveBegin((RtToken) "barename559.rib", (RtToken) "__handleid", &handle, RI_NULL);
        RiArchiveEnd();
        CHECK(exists(dir + "barehandle559.rib"));
        CHECK(!exists(dir + "barename559.rib"));
        CHECK(countContaining("defines no parameters") == 0);
        std::remove((dir + "barehandle559.rib").c_str());

        float f = 1;
        RiArchiveBegin((RtToken) "floatname559.rib", (RtToken) "float __handleid", &f, RI_NULL);
        RiArchiveEnd();
        CHECK(countContaining("defines no parameters") == 1);
        CHECK(countContaining("\"__handleid\"") == 1);
        std::remove((dir + "floatname559.rib").c_str());
        RiEnd();
    }

    void rendererArchiveBegin() {
        RiBegin(RI_NULL);
        RiErrorHandler(recordingHandler);
        const std::string dir = CRenderer::temporaryPath;
        std::remove((dir + "params559.rib").c_str());

        float f = 1;
        const char *handle = "params559.rib";
        RiArchiveBegin((RtToken) "unused559.rib", (RtToken) "float foo", &f, (RtToken) "string __handleid", &handle, (RtToken) "constant float bar", &f, RI_NULL);
        RiArchiveEnd();

        CHECK(countContaining("defines no parameters") == 1);
        CHECK(countContaining("\"foo\"") == 1);
        CHECK(countContaining("\"bar\"") == 1);
        CHECK(countContaining("__handleid") == 0);
        std::remove((dir + "params559.rib").c_str());
        RiEnd();
    }

    void rendererReadArchive() {
        RiBegin(RI_NULL);
        RiErrorHandler(recordingHandler);
        float f = 1;
        RiReadArchive((RtToken) "no-such-archive559.rib", nullptr, (RtToken) "float baz", &f, RI_NULL);
        CHECK(countContaining("ReadArchive defines no parameters") == 1);
        CHECK(countContaining("\"baz\"") == 1);
        g_messages.clear();
        RiReadArchive((RtToken) "no-such-archive559.rib", nullptr, RI_NULL);
        CHECK(countContaining("defines no parameters") == 0);
        RiEnd();
    }

    std::string writeThroughRibOut(const std::string &rib, const std::string &outFile, const std::string &srcFile) {
        {
            std::ofstream f(srcFile);
            f << rib;
        }
        RiBegin((RtToken)outFile.c_str());
        CRenderer::initDeclarations();
        globalArena.init();
        ribParse(srcFile.c_str(), nullptr);
        globalArena.tini();
        CRenderer::shutdownDeclarations();
        RiEnd();
        return slurp(outFile);
    }

    void riboutHandleId(ScopedTempDir &scratch) {
        const std::string text = writeThroughRibOut("ArchiveBegin \"name559\" \"string __handleid\" [\"handle559\"] \"float foo\" [2]\nArchiveEnd\n", scratch.path() + "/a.rib",
                                                    scratch.path() + "/a_src.rib");
        CHECK(text.find("ArchiveBegin \"handle559\"") != std::string::npos);
        CHECK(text.find("name559") == std::string::npos);
        CHECK(text.find("__handleid") == std::string::npos);
        CHECK(text.find("\"float foo\" [2") != std::string::npos);
        CHECK(text.find("ArchiveEnd") != std::string::npos);
    }

    void riboutBare(ScopedTempDir &scratch) {
        const std::string text = writeThroughRibOut("ArchiveBegin \"name559\" \"__handleid\" [\"bare559\"]\nArchiveEnd\n", scratch.path() + "/c.rib", scratch.path() + "/c_src.rib");
        CHECK(text.find("ArchiveBegin \"bare559\"") != std::string::npos);
        CHECK(text.find("name559") == std::string::npos);
        CHECK(text.find("__handleid") == std::string::npos);
    }

    void riboutPlain(ScopedTempDir &scratch) {
        const std::string text = writeThroughRibOut("ArchiveBegin \"name559\" \"float foo\" [2]\nArchiveEnd\n", scratch.path() + "/b.rib", scratch.path() + "/b_src.rib");
        CHECK(text.find("ArchiveBegin \"name559\"  \"float foo\" [2 ]") != std::string::npos);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    ScopedTempDir scratch("archive_parameters");
    if (mode == "renderer_handleid")
        rendererHandleId();
    else if (mode == "renderer_bare")
        rendererBareHandleId();
    else if (mode == "ribout_bare")
        riboutBare(scratch);
    else if (mode == "renderer_archivebegin")
        rendererArchiveBegin();
    else if (mode == "renderer_readarchive")
        rendererReadArchive();
    else if (mode == "ribout_handleid")
        riboutHandleId(scratch);
    else if (mode == "ribout_plain")
        riboutPlain(scratch);
    else {
        std::fprintf(stderr, "unknown mode '%s'\n", mode.c_str());
        return 2;
    }
    if (failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}
