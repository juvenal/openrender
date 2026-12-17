/*
 * Spec 041, Phase 3 (T022): the light-kind registry of contracts/light-abi.md "Registry" (FR-013, FR-022, SC-008, US8). One program, one section
 * per process (the section is the first argument), so every section sees a registry nobody else touched:
 *
 *   LightRegistry_Builtins        the ten built-in names resolve to ten distinct tables with the right header (structSize, abiVersion), all
 *                                 nine entry points set; lookup is exact and case sensitive; an unknown name finds nothing
 *   LightRegistry_NewerMinor      a newer MINOR of the supported MAJOR registers with exactly one warning
 *   LightRegistry_WrongMajor      an unsupported MAJOR is refused with exactly one diagnostic and nothing is registered
 *   LightRegistry_SmallTable      header.structSize below the floor (offsetof(evalEmission) + sizeof(evalEmission)) is refused with one
 *                                 diagnostic and nothing is registered; exactly the floor registers
 *   LightRegistry_Collision       a second table with a taken NAME is refused whole (its own alias is not registered either); the first stays;
 *                                 a built-in's name is protected the same way
 *   LightRegistry_AliasCollision  a table whose ALIAS is a taken name or alias is refused whole (its own name is not registered either)
 *   LightRegistry_TestKind        a kind defined in another file (light_registry_testkind.cpp) registers through OR_REGISTER_LIGHT, and
 *                                 findLightKind returns its table by its name and by its alias; the built-ins still resolve (registry level
 *                                 only: the service does not exist in this phase)
 *   LightRegistry_Rsl2Refuses     the rsl2 slot is registered, its create returns null with exactly one CODE_INCAPABLE naming spec 047, and
 *                                 nothing else is created or registered in its place (registry level: the service half is Phase 5's
 *                                 LightRegistry_Rsl2ServiceNotWired)
 *
 * Red on the starting tree: does not build (no lightAbi.h, lightAbi.hpp or lightRegistry.h).
 */
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>

#include "lightAbi.hpp"
#include "lightHarness.h"
#include "lightRegistry.h"

using namespace openrender::shading;
using lighttest::CaptureSink;

const OrLightKindTable *ltTestKindTable(); // light_registry_testkind.cpp

namespace {

