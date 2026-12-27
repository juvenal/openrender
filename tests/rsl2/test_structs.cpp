/**
 * tests/rsl2/test_structs.cpp
 *
 * Spec 044, Phase 6 (T077): the compile-time behaviour of structs, through the public API of RSLCompile.h. One program, one mode per ctest entry (argv[1]).
 * Every expectation is derived by hand from contracts/language.md sections 1 to 4 and contracts/diagnostics.md section 2.
 *
 *   include        Rsl2_IncludeStruct          include_struct.sl2 includes include/struct_header.h, whose struct has a member with no default on line 5: one
 *                                              error, in the header, at line 5 (not at the #include), status ERROR, no object
 *   scope          Rsl2_struct_scope_Compile   struct_scope.sl2 compiles with no record at all (a definition in a function body, an identical repeat in one
 *                                              scope, an inner definition that hides an outer one, a variable named like a struct before and after its
 *                                              declaration and in an inner block); two functions that each define a struct of one name differently are two
 *                                              scopes; an identical repeat at file scope; a struct and a variable of one name in different scopes
 *   levels         Rsl2_struct_levels          language.md section 1: a struct source under `auto` and under -std=rsl2 is stamped (#!format 2.0, version 2.1.0)
 *                                              and the two objects are identical; under -std=rsl1 it is an ordinary parse error (no object, no "planned for
 *                                              spec" refusal); an RSL 1 source with no struct is unstamped under -std=rsl2 and under `auto`, the same object
 *   rsl1tokens     Rsl2_Rsl1TokensUnchanged    `struct` is a keyword and `->` a token at the RSL 2.0 level only: at the RSL 1 level (-std=rsl1 and `auto` over
 *                                              a source with no struct definition) a variable named `struct` compiles, and `a->b` is the syntax error it
 *                                              always was (an error, no object). A guard of what must not change: it passes on the tree before the
 *                                              implementation too (the RSL 2.0 text of `->` on a non-struct is Rsl2_Malformed_struct_arrow_nonstruct)
 *   compare_ops    Rsl2_struct_compare_Opcodes struct_compare.sl2: a struct `==` and `!=` are one comparison per leaf joined by `and` (feql, veql, meql, seql,
 *                                              acmpf for the member array) and no new opcode of a struct; the all-uniform struct of mode 4 compares
 *                                              with uniform destinations (no varying result: the object compiles)
 *   array_compare_ops Rsl2_struct_array_compare_Opcodes   (Phase 8) `==` of two arrays of structs of three leaves is three acmpf joined by two `and`, and
 *                                              no opcode of a struct
 *   resizable_ops  Rsl2_struct_resizable_Opcodes   (Phase 11) a resizable array of a struct of five leaves (three float, one color, one string): `resize` is one
 *                                              raresizedef per leaf (flavour by the leaf's type) and no raresize; `S b[n]` is a rareset and a raresizedef per leaf;
 *                                              `==` with a resizable side is one racmp per leaf joined by `and` (a fixed array against a resizable one too), and no
 *                                              acmp; a resizable array of a basic type keeps raresize; no opcode names a struct
 */

#include "api_compile.h"

using namespace apic;

namespace {

    void modeInclude() {
        SResult r = compileFile(probeSource("shaders/include_struct.sl2"), OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(r.status == OR_STATUS_ERROR && !r.haveObject, "status %d, object %d (%s)", (int)r.status, (int)r.haveObject, r.describe().c_str());
        EXPECT_MSG(r.count(OR_RSLC_SEVERITY_ERROR) == 1, "%zu error records (%s)", r.count(OR_RSLC_SEVERITY_ERROR), r.describe().c_str());
        bool found = false;
        for (const SRecord &rec : r.records)
            if (rec.severity == OR_RSLC_SEVERITY_ERROR && rec.message == "struct member \"b\" needs a default value" && rec.line == 5 && contains(rec.source, "struct_header.h"))
                found = true;
        EXPECT_MSG(found, "no 'struct member \"b\" needs a default value' at struct_header.h line 5; got: %s", r.describe().c_str());
        // the same under `auto`: the header's struct makes it RSL 2.0, and the error is the same record
        SResult a = compileFile(probeSource("shaders/include_struct.sl2"), OR_RSLC_LANGUAGE_AUTO);
        EXPECT_MSG(a.status == OR_STATUS_ERROR && a.count(OR_RSLC_SEVERITY_ERROR) == 1, "auto: %s", a.describe().c_str());
    }

    void expectClean(const char *what, const SResult &r, bool wantStamp) {
        EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject, "%s: %s", what, r.describe().c_str());
        EXPECT_MSG(r.records.empty(), "%s: %zu record(s): %s", what, r.records.size(), r.describe().c_str());
        if (r.haveObject)
            EXPECT_MSG(stamped(r.object) == wantStamp, "%s: stamp %d, want %d", what, (int)stamped(r.object), (int)wantStamp);
    }

