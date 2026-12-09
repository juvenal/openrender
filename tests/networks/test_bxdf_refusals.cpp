/*
 * Spec 034, Phase 5 (T077), labels networks, bxdf, closures: what a Bxdf statement refuses, and what it keeps (contracts/reference-parameters.md rows 6 to 13, "Bxdf
 * only" row 10; data-model.md CBxdfInstance). One program, one section per ctest (argv[1]).
 *
 *   Refusals            NetworkBxdf_Refusals             a 1.0.0 table with a smaller structSize, a 1.1.0 table with no buildPoint, with no connectable array, with
 *                                                        connectable[p] == 0, an OR_BXDF_INT and an OR_BXDF_STRING parameter (each CODE_INCAPABLE), the type pairs of R9,
 *                                                        an unknown parameter and an unresolved handle: the statement is refused, nothing is bound, no key is taken
 *   StatementOwnsValues NetworkBxdf_StatementOwnsItsValues the numbers, strings and pointers the instance keeps are copies: later statements rewind the RIB parser's
 *                                                        arena (gotcha 40) and the instance still holds what the statement said
 *
 * Red on the starting code: a Bxdf with a reference is refused with the interim error whatever the table says, so the diagnostics differ; and a 1.0.0 table is not
 * registered (the registry demands sizeof(OrBxdfTable)).
 */
#include <cstddef>
#include <cstring>

#include "bxdfInstance.h"
#include "bxdfRegistry.h"
#include "nw_support.h"

using namespace nwt;
using namespace openrender::shading;

namespace {

    OrBxdfData *createAny(const void *const *, const OrBxdfDiagnostics *) {
        return reinterpret_cast<OrBxdfData *>(new int(1));
    }
    void destroyAny(OrBxdfData *data) { delete reinterpret_cast<int *>(data); }
    const OrClosureNode *buildNothing(const OrBxdfData *, const OrBxdfPoint *, const OrClosureAllocator *) { return nullptr; }
    const OrClosureNode *buildPointNothing(const OrBxdfData *, const void *const *, const OrBxdfPoint *, const OrClosureAllocator *) { return nullptr; }

    const OrBxdfParam kFloat1[] = {{"Kd", OR_BXDF_FLOAT, {0.5f, 0, 0}, 0.0f, -1.0f, OR_BXDF_CLAMP, "a float"}};
    const OrBxdfParam kTypes[] = {{"F", OR_BXDF_FLOAT, {0.5f, 0, 0}, 0.0f, -1.0f, OR_BXDF_CLAMP, "a float"},
                                  {"I", OR_BXDF_INT, {1, 0, 0}, 0.0f, -1.0f, OR_BXDF_CLAMP, "an integer"},
                                  {"S", OR_BXDF_STRING, {0, 0, 0}, 0.0f, -1.0f, OR_BXDF_CLAMP, "a string"},
                                  {"C", OR_BXDF_COLOR, {1, 1, 1}, 0.0f, -1.0f, OR_BXDF_CLAMP, "a colour"}};
    // connectable says yes to all four: the table's types, not its flags, decide for an integer and a string
    const unsigned char kAllYes[] = {1, 1, 1, 1};
    const unsigned char kNo[] = {0};
    const unsigned char kYes[] = {1};

    // `size`: the declared structSize (the 1.0.0 form ends after `build`)
    OrBxdfTable makeTable(const char *name, uint32_t version, uint32_t size, const OrBxdfParam *params, int numParams, const unsigned char *connectable, decltype(OrBxdfTable::buildPoint) buildPoint) {
        OrBxdfTable t;
        std::memset(&t, 0, sizeof(t));
        t.header.structSize = size;
        t.header.abiVersion = version;
        t.name = name;
        t.params = params;
        t.numParams = numParams;
        t.create = createAny;
        t.destroy = destroyAny;
        t.build = buildNothing;
        t.connectable = connectable;
        t.buildPoint = buildPoint;
        return t;
    }
    const uint32_t kOldSize = (uint32_t)(offsetof(OrBxdfTable, build) + sizeof(((OrBxdfTable *)nullptr)->build));

