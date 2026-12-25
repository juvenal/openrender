// Spec 044 Phase 2 (T029): the front-end foundations, tested white-box. One program, one mode per ctest entry (argv[1]); linked against
// libRSLCompile_internal, because the tests reach the compiler's own data structures and a thread_local observer the pipeline calls.
//
//   level          Rsl2_Front_Level           the language level and the layer-1 flag, from the pipeline (RSL 1 sources), the two pure helpers
//                                             selectLevel/applyLevel (the forced RSL 2.0 level), and `->` as a syntax error at RSL 1
//   registry       Rsl2_Front_StructRegistry  SLC_STRUCT, the scopes, repeats (identical: ignored; different: one error naming the first
//                                             place), the recursion check and the broken marker
//   leaves         Rsl2_Front_Leaves          the leaf lists of nested structs and arrays (lengths and defaults by hand), storage per member,
//                                             the generated leaf names, the aggregate symbol (none, fixed and resizable shapes)
//   regions        Rsl2_Front_Regions         the depth of varying regions at every call and array declaration, through the real pipeline
//   refusal        Rsl2_Front_InterimRefusal  the record the interim refusal helper makes
//   nosharedstate  Rsl2_Front_NoSharedState   a compile aborted half way leaves nothing for the next one (FR-027), bytes included
//
// Every expectation is derived by hand from tasks.md T028 and contracts/language.md section 7, never read back from the code under test.
// Nothing here is observable in an object yet: no grammar uses the structures (Phase 2 changes no byte of any object).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "RSLCompile.h"
#include "api/detect.h"
#include "api/diagnostics.h"
#include "api/frontObserver.h"
#include "rslo.h"
#include "structs.h"

namespace {

    int failures = 0;

#define EXPECT(cond)                                                        \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)
#define EXPECT_MSG(cond, ...)                                               \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            fprintf(stderr, __VA_ARGS__);                                   \
            fprintf(stderr, "\n");                                          \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

    // ---- the pipeline, from memory ---------------------------------------------------------------------------------------------------

    struct SRecord {
            OrRslcSeverity severity;
            OrRslcCategory category;
            std::string sourceName;
            uint32_t line;
            std::string message;
            std::string text;
    };

    struct SOutcome {
            OrStatus status = OR_STATUS_ERROR;
            OrRslcAbort aborted = OR_RSLC_ABORT_NONE;
            bool haveResult = false;
            std::vector<SRecord> records;
            std::string object;
            bool haveObject = false;
    };

    SOutcome compileSource(const std::string &source, OrRslcLanguage language, OrRslcFormat format, const char *name = "front.sl2") {
        SOutcome out;
        OrRslcSessionDesc desc{};
        desc.structSize = sizeof(desc);
        desc.apiVersion = orRslcApiVersion();
        OrRslcSession *session = nullptr;
        if (orRslcSessionCreate(&desc, &session) != OR_STATUS_OK) {
            fprintf(stderr, "FAIL: orRslcSessionCreate\n");
            ++failures;
            return out;
        }
        OrRslcOptions options{};
        options.structSize = sizeof(options);
        options.language = language;
        options.format = format;
        OrRslcInput in{};
        in.structSize = sizeof(in);
        in.kind = OR_RSLC_INPUT_MEMORY;
        in.data = source.data();
        in.size = source.size();
        in.name = name;
        OrRslcResult *result = nullptr;
        out.status = orRslcCompile(session, &options, &in, nullptr, &result);
        if (result != nullptr) {
            out.haveResult = true;
            out.aborted = orRslcResultAborted(result);
            const size_t n = orRslcResultDiagnosticCount(result);
            for (size_t i = 0; i < n; ++i) {
                OrRslcDiagnostic d{};
                d.structSize = sizeof(d);
                if (orRslcResultDiagnostic(result, i, &d) == OR_STATUS_OK)
                    out.records.push_back({d.severity, d.category, d.sourceName != nullptr ? d.sourceName : "", d.line, d.message != nullptr ? d.message : "", d.text != nullptr ? d.text : ""});
            }
            const void *data = nullptr;
            size_t size = 0;
            if (orRslcResultObject(result, &data, &size) == OR_STATUS_OK && data != nullptr) {
                out.object.assign((const char *)data, size);
                out.haveObject = true;
            }
            orRslcResultRelease(result);
        }
        orRslcSessionDestroy(session);
        return out;
    }

    bool jitAvailable() {
        OrRslcCapabilities caps{};
        caps.structSize = sizeof(caps);
        return orRslcCapabilities(&caps) == OR_STATUS_OK && (caps.formats & (1u << OR_RSLC_FORMAT_SLO)) != 0;
    }

    // ---- the thread_local observer and the thread_local context pointer ----------------------------------------------------------------

    struct SObserverScope { // installs an observer for one scope; the slot is null again after it (and was null before)
            rslcapi::IFrontObserver *previous;
            explicit SObserverScope(rslcapi::IFrontObserver *o) : previous(rslcapi::frontObserverSlot()) { rslcapi::frontObserverSlot() = o; }
            ~SObserverScope() { rslcapi::frontObserverSlot() = previous; }
    };

    struct SRsloScope { // the compiler's own thread_local `rslo`: a white-box test that makes variables must set it, as compile() does
            CScriptContext *previous;
            explicit SRsloScope(CScriptContext &c) : previous(rslo) { rslo = &c; }
            ~SRsloScope() { rslo = previous; }
    };

    struct SCall {
            std::string callee;
            int depth;
    };
    struct SArrayDecl {
            std::string name;
            int depth;
    };

    class CRecorder : public rslcapi::IFrontObserver {
        public:
            std::vector<std::string> order;
            int readyCount = 0, compiledCount = 0;
            int levelAtReady = -1, depthAtReady = -1, levelAtCompiled = -1, depthAtCompiled = -1, illumAtCompiled = -1;
            bool layer1AtReady = true, layer1AtCompiled = true;
            std::vector<SCall> calls;
            std::vector<SArrayDecl> arrays;

            void onContextReady(CScriptContext &ctx) override {
                order.push_back("ready");
                ++readyCount;
                levelAtReady = ctx.languageLevel;
                layer1AtReady = ctx.layer1Used;
                depthAtReady = ctx.varyingDepth;
            }
            void onCall(const char *callee, int depth, int) override {
                order.push_back("call");
                calls.push_back({callee, depth});
            }
            void onArrayDeclaration(const char *name, int depth, int) override {
                order.push_back("array");
                arrays.push_back({name, depth});
            }
            void onCompiled(CScriptContext &ctx) override {
                order.push_back("compiled");
                ++compiledCount;
                levelAtCompiled = ctx.languageLevel;
                layer1AtCompiled = ctx.layer1Used;
                depthAtCompiled = ctx.varyingDepth;
                illumAtCompiled = ctx.illuminanceDepth;
            }

            std::vector<int> depthsOf(const std::string &callee) const {
                std::vector<int> v;
                for (const SCall &c : calls)
                    if (c.callee == callee)
                        v.push_back(c.depth);
                return v;
            }
            std::vector<int> arrayDepthsOf(const std::string &name) const {
                std::vector<int> v;
                for (const SArrayDecl &a : arrays)
                    if (a.name == name)
                        v.push_back(a.depth);
                return v;
            }
    };

    // ---- (a) Rsl2_Front_Level ------------------------------------------------------------------------------------------------------------