    void modeScope() {
        expectClean("struct_scope.sl2", compileFile(probeSource("shaders/struct_scope.sl2"), OR_RSLC_LANGUAGE_RSL2), true);

        // two functions that each define their own `T`, differently: two scopes, no repeat
        const std::string twoScopes =
            "float f()\n{\n    struct T { float a = 1; };\n    T t;\n    return t->a;\n}\n"
            "float g()\n{\n    struct T { float a = 2; float b = 3; };\n    T t;\n    return t->a + t->b;\n}\n"
            "surface twoscopes() { Ci = f() + g(); Oi = 1; }\n";
        expectClean("two scopes", compileText("two_scopes.sl2", twoScopes, OR_RSLC_LANGUAGE_RSL2), true);

        // an identical repeat at file scope is ignored: no record, and the struct is still usable
        const std::string repeat = "struct T { float a = 1; float arr[2] = {1, 2}; varying float v = 0; string s = \"x\"; };\n"
                                   "struct T { float a = 1; float arr[2] = {1, 2}; varying float v = 0; string s = \"x\"; };\n"
                                   "surface repeat() { T t; Ci = t->a; Oi = 1; }\n";
        expectClean("identical repeat", compileText("repeat.sl2", repeat, OR_RSLC_LANGUAGE_RSL2), true);

        // a struct and a variable of one name in different scopes: the function's variable does not hide the type of the shader
        const std::string names = "float f() { float T = 2; return T; }\n"
                                  "struct T { float a = 1; };\n"
                                  "surface names() { T t; Ci = t->a + f(); Oi = 1; }\n";
        expectClean("a variable named like a struct in another scope", compileText("names.sl2", names, OR_RSLC_LANGUAGE_RSL2), true);

        // an inner definition hides an outer one only inside its scope: the outer one is back after the function
        const std::string hide = "struct T { float a = 1; };\n"
                                 "float f() { struct T { float a = 2; float b = 3; }; T t; return t->b; }\n"
                                 "surface hide() { T t; Ci = t->a + f(); Oi = 1; }\n";
        expectClean("inner hides outer", compileText("hide.sl2", hide, OR_RSLC_LANGUAGE_RSL2), true);
    }

    const char *const kStructSource =
        "struct P { float a = 1; float b = 2; };\n"
        "surface s()\n"
        "{\n"
        "    P p;\n"
        "    Ci = p->a + p->b;\n"
        "    Oi = 1;\n"
        "}\n";