    OrLightInstance *createNone(int, const OrLightParam *) { return nullptr; }
    void destroyNone(OrLightInstance *) {}
    void prepareNone(OrLightInstance *, OrLightHost *, const OrLightFrameView *) {}
    void classifyNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, uint8_t *) {}
    void sampleDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const float *, OrDirectSamples *) {}
    void pdfDirectNone(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const OrLightPoint *, const float *, float *, uint8_t *) {}
    void sampleEmissionNone(OrLightInstance *, OrLightHost *, int, const float *, const float *, const uint64_t *, OrEmissionSamples *) {}
    void pdfEmissionNone(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, float *, float *, uint8_t *) {}
    void evalEmissionNone(OrLightInstance *, OrLightHost *, int, const OrLightPoint *, const float *, const float *, const uint64_t *, float *, uint8_t *) {}

    // the floor of the structSize rule: the table must reach the end of its last entry point
    constexpr size_t kFloor = offsetof(OrLightKindTable, evalEmission) + sizeof(((OrLightKindTable *)nullptr)->evalEmission);

    OrLightKindTable makeTable(const char *name, uint32_t version = OR_LIGHT_ABI_VERSION, uint32_t size = sizeof(OrLightKindTable), const OrLightAlias *aliases = nullptr, int numAliases = 0) {
        OrLightKindTable t;
        std::memset(&t, 0, sizeof(t));
        t.header.structSize = size;
        t.header.abiVersion = version;
        t.name = name;
        t.aliases = aliases;
        t.numAliases = numAliases;
        t.create = createNone;
        t.destroy = destroyNone;
        t.prepare = prepareNone;
        t.classify = classifyNone;
        t.sampleDirect = sampleDirectNone;
        t.pdfDirect = pdfDirectNone;
        t.sampleEmission = sampleEmissionNone;
        t.pdfEmission = pdfEmissionNone;
        t.evalEmission = evalEmissionNone;
        return t;
    }

    const char *const kBuiltins[] = {"point", "spot", "distant", "rect", "sphere", "mesh", "environment", "classic", "boundarea", "rsl2"};

    void builtins() {
        LT_CHECK_INT(kFloor, 104); // the table ends at its last entry point (LP64)
        std::set<const OrLightKindTable *> distinct;
        for (const char *name : kBuiltins) {
            const OrLightKindTable *t = findLightKind(name);
            LT_CHECK(t != nullptr);
            if (t == nullptr)
                continue;
            distinct.insert(t);
            LT_CHECK(t->name != nullptr && std::strcmp(t->name, name) == 0);
            LT_CHECK_INT(t->header.structSize, sizeof(OrLightKindTable));
            LT_CHECK_INT(t->header.abiVersion, OR_LIGHT_ABI_VERSION);
            LT_CHECK(t->numAliases >= 0 && (t->numAliases == 0 || t->aliases != nullptr));
            // every entry point is set, the stubs of this phase included: a kind that cannot answer says UNSUPPORTED, it does not leave a hole
            LT_CHECK(t->create != nullptr && t->destroy != nullptr && t->prepare != nullptr && t->classify != nullptr);
            LT_CHECK(t->sampleDirect != nullptr && t->pdfDirect != nullptr && t->sampleEmission != nullptr && t->pdfEmission != nullptr && t->evalEmission != nullptr);
            // an alias, when a built-in has one, resolves to its own table
            for (int i = 0; i < t->numAliases; ++i)
                LT_CHECK(findLightKind(t->aliases[i].name) == t);
        }
        LT_CHECK_INT(distinct.size(), 10);
        // exact and case sensitive; an unknown name or a null finds nothing
        LT_CHECK(findLightKind("Point") == nullptr);
        LT_CHECK(findLightKind("POINT") == nullptr);
        LT_CHECK(findLightKind("point ") == nullptr);
        LT_CHECK(findLightKind("lt_no_such_light_kind") == nullptr);
        LT_CHECK(findLightKind("") == nullptr);
        LT_CHECK(findLightKind(nullptr) == nullptr);
    }

    void newerMinor() {
        static const OrLightKindTable newer = makeTable("lt_newer_minor", OR_ABI_VERSION(1, 2, 0)); // 1.1.0 is the current version since spec 042 (decision M3, 2026-12-15)
        CaptureSink sink;
        LT_CHECK(registerLightKind(&newer, "test_light_registry"));
        LT_CHECK(findLightKind("lt_newer_minor") == &newer);
        // exactly one warning, from checkPluginVersion's declared-version overload, naming the family
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK_INT(sink.countOfSeverity(DIAGNOSTIC_WARNING), 1);
        LT_CHECK_INT(sink.countContaining("light plug-in"), 1);
        // the version the host implements loads without a word
        static const OrLightKindTable same = makeTable("lt_same_version");
        sink.clear();
        LT_CHECK(registerLightKind(&same, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 0);
    }

    void wrongMajor() {
        static const OrLightKindTable future = makeTable("lt_future_major", OR_ABI_VERSION(2, 0, 0));
        static const OrLightKindTable past = makeTable("lt_past_major", OR_ABI_VERSION(0, 9, 0));
        CaptureSink sink;
        LT_CHECK(!registerLightKind(&future, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK_INT(sink.countOfSeverity(DIAGNOSTIC_ERROR), 1);
        LT_CHECK_INT(sink.first().code, CODE_VERSION);
        LT_CHECK_INT(sink.countContaining("light plug-in"), 1);
        LT_CHECK(findLightKind("lt_future_major") == nullptr); // nothing of it is registered
        sink.clear();
        LT_CHECK(!registerLightKind(&past, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK(findLightKind("lt_past_major") == nullptr);
        LT_CHECK(findLightKind("point") != nullptr); // the registry itself is untouched
    }

    void smallTable() {
        // the table-size rule: a table whose header says it ends before its last entry point is refused; the floor itself is enough
        static const OrLightKindTable below = makeTable("lt_below_floor", OR_LIGHT_ABI_VERSION, (uint32_t)(kFloor - 1));
        static const OrLightKindTable headerOnly = makeTable("lt_header_only", OR_LIGHT_ABI_VERSION, (uint32_t)sizeof(OrTableHeader));
        static const OrLightKindTable exact = makeTable("lt_exactly_floor", OR_LIGHT_ABI_VERSION, (uint32_t)kFloor);
        CaptureSink sink;
        LT_CHECK(!registerLightKind(&below, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK_INT(sink.first().code, CODE_VERSION);
        LT_CHECK_INT(sink.countContaining("light plug-in"), 1);
        LT_CHECK(findLightKind("lt_below_floor") == nullptr);
        sink.clear();
        LT_CHECK(!registerLightKind(&headerOnly, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK(findLightKind("lt_header_only") == nullptr);
        sink.clear();
        LT_CHECK(registerLightKind(&exact, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 0);
        LT_CHECK(findLightKind("lt_exactly_floor") == &exact);
        // a null table and a table with no name are refused too, without a crash
        sink.clear();
        static const OrLightKindTable noName = makeTable("");
        LT_CHECK(!registerLightKind(nullptr, "test_light_registry"));
        LT_CHECK(!registerLightKind(&noName, "test_light_registry"));
        LT_CHECK(sink.total() >= 1);
    }

    void collision() {
        static const OrLightAlias firstAliases[] = {{"lt_dup_first_alias", 0}};
        static const OrLightKindTable first = makeTable("lt_dup", OR_LIGHT_ABI_VERSION, sizeof(OrLightKindTable), firstAliases, 1);
        static const OrLightAlias secondAliases[] = {{"lt_dup_second_alias", 0}};
        static const OrLightKindTable second = makeTable("lt_dup", OR_LIGHT_ABI_VERSION, sizeof(OrLightKindTable), secondAliases, 1);
        static const OrLightKindTable againstBuiltin = makeTable("point");
        CaptureSink sink;
        LT_CHECK(registerLightKind(&first, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 0);
        const OrLightKindTable *builtinPoint = findLightKind("point");
        LT_CHECK(builtinPoint != nullptr);

        // the same name again: the whole second table is refused, its alias included; the first stays
        LT_CHECK(!registerLightKind(&second, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK(findLightKind("lt_dup") == &first);
        LT_CHECK(findLightKind("lt_dup_first_alias") == &first);
        LT_CHECK(findLightKind("lt_dup_second_alias") == nullptr);
        // a built-in's name is protected the same way
        sink.clear();
        LT_CHECK(!registerLightKind(&againstBuiltin, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK(findLightKind("point") == builtinPoint && findLightKind("point") != &againstBuiltin);
    }

    void aliasCollision() {
        static const OrLightAlias aliasOfBuiltin[] = {{"point", 0}};
        static const OrLightKindTable takesBuiltinName = makeTable("lt_alias_takes_builtin", OR_LIGHT_ABI_VERSION, sizeof(OrLightKindTable), aliasOfBuiltin, 1);
        static const OrLightAlias ownAlias[] = {{"lt_shared_alias", 0}};
        static const OrLightKindTable owner = makeTable("lt_alias_owner", OR_LIGHT_ABI_VERSION, sizeof(OrLightKindTable), ownAlias, 1);
        static const OrLightAlias sameAlias[] = {{"lt_shared_alias", 0}};
        static const OrLightKindTable takesAlias = makeTable("lt_alias_takes_alias", OR_LIGHT_ABI_VERSION, sizeof(OrLightKindTable), sameAlias, 1);
        static const OrLightAlias nameAsAlias[] = {{"lt_alias_owner", 0}};
        static const OrLightKindTable takesName = makeTable("lt_alias_takes_name", OR_LIGHT_ABI_VERSION, sizeof(OrLightKindTable), nameAsAlias, 1);
        CaptureSink sink;
        const OrLightKindTable *builtinPoint = findLightKind("point");

        // an alias equal to a built-in's name: the whole table is refused, its own name is not registered either
        LT_CHECK(!registerLightKind(&takesBuiltinName, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK(findLightKind("lt_alias_takes_builtin") == nullptr);
        LT_CHECK(findLightKind("point") == builtinPoint);

        // an alias equal to another table's alias, and one equal to another table's name
        sink.clear();
        LT_CHECK(registerLightKind(&owner, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 0);
        LT_CHECK(findLightKind("lt_shared_alias") == &owner);
        LT_CHECK(!registerLightKind(&takesAlias, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK(findLightKind("lt_alias_takes_alias") == nullptr);
        LT_CHECK(findLightKind("lt_shared_alias") == &owner);
        sink.clear();
        LT_CHECK(!registerLightKind(&takesName, "test_light_registry"));
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK(findLightKind("lt_alias_takes_name") == nullptr);
        LT_CHECK(findLightKind("lt_alias_owner") == &owner);
    }

    void testKind() {
        // light_registry_testkind.cpp registered itself before main(), through OR_REGISTER_LIGHT; the first use of the registry takes it
        const OrLightKindTable *byName = findLightKind("lt_testkind");
        LT_CHECK(byName != nullptr && byName == ltTestKindTable());
        LT_CHECK(findLightKind("lt_testkind_alias") == byName); // an alias resolves to its table
        LT_CHECK(findLightKind("LT_TESTKIND") == nullptr);
        // the built-ins are still all there, and each still distinct from it
        for (const char *name : kBuiltins) {
            const OrLightKindTable *t = findLightKind(name);
            LT_CHECK(t != nullptr && t != byName);
        }
        // registering the same getter's table a second time through the function is a collision, refused whole
        CaptureSink sink;
        LT_CHECK(!registerLightKind(ltTestKindTable(), "test_light_registry"));
        LT_CHECK_INT(sink.total(), 1);
        LT_CHECK(findLightKind("lt_testkind") == byName);
    }

    void rsl2Refuses() {
        const OrLightKindTable *rsl2 = findLightKind("rsl2");
        LT_CHECK(rsl2 != nullptr); // the slot is registered
        if (rsl2 == nullptr)
            return;
        LT_CHECK(rsl2->create != nullptr);
        CaptureSink sink;
        OrLightInstance *made = rsl2->create(0, nullptr);
        LT_CHECK(made == nullptr);
        // exactly one diagnostic: CODE_INCAPABLE, an error, naming RSL 2.0 and spec 047
        LT_CHECK_INT(sink.total(), 1);
        const CaptureSink::Record r = sink.first();
        LT_CHECK_INT(r.code, CODE_INCAPABLE);
        LT_CHECK_INT(r.severity, DIAGNOSTIC_ERROR);
        LT_CHECK(r.message.find("RSL 2.0") != std::string::npos);
        LT_CHECK(r.message.find("spec 047") != std::string::npos);
        // asking again still creates nothing
        LT_CHECK(rsl2->create(0, nullptr) == nullptr);
        // destroy takes null (light-abi.md rule 5), and nothing else was registered in the slot's place
        rsl2->destroy(nullptr);
        LT_CHECK(findLightKind("rsl2") == rsl2);
        for (const char *name : {"rsl2_light", "plausible", "rsl2:point"})
            LT_CHECK(findLightKind(name) == nullptr);
    }

} // namespace

int main(int argc, char **argv) {
    const lighttest::CommandLine cl = lighttest::parseCommandLine(argc, argv);
    const std::string &which = cl.section;
    if (which == "Builtins")
        builtins();
    else if (which == "NewerMinor")
        newerMinor();
    else if (which == "WrongMajor")
        wrongMajor();
    else if (which == "SmallTable")
        smallTable();
    else if (which == "Collision")
        collision();
    else if (which == "AliasCollision")
        aliasCollision();
    else if (which == "TestKind")
        testKind();
    else if (which == "Rsl2Refuses")
        rsl2Refuses();
    else {
        std::printf("usage: test_light_registry <Builtins|NewerMinor|WrongMajor|SmallTable|Collision|AliasCollision|TestKind|Rsl2Refuses>\n");
        return 2;
    }
    return LT_RESULT(("LightRegistry_" + which).c_str());
}