    // An RSL 1 source with an array local, a user function and a light loop: every construct a layer-1 flag could be mistaken for.
    const char *kRsl1Source =
        "float twice(float x) { return 2 * x; }\n"
        "surface lvl(float Kd = 0.5)\n"
        "{\n"
        "    float a[3] = {1, 2, 3};\n"
        "    normal Nf = faceforward(normalize(N), I);\n"
        "    color acc = 0;\n"
        "    illuminance(P, Nf, PI / 2) { acc += Cl * (L . Nf); }\n"
        "    Ci = Cs * Kd * twice(a[1]) * acc;\n"
        "    Oi = Os;\n"
        "}\n";

    // `expectedLevel` is the level the pipeline hands the front end: RSL 1 for auto and a forced RSL 1, RSL 2.0 for a forced RSL 2.0 (FR-020)
    void checkRsl1Pipeline(OrRslcLanguage language, const char *label, int expectedLevel = SLC_LEVEL_RSL1) {
        CRecorder rec;
        SOutcome out;
        {
            SObserverScope scope(&rec);
            out = compileSource(kRsl1Source, language, OR_RSLC_FORMAT_RSLO);
        }
        EXPECT_MSG(out.status == OR_STATUS_OK, "%s: status %d", label, (int)out.status);
        EXPECT_MSG(rec.readyCount == 1 && rec.compiledCount == 1, "%s: ready %d compiled %d", label, rec.readyCount, rec.compiledCount);
        EXPECT_MSG(!rec.order.empty() && rec.order.front() == "ready" && rec.order.back() == "compiled", "%s: order", label);
        EXPECT_MSG(rec.levelAtReady == expectedLevel, "%s: level at ready %d", label, rec.levelAtReady);
        EXPECT_MSG(rec.levelAtCompiled == expectedLevel, "%s: level at compiled %d", label, rec.levelAtCompiled);
        EXPECT_MSG(!rec.layer1AtReady && !rec.layer1AtCompiled, "%s: layer1Used is set on an RSL 1 source", label);
        EXPECT(rslcapi::frontObserverSlot() == nullptr);
    }

    void testLevel() {
        checkRsl1Pipeline(OR_RSLC_LANGUAGE_AUTO, "auto");
        checkRsl1Pipeline(OR_RSLC_LANGUAGE_RSL1, "rsl1");
        // the forced RSL 2.0 level through the pipeline (Phase 3 lifted the refusal): the level is RSL 2.0 before the parse, and layer1Used stays false on an RSL 1 source
        checkRsl1Pipeline(OR_RSLC_LANGUAGE_RSL2, "rsl2", SLC_LEVEL_RSL2);

        // The forced RSL 2.0 level through the two pure helpers. All 3 x 2 combinations of (requested, detected), by hand:
        //   auto takes what was detected; a forced level wins over the detection.
        struct SRow {
                OrRslcLanguage requested, detected, expected;
        };
        const SRow rows[] = {
            {OR_RSLC_LANGUAGE_AUTO, OR_RSLC_LANGUAGE_RSL1, OR_RSLC_LANGUAGE_RSL1},
            {OR_RSLC_LANGUAGE_AUTO, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_LANGUAGE_RSL2},
            {OR_RSLC_LANGUAGE_RSL1, OR_RSLC_LANGUAGE_RSL1, OR_RSLC_LANGUAGE_RSL1},
            {OR_RSLC_LANGUAGE_RSL1, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_LANGUAGE_RSL1},
            {OR_RSLC_LANGUAGE_RSL2, OR_RSLC_LANGUAGE_RSL1, OR_RSLC_LANGUAGE_RSL2},
            {OR_RSLC_LANGUAGE_RSL2, OR_RSLC_LANGUAGE_RSL2, OR_RSLC_LANGUAGE_RSL2},
        };
        for (const SRow &r : rows)
            EXPECT_MSG(rslcapi::selectLevel(r.requested, r.detected) == r.expected, "selectLevel(%d, %d) = %d, expected %d", (int)r.requested, (int)r.detected,
                       (int)rslcapi::selectLevel(r.requested, r.detected), (int)r.expected);

        {
            CScriptContext ctx;
            EXPECT(ctx.languageLevel == SLC_LEVEL_RSL1); // a bare context is RSL 1
            EXPECT(!ctx.layer1Used);
            rslcapi::applyLevel(ctx, OR_RSLC_LANGUAGE_RSL2);
            EXPECT(ctx.languageLevel == SLC_LEVEL_RSL2);
            EXPECT(!ctx.layer1Used); // the level alone never sets the flag: only a layer-1 construct the parser accepts does
            rslcapi::applyLevel(ctx, OR_RSLC_LANGUAGE_RSL1);
            EXPECT(ctx.languageLevel == SLC_LEVEL_RSL1);
        }

        // `->` at RSL 1 is a parse error, and the level gate sets nothing: the lexer and grammar of RSL 1 are unchanged
        {
            CRecorder rec;
            SOutcome out;
            {
                SObserverScope scope(&rec);
                out = compileSource("surface t() { float a = 1; Ci = a->b; }\n", OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO);
            }
            EXPECT_MSG(out.status == OR_STATUS_ERROR, "status %d (an ERROR, not UNSUPPORTED)", (int)out.status);
            EXPECT(!out.haveObject);
            bool syntax = false;
            for (const SRecord &r : out.records)
                if (r.severity == OR_RSLC_SEVERITY_ERROR && r.category == OR_RSLC_CATEGORY_SYNTAX)
                    syntax = true;
            EXPECT_MSG(syntax, "no syntax-category error record for `->` at RSL 1");
            EXPECT(rec.readyCount == 1);
            EXPECT(rec.levelAtReady == SLC_LEVEL_RSL1);
            EXPECT(!rec.layer1AtCompiled);
        }
    }

    // ---- (b) Rsl2_Front_StructRegistry ---------------------------------------------------------------------------------------------------

    CSourceLocation at(const char *file, int line) {
        CSourceLocation w;
        w.file = file;
        w.line = line;
        return w;
    }

    SMemberDefault nums(std::vector<float> v) {
        SMemberDefault d;
        d.numbers = std::move(v);
        return d;
    }
    SMemberDefault strs(std::vector<std::string> v) {
        SMemberDefault d;
        d.strings = std::move(v);
        return d;
    }

    // makeMember with a default: a member of a basic type needs one (diagnostics.md, "Member with no default"), so a fixture that does not care
    // about the value gets zeros (or "") of the member's size
    SMemberDecl dmember(const std::string &name, int basicType, EMemberStorage storage = EMemberStorage::Default, int arrayLength = 0, SMemberDefault defaults = {}) {
        if (defaults.numbers.empty() && defaults.strings.empty()) {
            const int elements = arrayLength > 0 ? arrayLength : 1;
            if (basicType & SLC_STRING)
                defaults.strings.assign(elements, "");
            else
                defaults.numbers.assign((size_t)elements * ((basicType & SLC_VECTOR) ? 3 : (basicType & SLC_MATRIX) ? 16
                                                                                                                    : 1),
                                        0.0f);
        }
        return makeMember(name, basicType, storage, arrayLength, std::move(defaults));
    }

    // A context with a collector, as the pipeline has: errors are records. `rslo` is set for the variables the leaves make.
    struct SFixture {
            CScriptContext ctx;
            rslcapi::CCollector sink{nullptr, nullptr, 100};
            SRsloScope scope{ctx};
            SFixture() { ctx.diagSink = &sink; }
            CStructRegistry &reg() { return *ctx.structTypes; }
    };

    const CStructType *defineStruct(SFixture &f, const std::string &name, const CSourceLocation &where, std::vector<SMemberDecl> members) {
        CStructType *pending = f.reg().open(name, where);
        pending->members = std::move(members);
        return f.reg().finish(f.ctx, pending);
    }

