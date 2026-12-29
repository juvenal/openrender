/**
 * tests/rsl2/test_stamp.cpp
 *
 * Spec 044, Phase 3 (T039 to T049), changed by GitHub #405: Rsl2_Stamp. Every object records the same format and says its language level; only the level differs
 * between an object that stays within RISpec 3.2 (1.0) and one that uses anything beyond (2.0).
 *
 *   plain       RSL 1 sources (a plain surface, an array, a surface reading `time`, a surface with diffuse()) compiled to .rslo and .slo under
 *               `auto`, `-std=rsl1` and `-std=rsl2`:
 *                 .rslo  the object begins `#!version 2.1.0` and `#!format 1.0`, and the three results are byte-identical
 *                 .slo   the format is 2.3.0, the marker node openrender.shader.format says "1.0", and the three results are byte-identical
 *                 the compile-time metadata says languageVersion "1.0" and the reader's view of the object (test_formats_info.cpp) agrees
 *   stamped     no layer-1 construct is used in these sources, so the compiler is made to believe one was used: the front end's observer sets
 *               CScriptContext::layer1Used from onContextReady (compile_support.h), on the same RSL 1 sources:
 *                 .rslo  `#!format 2.0` replaces `#!format 1.0`; every other byte is the plain object's (but the checked accesses of an array)
 *                 .slo   the marker node says "2.0"; the rest of the module equals the plain one with the two format nodes removed
 *                 the compile-time metadata says languageVersion "2.0"
 *   isolation   a stamped compile leaves no state: the next compile on the thread is plain again
 *
 * Mutation (T050, plan mutation 6): stamp every object. The plain rows go red.
 */

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../support/scopedTempDir.h"
#include "common/sloFormat.h"
#include "compile_support.h"
#include "format_support.h"
#ifdef RSL2_HAVE_JIT
#include "slo_builder.h"
#endif

using namespace rsl2fmt;
using rsl2c::compileSource;

namespace {

    struct SSource {
            const char *name;
            const char *text;
            bool checkedWhenStamped; // an element access of a layer-1 object is a checked one (R9, Phase 4): a stamp then changes more than the header
    };

    const SSource kSources[] = {
        {"plain", "surface probe()\n{\n    Ci = color(1, 0.5, 0.25);\n    Oi = Os;\n}\n", false},
        {"array", "surface probe()\n{\n    float a[3] = {1, 2, 3};\n    Ci = color(a[0], a[1], a[2]);\n    Oi = Os;\n}\n", true},
        {"time", "surface probe()\n{\n    Ci = color(time, 0.5, 0.25);\n    Oi = Os;\n}\n", false},
        {"diffuse", "surface probe()\n{\n    Ci = diffuse(normalize(N));\n    Oi = Os;\n}\n", false},
    };

    std::string describe(const rsl2c::SOutcome &o) {
        std::string s = "status " + std::to_string((int)o.status);
        for (const rsl2c::SRecord &r : o.records)
            s += "; " + r.text;
        return s;
    }

    const char *const kHeader10 = "#!version 2.1.0\n#!format 1.0\n";
    const char *const kHeader20 = "#!version 2.1.0\n#!format 2.0\n";

