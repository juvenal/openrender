/**
 * tests/rsl2/test_resizable.cpp
 *
 * Spec 044, Phase 9 (T121): the compile-level tests of a resizable array that need more than one row of test_malformed.cpp's table, through the public API of
 * RSLCompile.h. One program, one mode per ctest entry (argv[1]):
 *
 *   refusals   Rsl2_ResizableRefusals   a resizable array of structs (`S a[];`) and an array of structs with a computed length (`S a[n];`) are refused by name with the
 *                                       interim wording of diagnostics.md section 4 until Phase 11 (status UNSUPPORTED, category language, no object, one record, at the
 *                                       line of the declaration), and a resizable source compiled to .slo is a compile error that says so (R17: the opcodes of a resizable
 *                                       array are in kHandledOpcodes with a refusing branch; the .slo phase replaces it)
 *   names      Rsl2_Names_Resizable     a user function, variable, formal or shader parameter named like one of the six builtins (push, pop, resize, reserve, arraylength,
 *                                       capacity) wins over the builtin at the RSL 2.0 level: each source calls the name in a way the builtin would refuse (its first
 *                                       argument is not an array) and compiles with no record
 *   dso        Rsl2_Malformed_dso_resizable   tests/rsl2/dso/struct_op.c (environment RSL2_DSO_DIR): a resizable array given to a DSO operand is one error naming the
 *                                       operand and the array: `"struct_op" does not take a resizable array: "a"`, at the line of the call
 *
 * Usage: test_rsl2_resizable <refusals|names|dso>
 */

#include "api_compile.h"

using namespace apic;

namespace {

    void modeRefusals() {
        struct SRefusal {
                const char *file;
                uint32_t line;
                const char *message;
        };
        const SRefusal rows[] = {
            {"refuse_struct_resizable", 6, "not supported by this library version yet: a resizable array of structs (planned for spec 044)"},
            {"refuse_struct_computed", 5, "not supported by this library version yet: an array of structs with a computed length (planned for spec 044)"},
        };
        for (const SRefusal &row : rows) {
            SResult r = compileFile(probeSource(std::string("malformed/") + row.file + ".sl2"), OR_RSLC_LANGUAGE_RSL2);
            EXPECT_MSG(r.status == OR_STATUS_UNSUPPORTED && !r.haveObject, "%s: status %d, object %d (%s)", row.file, (int)r.status, (int)r.haveObject, r.describe().c_str());
            EXPECT_MSG(r.records.size() == 1, "%s: %zu records, want exactly one (%s)", row.file, r.records.size(), r.describe().c_str());
            bool found = false;
            for (const SRecord &rec : r.records)
                if (rec.category == OR_RSLC_CATEGORY_LANGUAGE && contains(rec.message, row.message) && rec.line == row.line && contains(rec.source, std::string(row.file) + ".sl2"))
                    found = true;
            EXPECT_MSG(found, "%s: no language record '%s' at line %u in the file; got: %s", row.file, row.message, row.line, r.describe().c_str());
        }
#ifdef RSL2_HAVE_JIT
        SResult s = compileFile(probeSource("malformed/slo_resizable.sl2"), OR_RSLC_LANGUAGE_RSL2, OR_RSLC_FORMAT_SLO);
        EXPECT_MSG(s.status != OR_STATUS_OK && !s.haveObject, "slo_resizable: status %d, object %d (%s)", (int)s.status, (int)s.haveObject, s.describe().c_str());
        bool found = false;
        for (const SRecord &rec : s.records)
            if (contains(rec.message, "resizable arrays in .slo (planned for spec 044)"))
                found = true;
        EXPECT_MSG(found, "slo_resizable: no record 'resizable arrays in .slo (planned for spec 044)'; got: %s", s.describe().c_str());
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
        fprintf(stderr, "usage: %s <refusals|names|dso>\n", argv[0]);
        return 2;
    }
    const std::string mode = argv[1];
    if (mode == "refusals")
        modeRefusals();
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