    // The members of the struct the repeat rows start from: every kind of member the identity compares.
    std::vector<SMemberDecl> baseMembers(const CStructType *inner) {
        std::vector<SMemberDecl> m;
        m.push_back(dmember("a", SLC_FLOAT, EMemberStorage::Default, 0, nums({0.5f})));
        m.push_back(dmember("c", SLC_VECTOR | SLC_VCOLOR, EMemberStorage::Default, 0, nums({0.1f, 0.2f, 0.3f})));
        m.push_back(dmember("s", SLC_STRING, EMemberStorage::Default, 0, strs({"x"})));
        m.push_back(dmember("w", SLC_FLOAT, EMemberStorage::Default, 3, nums({1, 2, 3})));
        m.push_back(makeStructMember("t", inner));
        return m;
    }

    void testRegistry() {
        // The marker bit: bit 5 of the variable-type family (the script-type family, SLC_SURFACE... SLC_IMAGER, is another mask: it never meets a
        // CVariable's type), outside both type masks, used by no other constant of the type family
        EXPECT(SLC_STRUCT == (1 << 5));
        EXPECT((SLC_STRUCT & SLC_TYPE_MASK) == 0);
        EXPECT((SLC_STRUCT & SLC_SUB_TYPE_MASK) == 0);
        const int typeFamily[] = {SLC_FLOAT, SLC_VECTOR, SLC_STRING, SLC_MATRIX, SLC_NONE, SLC_RDONLY, SLC_VNORMAL, SLC_VVECTOR, SLC_VPOINT,
                                  SLC_VCOLOR, SLC_ARRAY, SLC_EXTERN, SLC_UNIFORM, SLC_VARYING, SLC_LOCKED, SLC_OUTPUT, SLC_GLOBAL, SLC_PARAMETER};
        for (int c : typeFamily)
            EXPECT_MSG((c & SLC_STRUCT) == 0, "constant %d shares bit 5", c);
        {
            SFixture f;
            CVariable *v = f.ctx.newVariable("basic", SLC_FLOAT | SLC_UNIFORM, 1);
            EXPECT(v != nullptr && v->structType == nullptr);
            CNullExpression e;
            EXPECT(e.structType == nullptr);
            EXPECT(f.reg().scopeDepth() == 1 && f.reg().size() == 0);
        }

        // Scopes: an outer definition is visible inside; an inner one hides it with no error; the pop restores it; a definition made in the
        // inner scope is gone after the pop
        {
            SFixture f;
            const CStructType *outerA = defineStruct(f, "A", at("s.sl2", 1), {dmember("x", SLC_FLOAT, EMemberStorage::Default, 0, nums({1}))});
            EXPECT(outerA != nullptr && f.reg().lookup("A") == outerA);
            f.reg().pushScope();
            EXPECT(f.reg().scopeDepth() == 2);
            EXPECT(f.reg().lookup("A") == outerA); // visible from the inner scope
            const CStructType *innerA = defineStruct(f, "A", at("s.sl2", 5), {dmember("y", SLC_STRING, EMemberStorage::Default, 0, strs({"q"}))});
            EXPECT(innerA != nullptr && innerA != outerA);
            EXPECT(f.reg().lookup("A") == innerA); // hides, with no error
            const CStructType *innerB = defineStruct(f, "B", at("s.sl2", 6), {dmember("z", SLC_FLOAT)});
            EXPECT(f.reg().lookup("B") == innerB);
            EXPECT(f.sink.stored().empty());
            f.reg().popScope();
            EXPECT(f.reg().scopeDepth() == 1);
            EXPECT(f.reg().lookup("A") == outerA);  // the outer one is back
            EXPECT(f.reg().lookup("B") == nullptr); // B was the inner scope's
            EXPECT(f.sink.stored().empty());
        }

        // An identical repeat in one scope is ignored; explicit `uniform` is the default; an identical definition in an inner scope is allowed
        {
            SFixture f;
            const CStructType *inner = defineStruct(f, "Inner", at("r.sl2", 1), {dmember("k", SLC_FLOAT)});
            const CStructType *first = defineStruct(f, "S", at("r.sl2", 10), baseMembers(inner));
            const size_t sizeBefore = f.reg().size();
            EXPECT(first != nullptr);
            const CStructType *again = defineStruct(f, "S", at("r.sl2", 20), baseMembers(inner));
            EXPECT(again == first); // the first definition stays
            EXPECT(f.sink.stored().empty());
            EXPECT(f.reg().size() == sizeBefore);
            EXPECT(first->where.file == "r.sl2" && first->where.line == 10);
            // explicit `uniform` on a member equals the default
            std::vector<SMemberDecl> explicitUniform = baseMembers(inner);
            explicitUniform[0] = dmember("a", SLC_FLOAT, EMemberStorage::Uniform, 0, nums({0.5f}));
            EXPECT(memberStorageMask(EMemberStorage::Uniform) == memberStorageMask(EMemberStorage::Default));
            EXPECT(memberStorageMask(EMemberStorage::Varying) != memberStorageMask(EMemberStorage::Default));
            EXPECT(defineStruct(f, "S", at("r.sl2", 30), explicitUniform) == first);
            EXPECT(f.sink.stored().empty());
            f.reg().pushScope();
            const CStructType *hidden = defineStruct(f, "S", at("r.sl2", 40), baseMembers(inner));
            EXPECT(hidden != nullptr && hidden != first); // an inner definition, even an identical one, is its own
            EXPECT(f.sink.stored().empty());
            f.reg().popScope();
            EXPECT(f.reg().lookup("S") == first);
        }

        // A different repeat in one scope is one error naming the first place; the record's own position is the second definition. One row per
        // way two definitions can differ.
        struct SRow {
                const char *label;
                void (*change)(std::vector<SMemberDecl> &, const CStructType *other);
        };
        const SRow rows[] = {
            {"member added", [](std::vector<SMemberDecl> &m, const CStructType *) { m.push_back(dmember("extra", SLC_FLOAT)); }},
            {"member removed", [](std::vector<SMemberDecl> &m, const CStructType *) { m.pop_back(); }},
            {"name changed", [](std::vector<SMemberDecl> &m, const CStructType *) { m[0].name = "a2"; }},
            {"order swapped", [](std::vector<SMemberDecl> &m, const CStructType *) { std::swap(m[0], m[1]); }},
            {"type changed (float to string)", [](std::vector<SMemberDecl> &m, const CStructType *) { m[0] = dmember("a", SLC_STRING, EMemberStorage::Default, 0, strs({"0.5"})); }},
            {"subtype changed (color to point)", [](std::vector<SMemberDecl> &m, const CStructType *) { m[1] = dmember("c", SLC_VECTOR | SLC_VPOINT, EMemberStorage::Default, 0, nums({0.1f, 0.2f, 0.3f})); }},
            {"storage changed", [](std::vector<SMemberDecl> &m, const CStructType *) { m[0] = dmember("a", SLC_FLOAT, EMemberStorage::Varying, 0, nums({0.5f})); }},
            {"array length changed (3 to 4)", [](std::vector<SMemberDecl> &m, const CStructType *) { m[3] = dmember("w", SLC_FLOAT, EMemberStorage::Default, 4, nums({1, 2, 3, 0})); }},
            {"float default changed (0.5 to 0.25)", [](std::vector<SMemberDecl> &m, const CStructType *) { m[0].defaults = nums({0.25f}); }},
            {"one vector default component changed", [](std::vector<SMemberDecl> &m, const CStructType *) { m[1].defaults = nums({0.1f, 0.2f, 0.4f}); }},
            {"string default changed", [](std::vector<SMemberDecl> &m, const CStructType *) { m[2].defaults = strs({"y"}); }},
            {"member's struct type changed to another struct of equal shape", [](std::vector<SMemberDecl> &m, const CStructType *other) { m[4] = makeStructMember("t", other); }},
        };
        for (const SRow &row : rows) {
            SFixture f;
            const CStructType *inner = defineStruct(f, "Inner", at("d.sl2", 1), {dmember("k", SLC_FLOAT)});
            const CStructType *innerTwin = defineStruct(f, "InnerTwin", at("d.sl2", 2), {dmember("k", SLC_FLOAT)}); // the same shape under another name
            const CStructType *first = defineStruct(f, "S", at("d.sl2", 10), baseMembers(inner));
            const size_t sizeBefore = f.reg().size();
            std::vector<SMemberDecl> changed = baseMembers(inner);
            row.change(changed, innerTwin);
            const CStructType *second = defineStruct(f, "S", at("d.sl2", 20), changed);
            EXPECT_MSG(f.sink.stored().size() == 1, "%s: %zu records", row.label, f.sink.stored().size());
            if (f.sink.stored().size() == 1) {
                const rslcapi::SDiagRecord &r = f.sink.stored()[0];
                EXPECT_MSG(r.message == "struct \"S\" is already defined differently at d.sl2(10)", "%s: message \"%s\"", row.label, r.message.c_str());
                EXPECT_MSG(r.severity == OR_RSLC_SEVERITY_ERROR && r.category == OR_RSLC_CATEGORY_SEMANTIC, "%s: severity or category", row.label);
                EXPECT_MSG(r.sourceName == "d.sl2" && r.line == 20, "%s: position %s(%u)", row.label, r.sourceName.c_str(), r.line);
                EXPECT_MSG(r.text == "d.sl2(20) Error: " + r.message, "%s: text \"%s\"", row.label, r.text.c_str());
            }
            EXPECT_MSG(second == first, "%s: the first definition is kept", row.label);
            EXPECT_MSG(f.reg().size() == sizeBefore && f.reg().lookup("S") == first, "%s: the registry changed", row.label);
            EXPECT_MSG(first->members.size() == baseMembers(inner).size(), "%s: the first definition was altered", row.label);
        }

        // Recursion: a struct that names itself, as a member or as an array of itself, is one record naming the chain; it is registered as
        // broken; a later struct that names it is broken too, with no second record; a repeat of it gives no record. Lookup still finds it.
        for (int arrayLength : {0, 3}) {
            SFixture f;
            CStructType *pending = f.reg().open("A", at("c.sl2", 4));
            pending->members.push_back(makeStructMember("a", pending, arrayLength)); // `A a;` or `A a[3];`
            const CStructType *a = f.reg().finish(f.ctx, pending);
            EXPECT(a != nullptr);
            EXPECT_MSG(f.sink.stored().size() == 1, "A (%d): %zu records", arrayLength, f.sink.stored().size());
            if (f.sink.stored().size() == 1) {
                const rslcapi::SDiagRecord &r = f.sink.stored()[0];
                EXPECT_MSG(r.message == "struct \"A\" contains itself: A->a (A)", "message \"%s\"", r.message.c_str());
                EXPECT(r.severity == OR_RSLC_SEVERITY_ERROR && r.sourceName == "c.sl2" && r.line == 4);
            }
            EXPECT(f.reg().lookup("A") == a && a->broken && a->leaves.empty());

            const CStructType *b = defineStruct(f, "B", at("c.sl2", 8), {makeStructMember("x", a)});
            EXPECT(b != nullptr && b->broken);
            EXPECT_MSG(f.sink.stored().size() == 1, "B names a broken struct: %zu records", f.sink.stored().size());

            // a repeat of the broken A: no record, the broken one stays
            CStructType *again = f.reg().open("A", at("c.sl2", 12));
            again->members.push_back(makeStructMember("a", f.reg().lookup("A"), arrayLength));
            EXPECT(f.reg().finish(f.ctx, again) == a);
            EXPECT_MSG(f.sink.stored().size() == 1, "a repeat of the broken A: %zu records", f.sink.stored().size());
            EXPECT(f.reg().lookup("A")->broken);
        }
        {
            // a sound struct is not broken, and is not reported
            SFixture f;
            const CStructType *ok = defineStruct(f, "Ok", at("c.sl2", 1), {dmember("x", SLC_FLOAT)});
            EXPECT(ok != nullptr && !ok->broken && f.sink.stored().empty());
        }
    }