    void modeLevels() {
        const std::string text = kStructSource;
        SResult a = compileText("p.sl2", text, OR_RSLC_LANGUAGE_AUTO);
        SResult two = compileText("p.sl2", text, OR_RSLC_LANGUAGE_RSL2);
        SResult one = compileText("p.sl2", text, OR_RSLC_LANGUAGE_RSL1);
        EXPECT_MSG(a.status == OR_STATUS_OK && a.haveObject, "auto: %s", a.describe().c_str());
        EXPECT_MSG(two.status == OR_STATUS_OK && two.haveObject, "-std=rsl2: %s", two.describe().c_str());
        EXPECT_MSG(stamped(a.object) && stamped(two.object), "a struct object is not stamped (auto %d, rsl2 %d)", (int)stamped(a.object), (int)stamped(two.object));
        EXPECT_MSG(a.object == two.object, "auto and -std=rsl2 differ on a struct source");
        EXPECT_MSG(contains(a.object, "#!version 2.1.0") || contains(a.object, "#!version 2.1"), "the object does not record the .rslo format 2.1");
        EXPECT_MSG(one.status == OR_STATUS_ERROR && !one.haveObject, "-std=rsl1: status %d, object %d (%s)", (int)one.status, (int)one.haveObject, one.describe().c_str());
        EXPECT_MSG(countMessagesContaining(one, "planned for spec") == 0, "-std=rsl1 gave a refusal and not a parse error: %s", one.describe().c_str());

        // an RSL 1 source: the level changes nothing
        const std::string rsl1 = "surface s() { float x = 0.5; Ci = x; Oi = 1; }\n";
        SResult b = compileText("r.sl2", rsl1, OR_RSLC_LANGUAGE_AUTO);
        SResult c = compileText("r.sl2", rsl1, OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(b.haveObject && c.haveObject && b.object == c.object && !stamped(b.object), "an RSL 1 source: the objects differ or are stamped");
    }

    void modeRsl1Tokens() {
        // `struct` is an ordinary identifier at the RSL 1 level: -std=rsl1 over anything, and `auto` over a source with no `struct NAME {`
        const std::string asName = "surface s() { float struct = 0.5; Ci = struct; Oi = 1; }\n";
        for (OrRslcLanguage level : {OR_RSLC_LANGUAGE_RSL1, OR_RSLC_LANGUAGE_AUTO}) {
            SResult r = compileText("kw.sl2", asName, level);
            EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject && !stamped(r.object), "a variable named struct (level %d): %s", (int)level, r.describe().c_str());
        }
        // `->` is the syntax error it always was: a `-` followed by `>`
        const std::string arrow = "surface s() { float a = 1; float b = 2; Ci = a->b; Oi = 1; }\n";
        for (OrRslcLanguage level : {OR_RSLC_LANGUAGE_RSL1, OR_RSLC_LANGUAGE_AUTO}) {
            SResult r = compileText("arrow.sl2", arrow, level);
            EXPECT_MSG(r.status == OR_STATUS_ERROR && !r.haveObject, "a->b (level %d): status %d, object %d (%s)", (int)level, (int)r.status, (int)r.haveObject, r.describe().c_str());
            EXPECT_MSG(countMessagesContaining(r, "planned for spec") == 0, "a->b (level %d) gave a refusal: %s", (int)level, r.describe().c_str());
        }
    }

    void modeCompareOps() {
        SResult r = compileFile(probeSource("shaders/struct_compare.sl2"), OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject, "-std=rsl2: %s", r.describe().c_str());
        if (!r.haveObject)
            return;
        EXPECT_MSG(r.count(OR_RSLC_SEVERITY_WARNING) == 0, "a warning: %s", r.describe().c_str());
        const SObject o = parse(r.object);
        // the leaf kinds of Cmp: float (feql), color (veql), matrix (meql), string (seql), the member array (acmpf), joined by `and`
        for (const char *op : {"feql", "veql", "meql", "seql", "acmpf", "and"})
            EXPECT_MSG(countOpcodes(o.code, op) >= 1, "no %s in the code of struct_compare.sl2", op);
        // a struct is flattened to its leaves: no instruction names a struct, and the array comparison stays the Phase 4 opcode
        for (const std::string &l : o.code)
            EXPECT_MSG(opcodeOf(l).find("struct") == std::string::npos && opcodeOf(l).find("scmp") == std::string::npos, "an opcode of a struct: %s", l.c_str());
    }

    void modeArrayCompareOps() {
        const std::string text = "struct S { float x = 1; varying float v = 2; float b[2] = {3, 4}; };\n"
                                 "surface ops()\n{\n"
                                 "    S a[3];\n    S c[3];\n"
                                 "    float r = (a == c);\n"
                                 "    Ci = r;\n    Oi = 1;\n}\n";
        SResult r = compileText("array_compare_ops.sl2", text, OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject, "-std=rsl2: %s", r.describe().c_str());
        if (!r.haveObject)
            return;
        EXPECT_MSG(r.count(OR_RSLC_SEVERITY_WARNING) == 0, "a warning: %s", r.describe().c_str());
        const SObject o = parse(r.object);
        // one acmp per leaf (x, v and b: three arrays) joined by `and` (two), and no opcode that names a struct
        EXPECT_MSG(countOpcodes(o.code, "acmpf") == 3, "%d acmpf, want 3", (int)countOpcodes(o.code, "acmpf"));
        EXPECT_MSG(countOpcodes(o.code, "and") == 2, "%d and, want 2", (int)countOpcodes(o.code, "and"));
        for (const std::string &l : o.code)
            EXPECT_MSG(opcodeOf(l).find("struct") == std::string::npos && opcodeOf(l).find("scmp") == std::string::npos, "an opcode of a struct: %s", l.c_str());
    }