    OrBxdfTable g_old = makeTable("t_old", OR_ABI_VERSION(1, 0, 0), kOldSize, kFloat1, 1, nullptr, nullptr);
    OrBxdfTable g_noBuildPoint = makeTable("t_nobuildpoint", OR_BXDF_ABI_VERSION, sizeof(OrBxdfTable), kFloat1, 1, kYes, nullptr);
    OrBxdfTable g_noArray = makeTable("t_noarray", OR_BXDF_ABI_VERSION, sizeof(OrBxdfTable), kFloat1, 1, nullptr, buildPointNothing);
    OrBxdfTable g_no = makeTable("t_noconn", OR_BXDF_ABI_VERSION, sizeof(OrBxdfTable), kFloat1, 1, kNo, buildPointNothing);
    OrBxdfTable g_types = makeTable("t_types", OR_BXDF_ABI_VERSION, sizeof(OrBxdfTable), kTypes, 4, kAllYes, buildPointNothing);
    // the table of the ownership test: a float, a string and a colour (the float and the colour connectable)
    const OrBxdfParam kValues[] = {{"F", OR_BXDF_FLOAT, {0.25f, 0, 0}, 0.0f, -1.0f, OR_BXDF_CLAMP, "a float"},
                                   {"S", OR_BXDF_STRING, {0, 0, 0}, 0.0f, -1.0f, OR_BXDF_CLAMP, "a string"},
                                   {"C", OR_BXDF_COLOR, {1, 1, 1}, 0.0f, -1.0f, OR_BXDF_CLAMP, "a colour"}};
    const unsigned char kValuesYes[] = {1, 0, 1};
    OrBxdfTable g_values = makeTable("t_values", OR_BXDF_ABI_VERSION, sizeof(OrBxdfTable), kValues, 3, kValuesYes, buildPointNothing);

    bool registerAll() {
        bool ok = true;
        for (OrBxdfTable *t : {&g_old, &g_noBuildPoint, &g_noArray, &g_no, &g_types, &g_values})
            ok = registerBxdf(t, "test_bxdf_refusals") && ok;
        return ok;
    }

    const char *kNodes =
        "Pattern \"nw_s\" \"a\"\n"
        "Pattern \"nw_color\" \"c\"\n"
        "Pattern \"nw_point\" \"p\"\n"
        "Pattern \"nw_matrix\" \"m\"\n";

    void sectionRefusals() {
        NW_CHECK(registerAll()); // a 1.0.0 table (structSize ends after build) registers
        // row 10: the table cannot take a connection
        expectRefused("a 1.0.0 table", kNodes, "Bxdf \"t_old\" \"reference float Kd\" [\"a:f\"]\n", "cannot be connected", RIE_INCAPABLE);
        expectRefused("no buildPoint", kNodes, "Bxdf \"t_nobuildpoint\" \"reference float Kd\" [\"a:f\"]\n", "cannot be connected", RIE_INCAPABLE);
        expectRefused("no connectable array", kNodes, "Bxdf \"t_noarray\" \"reference float Kd\" [\"a:f\"]\n", "cannot be connected", RIE_INCAPABLE);
        expectRefused("connectable 0", kNodes, "Bxdf \"t_noconn\" \"reference float Kd\" [\"a:f\"]\n", "cannot be connected", RIE_INCAPABLE);
        expectRefused("an integer parameter", kNodes, "Bxdf \"t_types\" \"reference float I\" [\"a:f\"]\n", "cannot be connected", RIE_INCAPABLE);
        expectRefused("a string parameter", kNodes, "Bxdf \"t_types\" \"reference float S\" [\"a:f\"]\n", "cannot be connected", RIE_INCAPABLE);
        // the 1.0.0 table still takes literals: it is not refused as a table
        {
            Session s;
            s.rib("Bxdf \"t_old\" \"float Kd\" [0.75]\n");
            NW_CHECK(diags().empty());
            NW_CHECK(attrs()->bxdf());
        }
        // rows 8, 11, 12: the parameter exists, the declaration agrees with it, the types of the output and the parameter agree
        expectRefused("no such parameter", kNodes, "Bxdf \"diffuse\" \"reference float nosuch\" [\"a:f\"]\n", "has no parameter \"nosuch\"", RIE_BADTOKEN);
        expectRefused("declared colour, parameter float", kNodes, "Bxdf \"diffuse\" \"reference color Kd\" [\"c:c\"]\n", "declared reference color but parameter \"Kd\" of \"diffuse\" is float", RIE_BADTOKEN);
        expectRefused("declared matrix, parameter float", kNodes, "Bxdf \"diffuse\" \"reference matrix Kd\" [\"m:m\"]\n", "declared reference matrix", RIE_BADTOKEN);
        expectRefused("float output into a colour parameter", kNodes, "Bxdf \"plastic\" \"reference color specularcolor\" [\"a:f\"]\n", "the types must match", RIE_BADTOKEN);
        expectRefused("point output into a float parameter", kNodes, "Bxdf \"diffuse\" \"reference float Kd\" [\"p:p\"]\n", "the types must match", RIE_BADTOKEN);
        // row 6 and the split rows (shared with the other statements)
        expectRefused("unresolved handle", kNodes, "Bxdf \"diffuse\" \"reference float Kd\" [\"nowhere:f\"]\n", "no pattern node \"nowhere\" is defined in this scope at this statement",
                      RIE_BADHANDLE);
        expectRefused("a parameter twice", kNodes, "Bxdf \"diffuse\" \"reference float Kd\" [\"a:f\"] \"float Kd\" [0.5]\n", "is given twice", RIE_BADTOKEN);
        // the colour and point-like pair is accepted with its one warning, either way
        {
            Session s;
            s.rib(std::string(kNodes) + "Bxdf \"plastic\" \"reference color specularcolor\" [\"p:p\"]\n");
            NW_CHECK(countCode(diags(), RIE_CONSISTENCY) == 1);
            const CBxdfInstance *b = bxdfInstanceOf(attrs()->bxdf());
            NW_CHECK(b != nullptr && b->network != nullptr);
        }
    }