    // ---- (c) Rsl2_Front_Leaves -----------------------------------------------------------------------------------------------------------

    struct SExpectedLeaf {
            const char *path;
            int type;
            bool array;
            int count;
            std::vector<float> numbers;
            std::vector<std::string> strings;
    };

    void checkLeaves(const char *label, const CStructType *t, const std::vector<SExpectedLeaf> &expected) {
        EXPECT_MSG(t != nullptr, "%s: no type", label);
        if (t == nullptr)
            return;
        EXPECT_MSG(t->leaves.size() == expected.size(), "%s: %zu leaves, expected %zu", label, t->leaves.size(), expected.size());
        for (size_t i = 0; i < expected.size() && i < t->leaves.size(); ++i) {
            const SLeaf &l = t->leaves[i];
            const SExpectedLeaf &e = expected[i];
            EXPECT_MSG(l.path == e.path, "%s leaf %zu: path \"%s\", expected \"%s\"", label, i, l.path.c_str(), e.path);
            EXPECT_MSG(l.type == e.type, "%s leaf \"%s\": type %d, expected %d", label, e.path, l.type, e.type);
            EXPECT_MSG(l.array == e.array, "%s leaf \"%s\": array %d, expected %d", label, e.path, (int)l.array, (int)e.array);
            EXPECT_MSG(l.count == e.count, "%s leaf \"%s\": count %d, expected %d", label, e.path, l.count, e.count);
            EXPECT_MSG(l.numbers == e.numbers, "%s leaf \"%s\": numbers differ (%zu, expected %zu)", label, e.path, l.numbers.size(), e.numbers.size());
            EXPECT_MSG(l.strings == e.strings, "%s leaf \"%s\": strings differ", label, e.path);
        }
    }