    void modeResizableOps() {
        const std::string text = "struct S { float x = 1; varying float v = 2; float b[2] = {3, 4}; color col = color(1, 2, 3); string name = \"a\"; };\n"
                                 "surface ops(float n = 2)\n{\n"
                                 "    S a[];\n    S c[];\n    S d[n];\n    S f[2];\n    float g[];\n"
                                 "    resize(a, 2);\n    resize(g, 1);\n"
                                 "    float r = (a == c);\n"
                                 "    float q = (f == a);\n"
                                 "    Ci = r + q + arraylength(d);\n    Oi = 1;\n}\n";
        SResult r = compileText("resizable_ops.sl2", text, OR_RSLC_LANGUAGE_RSL2);
        EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject, "-std=rsl2: %s", r.describe().c_str());
        if (!r.haveObject)
            return;
        EXPECT_MSG(r.count(OR_RSLC_SEVERITY_WARNING) == 0, "a warning: %s", r.describe().c_str());
        const SObject o = parse(r.object);
        // the leaves of S: x, v and b (floats), col (a color, flavour v) and name (a string). `resize(a, 2)` and the declaration of d write each leaf's default
        // once, so 2 x 3 raresizedeff, 2 raresizedefv and 2 raresizedefs; only the float array g keeps raresize
        EXPECT_MSG(countOpcodes(o.code, "raresizedeff") == 6, "%d raresizedeff, want 6", (int)countOpcodes(o.code, "raresizedeff"));
        EXPECT_MSG(countOpcodes(o.code, "raresizedefv") == 2, "%d raresizedefv, want 2", (int)countOpcodes(o.code, "raresizedefv"));
        EXPECT_MSG(countOpcodes(o.code, "raresizedefs") == 2, "%d raresizedefs, want 2", (int)countOpcodes(o.code, "raresizedefs"));
        size_t plainResize = 0; // countOpcodes matches a prefix, and raresizedef begins with raresize
        for (const std::string &l : o.code)
            plainResize += opcodeOf(l) == "raresize";
        EXPECT_MSG(plainResize == 1, "%d raresize, want 1 (the float array g)", (int)plainResize);
        // `S d[n]` is a rareset per leaf
        EXPECT_MSG(countOpcodes(o.code, "rareset") >= 5, "%d rareset, want at least 5 (the leaves of d)", (int)countOpcodes(o.code, "rareset"));
        // two comparisons of five leaves: ten racmp (6 f, 2 v, 2 s) joined by eight `and`, and no acmp (a fixed side is passed with its length)
        EXPECT_MSG(countOpcodes(o.code, "racmpf") == 6, "%d racmpf, want 6", (int)countOpcodes(o.code, "racmpf"));
        EXPECT_MSG(countOpcodes(o.code, "racmpv") == 2, "%d racmpv, want 2", (int)countOpcodes(o.code, "racmpv"));
        EXPECT_MSG(countOpcodes(o.code, "racmps") == 2, "%d racmps, want 2", (int)countOpcodes(o.code, "racmps"));
        EXPECT_MSG(countOpcodes(o.code, "and") == 8, "%d and, want 8", (int)countOpcodes(o.code, "and"));
        EXPECT_MSG(countOpcodes(o.code, "acmpf") + countOpcodes(o.code, "acmpv") + countOpcodes(o.code, "acmps") == 0, "an acmp in a comparison with a resizable side");
        for (const std::string &l : o.code)
            EXPECT_MSG(opcodeOf(l).find("struct") == std::string::npos && opcodeOf(l).find("scmp") == std::string::npos, "an opcode of a struct: %s", l.c_str());
    }

} // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <include|scope|levels|rsl1tokens|compare_ops|array_compare_ops|resizable_ops>\n", argv[0]);
        return 2;
    }
    const std::string mode = argv[1];
    if (mode == "include")
        modeInclude();
    else if (mode == "scope")
        modeScope();
    else if (mode == "levels")
        modeLevels();
    else if (mode == "rsl1tokens")
        modeRsl1Tokens();
    else if (mode == "compare_ops")
        modeCompareOps();
    else if (mode == "array_compare_ops")
        modeArrayCompareOps();
    else if (mode == "resizable_ops")
        modeResizableOps();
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
