/**
 * tests/rsl2/test_struct_semicolon.cpp
 *
 * Spec 044, Phase 14 (FR-001; the maintainer's decision of 2026-12-27): the semicolon after the closing brace of a struct definition is optional, as Pixar's
 * "Structs in RSL" and FR-001 say. Each row is one source in which a struct definition stands before something else; the row is compiled twice at the RSL 2.0 level,
 * once with the semicolon (`struct t { ... };`) and once without (`struct t { ... }`), in every format the build can write (.rslo, and .slo with the JIT). Both
 * compiles must succeed with an object and no record, and the two objects must be byte for byte the same: the semicolon is no part of the program.
 *
 * Usage: test_rsl2_struct_semicolon <row>
 *   before_function       a definition at file scope, followed by a function
 *   before_shader         a definition at file scope, followed by the shader
 *   before_struct         a definition followed by another definition
 *   body_before_decl      a definition at the top of a function body, followed by a declaration that uses it
 *   body_before_statement a definition in a shader body, followed by an assignment
 *   body_before_struct    a definition in a body, followed by another definition
 *   body_then_empty       a definition written with a semicolon and followed by an empty statement (`;;`), which must still compile
 */

#include "api_compile.h"

using namespace apic;

namespace {

    struct SRow {
            const char *name;
            const char *source; // `@` stands where the optional semicolon goes
    };

    const SRow kRows[] = {
        {"before_function",
         "struct t { float a = 1; }@\n"
         "float f() { return 2; }\n"
         "surface s() { t v; Ci = v->a + f(); Oi = 1; }\n"},
        {"before_shader",
         "struct t { float a = 1; }@\n"
         "surface s() { t v; Ci = v->a; Oi = 1; }\n"},
        {"before_struct",
         "struct t { float a = 1; }@\n"
         "struct u { float b = 2; t m; }@\n"
         "surface s() { u v; Ci = v->b + v->m->a; Oi = 1; }\n"},
        {"body_before_decl",
         "float f() { struct t { float a = 3; }@ t v; return v->a; }\n"
         "surface s() { Ci = f(); Oi = 1; }\n"},
        {"body_before_statement",
         "surface s() { struct t { float a = 3; }@ float x; x = 4; Ci = x; Oi = 1; }\n"},
        {"body_before_struct",
         "surface s() { struct t { float a = 3; }@ struct u { float b = 4; }@ u w; Ci = w->b; Oi = 1; }\n"},
        {"body_then_empty",
         "surface s() { struct t { float a = 3; }@ ; ; t v; Ci = v->a; Oi = 1; }\n"},
    };

    std::string withMark(const std::string &source, const char *mark) {
        std::string out;
        for (char c : source) {
            if (c == '@')
                out += mark;
            else
                out += c;
        }
        return out;
    }

    void rowCompiles(const SRow &row, OrRslcFormat format, const char *formatName) {
        const std::string with = withMark(row.source, ";");
        const std::string without = withMark(row.source, "");
        const std::string name = std::string(row.name) + ".sl2";
        SResult a = compile(name, &with, OR_RSLC_LANGUAGE_RSL2, format, includeDirs());
        SResult b = compile(name, &without, OR_RSLC_LANGUAGE_RSL2, format, includeDirs());
        EXPECT_MSG(a.status == OR_STATUS_OK && a.haveObject && a.records.empty(), "%s %s with ';': %s", row.name, formatName, a.describe().c_str());
        EXPECT_MSG(b.status == OR_STATUS_OK && b.haveObject && b.records.empty(), "%s %s without ';': %s", row.name, formatName, b.describe().c_str());
        EXPECT_MSG(a.haveObject && b.haveObject && a.object == b.object, "%s %s: the objects with and without ';' differ (%zu and %zu bytes)", row.name, formatName,
                   a.object.size(), b.object.size());
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <row>\n", argv[0]);
        return 2;
    }
    const SRow *row = nullptr;
    for (const SRow &r : kRows)
        if (std::string(r.name) == argv[1])
            row = &r;
    if (row == nullptr) {
        fprintf(stderr, "unknown row %s\n", argv[1]);
        return 2;
    }
    rowCompiles(*row, OR_RSLC_FORMAT_RSLO, "rslo");
#ifdef RSL2_HAVE_JIT
    rowCompiles(*row, OR_RSLC_FORMAT_SLO, "slo");
#endif
    if (failures != 0) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("%s: ok\n", row->name);
    return 0;
}