    void testLeaves() {
        SFixture f;
        const int U = SLC_UNIFORM, V = SLC_VARYING;
        const int kColor = SLC_VECTOR | SLC_VCOLOR, kPoint = SLC_VECTOR | SLC_VPOINT;
        // Inner { float k = 2; color c = (0.1,0.2,0.3); float w[3] = {1,2,3}; }
        const CStructType *inner = defineStruct(f, "Inner", at("l.sl2", 1),
                                                {dmember("k", SLC_FLOAT, EMemberStorage::Default, 0, nums({2})), dmember("c", kColor, EMemberStorage::Default, 0, nums({0.1f, 0.2f, 0.3f})),
                                                 dmember("w", SLC_FLOAT, EMemberStorage::Default, 3, nums({1, 2, 3}))});
        // Outer { varying float f = 0.5; string name = "x"; Inner in; Inner arr[2]; point p = (0,0,1); }
        const CStructType *outer = defineStruct(f, "Outer", at("l.sl2", 5),
                                                {dmember("f", SLC_FLOAT, EMemberStorage::Varying, 0, nums({0.5f})), dmember("name", SLC_STRING, EMemberStorage::Default, 0, strs({"x"})),
                                                 makeStructMember("in", inner), makeStructMember("arr", inner, 2), dmember("p", kPoint, EMemberStorage::Default, 0, nums({0, 0, 1}))});
        // Mid { Inner a[2]; float z[2] = {5,6}; }    Top { Mid m[3]; }
        const CStructType *mid = defineStruct(f, "Mid", at("l.sl2", 9), {makeStructMember("a", inner, 2), dmember("z", SLC_FLOAT, EMemberStorage::Default, 2, nums({5, 6}))});
        const CStructType *top = defineStruct(f, "Top", at("l.sl2", 11), {makeStructMember("m", mid, 3)});
        EXPECT(f.sink.stored().empty());

        // The lengths multiply along the path; a default repeats for each element, element-major (the combined index of the lowering is i * M + j)
        checkLeaves("Inner", inner,
                    {{"k", SLC_FLOAT | U, false, 1, {2}, {}}, {"c", kColor | U, false, 1, {0.1f, 0.2f, 0.3f}, {}}, {"w", SLC_FLOAT | U, true, 3, {1, 2, 3}, {}}});
        checkLeaves("Outer", outer,
                    {{"f", SLC_FLOAT | V, false, 1, {0.5f}, {}}, // varying stays varying
                     {"name", SLC_STRING | U, false, 1, {}, {"x"}},
                     {"in->k", SLC_FLOAT | U, false, 1, {2}, {}}, // uniform inside the member list of a varying outer
                     {"in->c", kColor | U, false, 1, {0.1f, 0.2f, 0.3f}, {}},
                     {"in->w", SLC_FLOAT | U, true, 3, {1, 2, 3}, {}},
                     {"arr->k", SLC_FLOAT | U, true, 2, {2, 2}, {}},
                     {"arr->c", kColor | U, true, 2, {0.1f, 0.2f, 0.3f, 0.1f, 0.2f, 0.3f}, {}},
                     {"arr->w", SLC_FLOAT | U, true, 6, {1, 2, 3, 1, 2, 3}, {}},
                     {"p", kPoint | U, false, 1, {0, 0, 1}, {}}});
        std::vector<float> w18;
        for (int i = 0; i < 6; ++i)
            for (float x : {1.0f, 2.0f, 3.0f})
                w18.push_back(x);
        std::vector<float> c6;
        for (int i = 0; i < 6; ++i)
            for (float x : {0.1f, 0.2f, 0.3f})
                c6.push_back(x);
        checkLeaves("Top", top,
                    {{"m->a->k", SLC_FLOAT | U, true, 6, {2, 2, 2, 2, 2, 2}, {}},
                     {"m->a->c", kColor | U, true, 6, c6, {}},
                     {"m->a->w", SLC_FLOAT | U, true, 18, w18, {}},
                     {"m->z", SLC_FLOAT | U, true, 6, {5, 6, 5, 6, 5, 6}, {}}});

        // A member of a basic type with no default is an error (spec.md edge cases; diagnostics.md: `struct member "<m>" needs a default value`):
        // one record per such member, at the member's position, and the struct is registered as broken (no leaves, no second error later)
        {
            SFixture h;
            CStructType *pending = h.reg().open("NoDefault", at("l.sl2", 20));
            SMemberDecl a = makeMember("n", SLC_FLOAT);
            a.where = at("l.sl2", 21);
            SMemberDecl b = makeMember("s", SLC_STRING, EMemberStorage::Default, 2);
            b.where = at("l.sl2", 22);
            pending->members = {a, dmember("ok", SLC_FLOAT), b};
            const CStructType *z = h.reg().finish(h.ctx, pending);
            EXPECT(z != nullptr && z->broken && z->leaves.empty());
            EXPECT_MSG(h.sink.stored().size() == 2, "%zu records", h.sink.stored().size());
            if (h.sink.stored().size() == 2) {
                EXPECT(h.sink.stored()[0].message == "struct member \"n\" needs a default value");
                EXPECT(h.sink.stored()[0].sourceName == "l.sl2" && h.sink.stored()[0].line == 21);
                EXPECT(h.sink.stored()[1].message == "struct member \"s\" needs a default value");
                EXPECT(h.sink.stored()[1].line == 22);
            }
            const CStructType *later = defineStruct(h, "Uses", at("l.sl2", 30), {makeStructMember("z", z)});
            EXPECT(later != nullptr && later->broken && h.sink.stored().size() == 2); // no second error for a struct that names a broken one
        }

        // The aggregate symbol: its three shapes. The leaves are ordinary variables of the current function; the entry itself is never one
        {
            CStructVariable *none = declareStructVariable(f.ctx, "lone", *outer, EArrayShape::None, 0);
            EXPECT(none != nullptr && none->structType == outer && (none->type & SLC_STRUCT) && !(none->type & SLC_ARRAY));
            EXPECT(none->leafVariables.size() == 9 && none->leafSpellings.size() == 9);
            if (none->leafVariables.size() == 9) {
                EXPECT(none->leafSpellings[2] == "lone->in->k");
                EXPECT(strcmp(none->leafVariables[2]->symbolName, "lone->in->k") == 0);
                EXPECT(none->leafVariables[0]->numItems == 1 && !(none->leafVariables[0]->type & SLC_ARRAY));
                EXPECT(!(none->leafVariables[0]->type & SLC_UNIFORM) && (none->leafVariables[2]->type & SLC_UNIFORM)); // the member's storage, never the variable's
                EXPECT(none->leafVariables[4]->numItems == 3 && (none->leafVariables[4]->type & SLC_ARRAY));
            }
            CStructVariable *fixed = declareStructVariable(f.ctx, "lights", *outer, EArrayShape::Fixed, 4);
            EXPECT(fixed != nullptr && (fixed->type & SLC_STRUCT) && (fixed->type & SLC_ARRAY) && fixed->numItems == 4);
            if (fixed != nullptr && fixed->leafVariables.size() == 9) {
                const int counts[9] = {4, 4, 4, 4, 12, 8, 8, 24, 4}; // 4 x the leaf's own count
                for (int i = 0; i < 9; ++i) {
                    EXPECT_MSG(fixed->leafVariables[i]->numItems == counts[i], "fixed leaf %d: %d items, expected %d", i, fixed->leafVariables[i]->numItems, counts[i]);
                    EXPECT_MSG((fixed->leafVariables[i]->type & SLC_ARRAY) != 0, "fixed leaf %d is not an array", i);
                }
                EXPECT(fixed->leafSpellings[7] == "lights->arr->w");
            }
            CStructVariable *resizable = declareStructVariable(f.ctx, "grow", *outer, EArrayShape::Resizable, 0);
            EXPECT(resizable != nullptr && resizable->shape == EArrayShape::Resizable && (resizable->type & SLC_STRUCT));
            if (resizable != nullptr && resizable->leafVariables.size() == 9) {
                // every leaf of a resizable aggregate is an array. How many items the leaf declares is NOT asserted: neither data-model.md nor research R4
                // states it (an open question to the maintainer, recorded in validation.md), so no test pins the provisional count
                for (CVariable *leaf : resizable->leafVariables)
                    EXPECT(leaf->type & SLC_ARRAY);
            }
        }

        // The leaf names of the object: the variable's identifier cut to 40 characters, then `_` and a number, made unique by the existing loop
        // (CScriptContext::addVariable); the member path lives in the leaf's spelling only. The loader's `char name[64]` is the bound.
        {
            SFixture g;
            g.ctx.collectingVariables = true; // the loop compares with the variables collected so far
            const CStructType *pair = defineStruct(g, "Pair", at("n.sl2", 1), {dmember("u", SLC_FLOAT), dmember("v", SLC_FLOAT)});
            // a pre-existing name that a leaf name would collide with
            CVariable *pre = g.ctx.newVariable("s_1", SLC_FLOAT | SLC_UNIFORM, 1);
            g.ctx.addVariable(pre);
            EXPECT(strcmp(pre->cName, "s_1") == 0);
            CStructVariable *s = declareStructVariable(g.ctx, "s", *pair, EArrayShape::None, 0);
            std::set<std::string> seen;
            seen.insert(pre->cName);
            for (CVariable *leaf : s->leafVariables) {
                g.ctx.addVariable(leaf);
                EXPECT_MSG(leaf->cName != nullptr, "a leaf has no code name");
                if (leaf->cName != nullptr) {
                    EXPECT_MSG(seen.insert(leaf->cName).second, "name \"%s\" is not unique", leaf->cName);
                    EXPECT_MSG(strlen(leaf->cName) <= 63, "name \"%s\" is %zu characters", leaf->cName, strlen(leaf->cName));
                }
            }
            // leaf 1 of `s` is `s_1`, which the pre-existing variable has: the loop gives it another name
            EXPECT(s->leafVariables.size() == 2 && s->leafVariables[0]->cName != nullptr && strcmp(s->leafVariables[0]->cName, "s_1") != 0);
            EXPECT(s->leafSpellings.size() == 2 && s->leafSpellings[0] == "s->u" && s->leafSpellings[1] == "s->v"); // the path is not in the name
            for (CVariable *leaf : s->leafVariables)
                EXPECT(leaf->cName != nullptr && strchr(leaf->cName, '>') == nullptr && strchr(leaf->cName, '-') == nullptr);
        }
        {
            // a 200-character identifier and 999 leaves: every name at most 44 characters (40 + `_` + three digits), all distinct, all of the form
            SFixture g;
            g.ctx.collectingVariables = true;
            std::vector<SMemberDecl> many;
            for (int i = 0; i < 999; ++i)
                many.push_back(dmember("m" + std::to_string(i), SLC_FLOAT));
            const CStructType *big = defineStruct(g, "Big", at("n.sl2", 1), many);
            EXPECT(big != nullptr && big->leaves.size() == 999);
            const std::string longName(200, 'q');
            CStructVariable *v = declareStructVariable(g.ctx, longName, *big, EArrayShape::None, 0);
            std::set<std::string> seen;
            const std::regex form("^[A-Za-z_][A-Za-z0-9_]{0,39}_[0-9]+$");
            size_t longest = 0;
            if (v != nullptr) {
                for (CVariable *leaf : v->leafVariables) {
                    g.ctx.addVariable(leaf);
                    EXPECT(leaf->cName != nullptr);
                    if (leaf->cName == nullptr)
                        continue;
                    longest = std::max(longest, strlen(leaf->cName));
                    EXPECT_MSG(seen.insert(leaf->cName).second, "name \"%s\" repeats", leaf->cName);
                    EXPECT_MSG(std::regex_match(leaf->cName, form), "name \"%s\" has the wrong form", leaf->cName);
                }
            }
            EXPECT_MSG(longest <= 44, "the longest leaf name is %zu characters", longest);
            EXPECT(seen.size() == 999);
            // two variables whose first 40 characters are equal get distinct names
            const std::string a40 = std::string(40, 'a') + "1", b40 = std::string(40, 'a') + "2";
            const CStructType *one = defineStruct(g, "One", at("n.sl2", 2), {dmember("x", SLC_FLOAT)});
            CStructVariable *va = declareStructVariable(g.ctx, a40, *one, EArrayShape::None, 0);
            CStructVariable *vb = declareStructVariable(g.ctx, b40, *one, EArrayShape::None, 0);
            g.ctx.addVariable(va->leafVariables[0]);
            g.ctx.addVariable(vb->leafVariables[0]);
            EXPECT(va->leafVariables[0]->cName != nullptr && vb->leafVariables[0]->cName != nullptr && strcmp(va->leafVariables[0]->cName, vb->leafVariables[0]->cName) != 0);
        }
    }

