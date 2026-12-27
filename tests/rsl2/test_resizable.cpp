/**
 * tests/rsl2/test_resizable.cpp
 *
 * Spec 044, Phase 9 (T121): the compile-level tests of a resizable array that need more than one row of test_malformed.cpp's table, through the public API of
 * RSLCompile.h. One program, one mode per ctest entry (argv[1]):
 *
 *   compiles   Rsl2_ResizableCompiles   a resizable source compiles to .slo and to .rslo (Phase 10: the .slo refusal of R17 is gone). Phase 11 removed the two interim
 *                                       refusals this mode used to pin (a resizable array of structs and an array of structs with a computed length): Rsl2_NoInterimRefusals
 *                                       and the kCompiles row twin_struct_resizable of test_malformed.cpp take their place
 *   names      Rsl2_Names_Resizable     a user function, variable, formal or shader parameter named like one of the six builtins (push, pop, resize, reserve, arraylength,
 *                                       capacity) wins over the builtin at the RSL 2.0 level: each source calls the name in a way the builtin would refuse (its first
 *                                       argument is not an array) and compiles with no record
 *   dso        Rsl2_Malformed_dso_resizable   tests/rsl2/dso/struct_op.c (environment RSL2_DSO_DIR): a resizable array given to a DSO operand is one error naming the
 *                                       operand and the array: `"struct_op" does not take a resizable array: "a"`, at the line of the call
 *
 * Usage: test_rsl2_resizable <compiles|names|dso>
 */

#include "api_compile.h"

using namespace apic;

namespace {

    void modeCompiles() {
#ifdef RSL2_HAVE_JIT
        // a resizable source compiles to .slo since Phase 10 (it was refused with "resizable arrays in .slo (planned for spec 044)" before): an object, no record
        SResult s = compileFile(probeSource("malformed/slo_resizable.sl2"), OR_RSLC_LANGUAGE_RSL2, OR_RSLC_FORMAT_SLO);
        EXPECT_MSG(s.status == OR_STATUS_OK && s.haveObject && s.records.empty(), "slo_resizable as .slo: %s", s.describe().c_str());
        // the same source compiles to .rslo
        SResult o = compileFile(probeSource("malformed/slo_resizable.sl2"), OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(o.status == OR_STATUS_OK && o.haveObject, "slo_resizable as .rslo: %s", o.describe().c_str());
#endif
    }

    void modeNames() {
        for (const char *file : {"names_resizable_function", "names_resizable_variable", "names_resizable_formal", "names_resizable_parameter"}) {
            SResult r = compileFile(probeSource(std::string("malformed/") + file + ".sl2"), OR_RSLC_LANGUAGE_RSL2);
            EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject && r.records.empty(), "%s: %s", file, r.describe().c_str());
        }
    }

    void modeDso() {
        const std::vector<std::string> shadeops = {envOrDie("RSL2_DSO_DIR")};
        SResult a = compile(probeSource("malformed/dso_resizable.sl2"), nullptr, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_FORMAT_RSLO, includeDirs(), shadeops);
        EXPECT_MSG(a.status == OR_STATUS_ERROR && !a.haveObject, "dso_resizable: status %d, object %d (%s)", (int)a.status, (int)a.haveObject, a.describe().c_str());
        EXPECT_MSG(a.count(OR_RSLC_SEVERITY_ERROR) == 1, "dso_resizable: %zu error records (%s)", a.count(OR_RSLC_SEVERITY_ERROR), a.describe().c_str());
        bool found = false;
        for (const SRecord &r : a.records)
            if (r.severity == OR_RSLC_SEVERITY_ERROR && contains(r.message, "\"struct_op\" does not take a resizable array: \"a\"") && r.line == 7 && contains(r.source, "dso_resizable.sl2"))
                found = true;
        EXPECT_MSG(found, "dso_resizable: no '\"struct_op\" does not take a resizable array: \"a\"' at line 7; got: %s", a.describe().c_str());
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <compiles|names|dso>\n", argv[0]);
        return 2;
    }
    const std::string mode = argv[1];
    if (mode == "compiles")
        modeCompiles();
    else if (mode == "names")
        modeNames();
    else if (mode == "dso")
        modeDso();
    else {
        fprintf(stderr, "unknown mode %s\n", mode.c_str());
        return 2;
    }
    if (failures != 0) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("%s: ok\n", mode.c_str());
    return 0;
}