    void rsloCases(const SSource &src) {
        const rsl2c::SOutcome autoLevel = compileSource(src.text, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO);
        const rsl2c::SOutcome rsl1 = compileSource(src.text, OR_RSLC_LANGUAGE_RSL1, OR_RSLC_FORMAT_RSLO);
        const rsl2c::SOutcome rsl2 = compileSource(src.text, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_FORMAT_RSLO);
        RSL2_EXPECT_MSG(autoLevel.status == OR_STATUS_OK && autoLevel.haveObject, src.name << " .rslo (auto): " << describe(autoLevel));
        RSL2_EXPECT_MSG(rsl1.status == OR_STATUS_OK && rsl1.haveObject, src.name << " .rslo (rsl1): " << describe(rsl1));
        RSL2_EXPECT_MSG(rsl2.status == OR_STATUS_OK && rsl2.haveObject, src.name << " .rslo (-std=rsl2 on an RSL 1 source): " << describe(rsl2));
        if (!autoLevel.haveObject)
            return;
        RSL2_EXPECT_MSG(autoLevel.object.compare(0, strlen(kHeader10), kHeader10) == 0, src.name << " .rslo begins: " << autoLevel.object.substr(0, 40));
        RSL2_EXPECT_MSG(!contains(autoLevel.object, "resizable"), src.name << " .rslo carries a resizable word");
        RSL2_EXPECT_MSG(rsl1.object == autoLevel.object, src.name << " .rslo: -std=rsl1 differs from auto");
        RSL2_EXPECT_MSG(rsl2.object == autoLevel.object, src.name << " .rslo: -std=rsl2 differs from auto");
        RSL2_EXPECT_MSG(autoLevel.haveMetadata && autoLevel.metaLanguageVersion == "1.0", src.name << " .rslo languageVersion \"" << autoLevel.metaLanguageVersion << "\"");

        const rsl2c::SOutcome stamped = compileSource(src.text, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO, "probe.sl2", true);
        RSL2_EXPECT_MSG(stamped.status == OR_STATUS_OK && stamped.haveObject, src.name << " .rslo stamped: " << describe(stamped));
        if (stamped.haveObject) {
            const std::string expected = std::string(kHeader20) + autoLevel.object.substr(strlen(kHeader10));
            if (src.checkedWhenStamped) // only the header and the checked access opcodes differ
                RSL2_EXPECT_MSG(stamped.object.compare(0, strlen(kHeader20), kHeader20) == 0 && contains(stamped.object, "chkstoref") && !contains(stamped.object, "ftoa"), src.name << " .rslo stamped: not a header and checked accesses");
            else
                RSL2_EXPECT_MSG(stamped.object == expected, src.name << " .rslo stamped differs from the unstamped object by more than its first lines; begins: " << stamped.object.substr(0, 60));
            RSL2_EXPECT_MSG(stamped.haveMetadata && stamped.metaLanguageVersion == "2.0", src.name << " .rslo stamped languageVersion \"" << stamped.metaLanguageVersion << "\"");
        }

        const rsl2c::SOutcome again = compileSource(src.text, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO);
        RSL2_EXPECT_MSG(again.object == autoLevel.object, src.name << " .rslo: a stamped compile left its stamp on the next one");
    }

#ifdef RSL2_HAVE_JIT
    // The module's bytes with the version node and the marker node removed (what a stamp changes, and nothing else)
    std::string withoutStamp(const std::string &bytes) {
        llvm::LLVMContext context;
        auto buffer = llvm::MemoryBuffer::getMemBuffer(bytes, "module", false);
        auto module = llvm::parseBitcodeFile(buffer->getMemBufferRef(), context);
        if (!module)
            return "<unreadable>";
        for (const char *key : {"openrender.slo.format", "openrender.shader.format"})
            if (llvm::NamedMDNode *node = (*module)->getNamedMetadata(key))
                (*module)->eraseNamedMetadata(node);
        std::string out;
        llvm::raw_string_ostream os(out);
        llvm::WriteBitcodeToFile(**module, os);
        os.flush();
        return out;
    }