    // ---- (d) Rsl2_Front_Regions ----------------------------------------------------------------------------------------------------------

    // Every callee is `float mK() { return 0; }`, called once per site. `v` is varying (the global s), `un` a uniform parameter, `k` and `j` uniform.
    const char *kRegionsSurface =
        "float m0() { return 0; } float m1() { return 0; } float m2() { return 0; } float m3() { return 0; } float m4() { return 0; }\n"
        "float m5() { return 0; } float m6() { return 0; } float m7() { return 0; } float m8() { return 0; } float m9() { return 0; }\n"
        "float m10() { return 0; } float m11() { return 0; } float m12() { return 0; } float m13() { return 0; } float m14() { return 0; }\n"
        "float m15() { return 0; } float m16() { return 0; } float m17() { return 0; } float m18() { return 0; } float m19() { return 0; }\n"
        "float m20() { return 0; } float m23() { return 0; } float m24() { return 0; } float m25() { return 0; } float m26() { return 0; }\n"
        "float m27() { return 0; } float m28() { return 0; } float m29() { return 0; } float m30() { return 0; } float m31() { return 0; }\n"
        "float h() { return m23(); }\n"
        "float h2() { return h(); }\n"
        "float hv() { float x = 0; if (s > 0.5) x = m24(); return x; }\n"
        "float fa() { float a[3]; float x = 0; if (s > 0.5) { float b[2]; x = 1; } float c[2]; return x; }\n"
        "surface regions(float un = 0)\n"
        "{\n"
        "    uniform float k = 0, j = 0;\n"
        "    float v = s, r = 0, i = 0, w = 0;\n"
        "    color Cg = 0;\n"
        "    float top[4];\n"
        "    m0();\n"
        "    if (v > 0.5) m1();\n"
        "    if (un > 1) m2();\n"
        "    w = (v > 0.5) ? m3() : m4();\n"
        "    w = (un > 1) ? m5() : m6();\n"
        "    for (k = 0; k < 3; k += 1) m7();\n"
        "    while (m8() < v) { m9(); }\n"
        "    for (r = 0; r < v; r += m10()) m11();\n"
        "    for (i = 0; i < 3; i += 1) m25();\n"
        "    for (k = 0; k < 3; k += 1) { m12(); if (v > 0.5) break; if (v > 0.5) { m17(); } m13(); }\n"
        "    for (k = 0; k < 3; k += 1) { m14(); if (un > 1) break; m15(); }\n"
        "    for (k = 0; k < 3; k += 1) { if (v > 0.5) continue; m16(); }\n"
        "    for (k = 0; k < 3; k += 1) { m26(); for (j = 0; j < 2; j += 1) { m27(); if (v > 0.5) break; m28(); } m29(); }\n"
        "    for (k = 0; k < 3; k += 1) { m30(); if (v > 0.5) break 1; m31(); }\n"
        "    illuminance(P, N, PI / 2) { m18(); }\n"
        "    gather(\"illuminance\", P, N, PI / 2, 4, \"surface:Ci\", Cg) { m19(); } else { m20(); }\n"
        "    h();\n"
        "    if (v > 0.5) h();\n"
        "    if (v > 0.5) { illuminance(P, N, PI / 2) { h(); } }\n"
        "    if (v > 0.5) h2();\n"
        "    hv();\n"
        "    illuminance(P, N, PI / 2) { hv(); }\n"
        "    fa();\n"
        "    if (v > 0.5) fa();\n"
        "    illuminance(P, N, PI / 2) { fa(); }\n"
        "    if (v > 0.5) { float inner[2]; w = 1; }\n"
        "    Ci = Cs; Oi = Os;\n"
        "}\n";

    const char *kRegionsIlluminate =
        "float m21() { return 0; }\n"
        "light regions_il() { illuminate(P) { m21(); Cl = 1; } }\n";
    const char *kRegionsSolar =
        "float m22() { return 0; }\n"
        "light regions_so() { solar(vector(0, 0, 1), 0) { m22(); Cl = 1; } }\n";