    void sectionOwnsValues() {
        NW_CHECK(registerAll());
        Session s;
        s.rib(std::string(kNodes) + "Bxdf \"t_values\" \"h\" \"float F\" [0.5] \"string S\" [\"hello world\"] \"reference color C\" [\"c:c\"]\n");
        NW_CHECK(diags().empty());
        // statements after it rewind the RIB parser's arena: many of them, each with parameters of its own
        std::string noise;
        for (int i = 0; i < 300; ++i)
            noise += "Pattern \"nw_scale\" \"noise" + std::to_string(i) + "\" \"uniform float k\" [" + std::to_string(i) + "]\n";
        s.rib(noise);
        const CBxdfInstance *b = bxdfInstanceOf(attrs()->bxdf());
        NW_CHECK(b != nullptr);
        if (b == nullptr)
            return;
        NW_CHECK(b->network != nullptr && b->connections.size() == 1 && b->connections[0].param == 2);
        NW_CHECK(b->numbers.size() >= 9 && b->values.size() == 3 && b->strings.size() == 3 && b->stringPointers.size() == 3);
        if (b->numbers.size() < 9 || b->values.size() != 3 || b->strings.size() != 3 || b->stringPointers.size() != 3)
            return;
        NW_CHECK(b->numbers[0] == 0.5f); // the literal, not what the arena holds now
        NW_CHECK(b->strings[1] == "hello world");
        NW_CHECK(b->stringPointers[1] == b->strings[1].c_str()); // the pointer a string parameter's value points at
        NW_CHECK(b->values[0] == &b->numbers[0]);                // every value points into the instance's own storage
        NW_CHECK(b->values[2] == &b->numbers[6]);
        NW_CHECK(b->values[1] == &b->stringPointers[1]);
        NW_CHECK(*static_cast<const char *const *>(b->values[1]) == b->strings[1].c_str());
        // the connected parameter keeps its default in create's values (a connected parameter's create value is its default)
        NW_CHECK(b->numbers[6] == 1.0f && b->numbers[7] == 1.0f && b->numbers[8] == 1.0f);
        for (const void *v : b->values)
            NW_CHECK(v != nullptr);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string section = argc > 1 ? argv[1] : "";
    if (section == "Refusals")
        sectionRefusals();
    else if (section == "OwnsValues")
        sectionOwnsValues();
    else {
        std::fprintf(stderr, "test_bxdf_refusals: unknown section \"%s\"\n", section.c_str());
        return 2;
    }
    if (failures() != 0)
        std::fprintf(stderr, "test_bxdf_refusals %s: %d check(s) failed\n", section.c_str(), failures());
    return failures() == 0 ? 0 : 1;
}
