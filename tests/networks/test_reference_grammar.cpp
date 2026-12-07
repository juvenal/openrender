/*
 * Spec 034, Phase 2 (T021), labels networks, common: the `reference` declaration class (contracts/reference-parameters.md "Declaration",
 * data-model.md `EVariableClass` and `CVariable` for a reference declaration). Links libRIBCommon only. One program, one section per ctest (argv[1]).
 *
 *   Accepts          Reference_Grammar_Accepts: parseReference() of `reference float|color|point|vector|normal|matrix <name>` answers
 *                    container CONTAINER_REFERENCE, the target type, numItems 1, numFloats 1 and the name; the name may be `reference` itself
 *                    (the word is a keyword only at the head of the declaration)
 *   ParsesForLater   Reference_Grammar_ParsesForLaterRefusal: `reference string x` and `reference float[2] x` parse (the consumer check refuses them
 *                    later, with the statement's name in the message)
 *   Refuses          Reference_Grammar_Refuses: `reference struct s`, `reference bxdf b`, `reference varying color x` (no class keyword may be
 *                    combined), `reference` with no type, with no name, and a declaration that is not a reference
 *   EnumAppended     Reference_EnumAppended: CONTAINER_UNIFORM to CONTAINER_CONSTANT keep their values 0 to 4; CONTAINER_REFERENCE is 5
 *
 * Reference_ParseVariableRefuses (the other half: parseVariable() refuses every `reference ...` and still parses every class it parsed) is in
 * test_reference_parsevariable.cpp, a program that compiles on the starting tree.
 *
 * Red on the starting tree: does not compile (parseReference and CONTAINER_REFERENCE do not exist).
 */
#include <cstdio>
#include <cstring>
#include <string>

#include "common/variable.h"

namespace {

    int g_failures = 0;
#define NW_CHECK(cond)                                                                    \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                                                 \
        }                                                                                 \
    } while (0)

    int parse(CVariable &v, const char *declaration) {
        std::memset(&v, 0, sizeof(v));
        return parseReference(&v, declaration);
    }

    void sectionAccepts() {
        struct Case {
                const char *declaration;
                EVariableType type;
                const char *name;
        };
        const Case cases[] = {
            {"reference float x", TYPE_FLOAT, "x"},
            {"reference color Kd", TYPE_COLOR, "Kd"},
            {"reference point P0", TYPE_POINT, "P0"},
            {"reference vector v_1", TYPE_VECTOR, "v_1"},
            {"reference normal N", TYPE_NORMAL, "N"},
            {"reference matrix M", TYPE_MATRIX, "M"},
            {"reference  color   spaced", TYPE_COLOR, "spaced"},
            {"reference float reference", TYPE_FLOAT, "reference"},
        };
        for (const Case &c : cases) {
            CVariable v;
            NW_CHECK(parse(v, c.declaration) == TRUE);
            NW_CHECK(v.container == CONTAINER_REFERENCE);
            NW_CHECK(v.type == c.type);
            NW_CHECK(v.numItems == 1);
            NW_CHECK(v.numFloats == 1);
            NW_CHECK(std::strcmp(v.name, c.name) == 0);
        }
    }

    void sectionParsesForLater() {
        CVariable v;
        NW_CHECK(parse(v, "reference string x") == TRUE);
        NW_CHECK(v.container == CONTAINER_REFERENCE && v.type == TYPE_STRING && v.numItems == 1 && v.numFloats == 1 && std::strcmp(v.name, "x") == 0);
        NW_CHECK(parse(v, "reference float[2] x") == TRUE);
        NW_CHECK(v.container == CONTAINER_REFERENCE && v.type == TYPE_FLOAT && v.numItems == 2 && v.numFloats == 1 && std::strcmp(v.name, "x") == 0);
        NW_CHECK(parse(v, "reference color[3] c") == TRUE);
        NW_CHECK(v.numItems == 3 && v.numFloats == 1);
    }

    void sectionRefuses() {
        const char *const bad[] = {
            "reference struct s",
            "reference bxdf b",
            "reference varying color x",
            "reference uniform float x",
            "reference vertex color c",
            "reference constant float c",
            "reference global float g",
            "uniform reference float x",
            "reference",
            "reference float",
            "reference color[2]",
            "float x",
            "uniform color c",
            "",
            "referencefloat x",
        };
        for (const char *declaration : bad) {
            CVariable v;
            if (parse(v, declaration) != FALSE)
                std::fprintf(stderr, "parseReference accepted \"%s\"\n", declaration);
            NW_CHECK(parse(v, declaration) == FALSE);
        }
    }

    void sectionEnumAppended() {
        NW_CHECK(static_cast<int>(CONTAINER_UNIFORM) == 0);
        NW_CHECK(static_cast<int>(CONTAINER_VERTEX) == 1);
        NW_CHECK(static_cast<int>(CONTAINER_VARYING) == 2);
        NW_CHECK(static_cast<int>(CONTAINER_FACEVARYING) == 3);
        NW_CHECK(static_cast<int>(CONTAINER_CONSTANT) == 4);
        NW_CHECK(static_cast<int>(CONTAINER_REFERENCE) == 5);
    }

} // namespace

int main(int argc, char **argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    std::string name;
    if (which == "Accepts") {
        sectionAccepts();
        name = "Reference_Grammar_Accepts";
    }
    else if (which == "ParsesForLater") {
        sectionParsesForLater();
        name = "Reference_Grammar_ParsesForLaterRefusal";
    }
    else if (which == "Refuses") {
        sectionRefuses();
        name = "Reference_Grammar_Refuses";
    }
    else if (which == "EnumAppended") {
        sectionEnumAppended();
        name = "Reference_EnumAppended";
    }
    else {
        std::printf("usage: test_reference_grammar <Accepts|ParsesForLater|Refuses|EnumAppended>\n");
        return 2;
    }
    if (g_failures != 0) {
        std::printf("%s: FAILED (%d)\n", name.c_str(), g_failures);
        return 1;
    }
    std::printf("%s: ok\n", name.c_str());
    return 0;
}