    void expectDepths(const CRecorder &rec, const char *callee, std::vector<int> expected) {
        const std::vector<int> got = rec.depthsOf(callee);
        if (got != expected) {
            std::string g, e;
            for (int d : got)
                g += std::to_string(d) + " ";
            for (int d : expected)
                e += std::to_string(d) + " ";
            fprintf(stderr, "FAIL %s: depths of %s: got [ %s], expected [ %s]\n", __FILE__, callee, g.c_str(), e.c_str());
            ++failures;
        }
    }

    void expectArrayDepths(const CRecorder &rec, const char *name, std::vector<int> expected) {
        const std::vector<int> got = rec.arrayDepthsOf(name);
        if (got != expected) {
            std::string g, e;
            for (int d : got)
                g += std::to_string(d) + " ";
            for (int d : expected)
                e += std::to_string(d) + " ";
            fprintf(stderr, "FAIL %s: declaration depths of %s: got [ %s], expected [ %s]\n", __FILE__, name, g.c_str(), e.c_str());
            ++failures;
        }
    }

    void testRegions() {
        CRecorder rec;
        SOutcome out;
        {
            SObserverScope scope(&rec);
            out = compileSource(kRegionsSurface, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO);
        }
        if (out.status != OR_STATUS_OK) {
            for (const SRecord &r : out.records)
                fprintf(stderr, "  record: %s\n", r.text.c_str());
        }
        EXPECT_MSG(out.status == OR_STATUS_OK, "the regions surface does not compile: status %d", (int)out.status);
        EXPECT(rec.depthAtCompiled == 0 && rec.illumAtCompiled == 0);

        expectDepths(rec, "m0", {0}); // top level
        expectDepths(rec, "m1", {1}); // if, varying condition
        expectDepths(rec, "m2", {0}); // if, uniform condition: the same for every point
        expectDepths(rec, "m3", {1}); // ?:, varying
        expectDepths(rec, "m4", {1});
        expectDepths(rec, "m5", {0}); // ?:, uniform
        expectDepths(rec, "m6", {0});
        expectDepths(rec, "m7", {0});  // for with a uniform counter and condition
        expectDepths(rec, "m8", {1});  // while: the condition of a varying loop is in the region
        expectDepths(rec, "m9", {1});  // ... and so is its body
        expectDepths(rec, "m10", {1}); // for: the increment
        expectDepths(rec, "m11", {1}); // for: the body
        expectDepths(rec, "m25", {1}); // an unqualified counter is varying
        expectDepths(rec, "m12", {1}); // a uniform loop with a break under a varying condition: the whole body, from its first statement
        expectDepths(rec, "m17", {2}); // ... and the varying `if` inside it is one more
        expectDepths(rec, "m13", {1});
        expectDepths(rec, "m14", {0}); // a break under a uniform condition changes nothing
        expectDepths(rec, "m15", {0});
        expectDepths(rec, "m16", {1}); // continue under a varying condition, written before the statement
        expectDepths(rec, "m26", {0}); // the inner break leaves the inner loop only: the outer body is uniform
        expectDepths(rec, "m27", {1}); // the inner loop's body is varying from its first statement
        expectDepths(rec, "m28", {1});
        expectDepths(rec, "m29", {0}); // the points are together again after the inner loop
        expectDepths(rec, "m30", {1}); // the numbered form `break 1` is the same as a bare break (`break 2` and `continue 2` are refused by RSL 1's grammar: "Break target not found")
        expectDepths(rec, "m31", {1});
        expectDepths(rec, "m18", {1}); // illuminance
        expectDepths(rec, "m19", {1}); // gather
        expectDepths(rec, "m20", {1}); // gather's else block
        // the depth follows inlined calls
        expectDepths(rec, "h", {0, 1, 2, 1}); // top, inside an if, inside an illuminance inside an if, called by h2 inside an if
        expectDepths(rec, "m23", {0, 1, 2, 1});
        expectDepths(rec, "h2", {1});
        expectDepths(rec, "hv", {0, 1});  // top, inside an illuminance
        expectDepths(rec, "m24", {1, 2}); // the function's own varying if is one more
        // an array declared in a called function is at the depth of the call plus the regions of the function body that enclose it
        expectArrayDepths(rec, "a", {0, 1, 1});
        expectArrayDepths(rec, "b", {1, 2, 2});
        expectArrayDepths(rec, "c", {0, 1, 1});
        expectArrayDepths(rec, "top", {0});
        expectArrayDepths(rec, "inner", {1});

        // the light constructs, in light shaders
        for (int which = 0; which < 2; ++which) {
            CRecorder lrec;
            SOutcome lout;
            {
                SObserverScope scope(&lrec);
                lout = compileSource(which == 0 ? kRegionsIlluminate : kRegionsSolar, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO);
            }
            EXPECT_MSG(lout.status == OR_STATUS_OK, "light %d: status %d", which, (int)lout.status);
            expectDepths(lrec, which == 0 ? "m21" : "m22", {1});
            EXPECT(lrec.depthAtCompiled == 0 && lrec.illumAtCompiled == 0);
        }
    }

    // ---- (e) Rsl2_Front_InterimRefusal ---------------------------------------------------------------------------------------------------

    void testRefusal() {
        struct SCase {
                const char *construct;
                const char *file;
                uint32_t line;
        };
        const SCase cases[] = {{"a struct definition", "r.sl2", 12}, {"a member of \"S\" named 'x'", "dir/q.sl2", 3}, {"->", "f.sl2", 99}};
        for (const SCase &c : cases) {
            rslcapi::CCollector sink(nullptr, nullptr, 10);
            rslcapi::reportInterimRefusal(sink, c.construct, c.file, c.line);
            EXPECT_MSG(sink.stored().size() == 1, "%zu records", sink.stored().size());
            if (sink.stored().size() != 1)
                continue;
            const rslcapi::SDiagRecord &r = sink.stored()[0];
            const std::string message = std::string("not supported by this library version yet: ") + c.construct + " (planned for spec 044)";
            EXPECT_MSG(r.message == message, "message \"%s\"", r.message.c_str());
            EXPECT(r.severity == OR_RSLC_SEVERITY_ERROR);
            EXPECT(r.category == OR_RSLC_CATEGORY_LANGUAGE);
            EXPECT(r.sourceName == c.file && r.line == c.line);
            EXPECT_MSG(r.text == std::string(c.file) + "(" + std::to_string(c.line) + ") Error: " + message, "text \"%s\"", r.text.c_str());
        }
    }

    // ---- (f) Rsl2_Front_NoSharedState ----------------------------------------------------------------------------------------------------

    const char *kSourceX =
        "float helper(float x) { return x * 2; }\n"
        "surface same(float Kd = 0.5)\n"
        "{\n"
        "    float a[2] = {1, 2};\n"
        "    illuminance(P, N, PI / 2) { Ci += Cl * (L . N) * helper(a[1]); }\n"
        "    Ci = Ci * Kd; Oi = Os;\n"
        "}\n";

    // Phase 6 (T095): the same, with the abort in the middle of a real member access. The source defines a struct, declares a variable of it, reads and writes
    // its members and passes a member expression to a function; the observer aborts when the code of that call is generated, so the registry holds the type, the
    // function holds the aggregate and its leaves, and the member access is half generated.
    const char *kSourceS =
        "struct Acc { float a = 1; float arr[2] = {1, 2}; };\n"
        "float helper(float x) { return x * 2; }\n"
        "surface mid(float Kd = 0.5)\n"
        "{\n"
        "    Acc s;\n"
        "    s->a = Kd;\n"
        "    s = Acc(\"a\", Kd);\n" // a hidden variable of the front end (`__ctor0`): the counter of them is state of the compile
        "    float r = helper(s->arr[1] + s->a);\n"
        "    Ci = r; Oi = Os;\n"
        "}\n";