    void sloCases(const SSource &src, const std::string &dir) {
        const rsl2c::SOutcome autoLevel = compileSource(src.text, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_SLO);
        const rsl2c::SOutcome rsl1 = compileSource(src.text, OR_RSLC_LANGUAGE_RSL1, OR_RSLC_FORMAT_SLO);
        const rsl2c::SOutcome rsl2 = compileSource(src.text, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_FORMAT_SLO);
        RSL2_EXPECT_MSG(autoLevel.status == OR_STATUS_OK && autoLevel.haveObject, src.name << " .slo (auto): " << describe(autoLevel));
        RSL2_EXPECT_MSG(rsl1.status == OR_STATUS_OK, src.name << " .slo (rsl1): " << describe(rsl1));
        RSL2_EXPECT_MSG(rsl2.status == OR_STATUS_OK, src.name << " .slo (-std=rsl2 on an RSL 1 source): " << describe(rsl2));
        if (!autoLevel.haveObject)
            return;
        RSL2_EXPECT_MSG(rsl1.object == autoLevel.object, src.name << " .slo: -std=rsl1 differs from auto");
        RSL2_EXPECT_MSG(rsl2.object == autoLevel.object, src.name << " .slo: -std=rsl2 differs from auto");
        RSL2_EXPECT_MSG(autoLevel.haveMetadata && autoLevel.metaLanguageVersion == "1.0", src.name << " .slo languageVersion \"" << autoLevel.metaLanguageVersion << "\"");

        const std::string path = dir + "/" + src.name + "_auto.slo";
        writeFile(path, autoLevel.object);
        int fmt[3] = {0, 0, 0};
        RSL2_EXPECT_MSG(sloFormatOf(path, fmt) && fmt[0] == 2 && fmt[1] == 3, src.name << " .slo format " << fmt[0] << "." << fmt[1] << "." << fmt[2]);
        RSL2_EXPECT_MSG(sloHasNode(path, "openrender.shader.format"), src.name << " .slo has no marker node");

        const rsl2c::SOutcome stamped = compileSource(src.text, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_SLO, "probe.sl2", true);
        RSL2_EXPECT_MSG(stamped.status == OR_STATUS_OK && stamped.haveObject, src.name << " .slo stamped: " << describe(stamped));
        if (stamped.haveObject) {
            const std::string spath = dir + "/" + src.name + "_stamped.slo";
            writeFile(spath, stamped.object);
            int sfmt[3] = {0, 0, 0};
            RSL2_EXPECT_MSG(sloFormatOf(spath, sfmt) && sfmt[0] == 2 && sfmt[1] == 3, src.name << " .slo stamped format " << sfmt[0] << "." << sfmt[1] << "." << sfmt[2]);
            RSL2_EXPECT_MSG(sloHasNode(spath, "openrender.shader.format"), src.name << " .slo stamped has no marker node");
            RSL2_EXPECT_MSG(sloHasNode(spath, "openrender.shader.timeglobals") == sloHasNode(path, "openrender.shader.timeglobals"), src.name << " .slo stamped: the time-globals node moved");
            if (src.checkedWhenStamped) // the element accesses are the checked functions of the JIT (Phase 5): the symbol names are in the module's string table
                RSL2_EXPECT_MSG(contains(stamped.object, "op_chkstoref") && !contains(stamped.object, "op_ftoa") && !contains(autoLevel.object, "op_chkstoref"),
                                src.name << " .slo stamped: not the checked accesses, or the unstamped module has them");
            else
                RSL2_EXPECT_MSG(withoutStamp(stamped.object) == withoutStamp(autoLevel.object), src.name << " .slo stamped differs from the unstamped module by more than its two nodes");
            RSL2_EXPECT_MSG(stamped.haveMetadata && stamped.metaLanguageVersion == "2.0", src.name << " .slo stamped languageVersion \"" << stamped.metaLanguageVersion << "\"");
        }
        const rsl2c::SOutcome again = compileSource(src.text, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_SLO);
        RSL2_EXPECT_MSG(again.object == autoLevel.object, src.name << " .slo: a stamped compile left its stamp on the next one");
    }
#endif

} // namespace

int main(int argc, char **argv) {
    setvbuf(stderr, nullptr, _IOLBF, 0);
    if (argc != 2 || (std::string(argv[1]) != "stamp")) {
        fprintf(stderr, "usage: test_rsl2_stamp stamp\n");
        return 2;
    }
    for (const SSource &src : kSources)
        rsloCases(src);
#ifdef RSL2_HAVE_JIT
    if (rsl2c::jitAvailable()) {
        ScopedTempDir dir("rsl2_stamp");
        for (const SSource &src : kSources)
            sloCases(src, dir.path());
    }
#endif
    if (failures() != 0) {
        fprintf(stderr, "test_rsl2_stamp: %d failure(s)\n", failures());
        return 1;
    }
    printf("test_rsl2_stamp stamp: ok\n");
    return 0;
}