    class CAbortAtCallObserver : public rslcapi::IFrontObserver {
        public:
            bool aborted = false;
            bool sawStruct = false;
            void onCall(const char *callee, int, int) override {
                if (strcmp(callee, "helper") == 0) {
                    aborted = true;
                    throw CCompileAbort{};
                }
            }
            bool sawHidden = false;
            void onCompiled(CScriptContext &ctx) override {
                sawStruct = ctx.structTypes != nullptr && ctx.structTypes->lookup("Acc") != nullptr; // the aborted compile held the type when it ended
                sawHidden = ctx.hiddenCounter > 0;                                                    // and a hidden variable of the front end
            }
    };

    // Compile F: the observer fills the context with every kind of half-built state a compile aborted in the middle of a member access would
    // leave (the level, the flag, the depth, two struct scopes holding a type under construction and a broken one), then aborts.
    class CAbortingObserver : public rslcapi::IFrontObserver {
        public:
            void onContextReady(CScriptContext &ctx) override {
                ctx.languageLevel = SLC_LEVEL_RSL2;
                ctx.layer1Used = true;
                ctx.varyingDepth = 3;
                CStructRegistry &reg = *ctx.structTypes;
                reg.pushScope();
                CStructType *half = reg.open("Half", at("f.sl2", 1)); // a type whose closing brace was never read
                half->members.push_back(dmember("x", SLC_FLOAT));
                reg.pushScope();
                CStructType *loop = reg.open("Loop", at("f.sl2", 2));
                loop->members.push_back(makeStructMember("me", loop));
                reg.finish(ctx, loop); // registered as broken
                throw CCompileAbort{};
            }
    };

    // Compile C: the context the next compile gets is fresh, whatever the previous one left
    class CFreshObserver : public rslcapi::IFrontObserver {
        public:
            bool checked = false;
            bool fresh = false;
            void onContextReady(CScriptContext &ctx) override {
                checked = true;
                fresh = ctx.languageLevel == SLC_LEVEL_RSL1 && !ctx.layer1Used && ctx.varyingDepth == 0 && ctx.structTypes != nullptr && ctx.structTypes->scopeDepth() == 1 &&
                        ctx.structTypes->size() == 0 && ctx.structTypes->lookup("Half") == nullptr && ctx.structTypes->lookup("Loop") == nullptr && ctx.structTypes->lookup("Acc") == nullptr &&
                        ctx.hiddenCounter == 0;
            }
    };

    void testNoSharedState() {
        const bool jit = jitAvailable();
        struct SBytes {
                std::string rslo, slo;
        };
        auto compileBoth = [&]() {
            SBytes b;
            SOutcome r = compileSource(kSourceX, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO);
            EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject, "X (rslo) status %d", (int)r.status);
            b.rslo = r.object;
            if (jit) {
                SOutcome s = compileSource(kSourceX, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_SLO);
                EXPECT_MSG(s.status == OR_STATUS_OK && s.haveObject, "X (slo) status %d", (int)s.status);
                b.slo = s.object;
            }
            return b;
        };
        auto abortOnce = [&]() {
            CAbortingObserver f;
            SOutcome out;
            {
                SObserverScope scope(&f);
                out = compileSource(kSourceX, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO);
            }
            EXPECT_MSG(out.status == OR_STATUS_ERROR, "F: status %d", (int)out.status);
            EXPECT_MSG(out.aborted == OR_RSLC_ABORT_COMPILE, "F: aborted %d", (int)out.aborted);
            EXPECT(!out.haveObject);
            EXPECT(rslcapi::frontObserverSlot() == nullptr);
        };
        auto freshOnce = [&]() {
            CFreshObserver c;
            SOutcome out;
            {
                SObserverScope scope(&c);
                out = compileSource(kSourceX, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO);
            }
            EXPECT_MSG(out.status == OR_STATUS_OK, "C: status %d", (int)out.status);
            EXPECT(c.checked);
            EXPECT_MSG(c.fresh, "the compile after the aborted one did not get a fresh context");
            EXPECT(rslcapi::frontObserverSlot() == nullptr);
        };

        const SBytes before = compileBoth(); // X, F, C, X
        abortOnce();
        freshOnce();
        const SBytes after = compileBoth();
        EXPECT(!before.rslo.empty() && before.rslo == after.rslo);
        EXPECT(before.slo == after.slo);

        abortOnce(); // the order reversed: F first, then X, then C, then X
        const SBytes reversed = compileBoth();
        freshOnce();
        abortOnce();
        const SBytes last = compileBoth();
        EXPECT(before.rslo == reversed.rslo && before.rslo == last.rslo);
        EXPECT(before.slo == reversed.slo && before.slo == last.slo);
        EXPECT(rslcapi::frontObserverSlot() == nullptr);

        // Phase 6 (T095): an abort in the middle of a real member access, between two compiles of the same struct source and one of X
        auto compileS = [&]() {
            SBytes b;
            SOutcome r = compileSource(kSourceS, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO);
            EXPECT_MSG(r.status == OR_STATUS_OK && r.haveObject, "S (rslo) status %d", (int)r.status);
            b.rslo = r.object;
            if (jit) {
                SOutcome t = compileSource(kSourceS, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_SLO);
                EXPECT_MSG(t.status == OR_STATUS_OK && t.haveObject, "S (slo) status %d", (int)t.status);
                b.slo = t.object;
            }
            return b;
        };
        auto abortInAccess = [&]() {
            CAbortAtCallObserver f;
            SOutcome out;
            {
                SObserverScope scope(&f);
                out = compileSource(kSourceS, OR_RSLC_LANGUAGE_AUTO, OR_RSLC_FORMAT_RSLO);
            }
            EXPECT_MSG(f.aborted, "the observer never saw the call after the member access");
            EXPECT_MSG(f.sawStruct, "the aborted compile did not hold the struct type when it ended");
            EXPECT_MSG(f.sawHidden, "the aborted compile had made no hidden variable");
            EXPECT_MSG(out.status == OR_STATUS_ERROR && out.aborted == OR_RSLC_ABORT_COMPILE && !out.haveObject, "S aborted: status %d, aborted %d", (int)out.status, (int)out.aborted);
            EXPECT(rslcapi::frontObserverSlot() == nullptr);
        };
        const SBytes sBefore = compileS();
        abortInAccess();
        freshOnce();
        const SBytes sAfter = compileS();
        EXPECT(!sBefore.rslo.empty() && sBefore.rslo == sAfter.rslo);
        EXPECT(sBefore.slo == sAfter.slo);
        abortInAccess();
        const SBytes xAfter = compileBoth();
        EXPECT(before.rslo == xAfter.rslo && before.slo == xAfter.slo);
        EXPECT(rslcapi::frontObserverSlot() == nullptr);
    }

} // namespace

int main(int argc, char **argv) {
    setvbuf(stderr, nullptr, _IOLBF, 0);
    if (argc < 2) {
        fprintf(stderr, "usage: test_rsl2_front_end <level|registry|leaves|regions|refusal|nosharedstate>\n");
        return 2;
    }
    const std::string mode = argv[1];
    if (mode == "level")
        testLevel();
    else if (mode == "registry")
        testRegistry();
    else if (mode == "leaves")
        testLeaves();
    else if (mode == "regions")
        testRegions();
    else if (mode == "refusal")
        testRefusal();
    else if (mode == "nosharedstate")
        testNoSharedState();
    else {
        fprintf(stderr, "unknown mode %s\n", mode.c_str());
        return 2;
    }
    if (failures != 0)
        fprintf(stderr, "%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
