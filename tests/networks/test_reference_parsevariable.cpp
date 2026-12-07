/*
 * Spec 034, Phase 2 (T021), labels networks, common: Reference_ParseVariableRefuses (contracts/reference-parameters.md "Declaration", R7).
 *
 * parseVariable() is called from 67 sites that must not change: it answers FALSE for every `reference ...` declaration, as it does for any unknown
 * word, and it still parses every class and type it parsed before, including a parameter literally named `reference` (the word is a keyword only
 * while parseReference() runs). This program uses nothing new, so it compiles on the starting tree: it is a characterisation (green on arrival,
 * shown red by a scratch flip of one expected value) that the grammar change must keep green. Links libRIBCommon only.
 */
#include <cstdio>
#include <cstring>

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

    struct Accepted {
            const char *declaration;
            EVariableClass container;
            EVariableType type;
            int numItems, numFloats;
            EVariableStorage storage;
            const char *name; // the name the declaration carries ("" when it carries none)
    };

    void run() {
        // every form the declaration grammar knows today, with what it answers (the table was read off the starting tree)
        const Accepted accepted[] = {
            {"float x", CONTAINER_VERTEX, TYPE_FLOAT, 1, 1, STORAGE_NONE, "x"},
            {"uniform color c", CONTAINER_UNIFORM, TYPE_COLOR, 1, 3, STORAGE_NONE, "c"},
            {"varying point p", CONTAINER_VARYING, TYPE_POINT, 1, 3, STORAGE_NONE, "p"},
            {"constant string s", CONTAINER_CONSTANT, TYPE_STRING, 1, 1, STORAGE_NONE, "s"},
            {"facevarying normal n", CONTAINER_FACEVARYING, TYPE_NORMAL, 1, 3, STORAGE_NONE, "n"},
            {"vertex float[4] a", CONTAINER_VERTEX, TYPE_FLOAT, 4, 4, STORAGE_NONE, "a"},
            {"uniform matrix m", CONTAINER_UNIFORM, TYPE_MATRIX, 1, 16, STORAGE_NONE, "m"},
            {"integer i", CONTAINER_VERTEX, TYPE_INTEGER, 1, 1, STORAGE_NONE, "i"},
            {"global float g", CONTAINER_VERTEX, TYPE_FLOAT, 1, 1, STORAGE_GLOBAL, "g"},
            {"color", CONTAINER_VERTEX, TYPE_COLOR, 1, 3, STORAGE_NONE, ""}, // an inline declaration may carry no name
            // `reference` is an ordinary identifier here: a parameter may be called that (FR-021)
            {"float reference", CONTAINER_VERTEX, TYPE_FLOAT, 1, 1, STORAGE_NONE, "reference"},
            {"uniform color reference", CONTAINER_UNIFORM, TYPE_COLOR, 1, 3, STORAGE_NONE, "reference"},
            {"varying vector reference", CONTAINER_VARYING, TYPE_VECTOR, 1, 3, STORAGE_NONE, "reference"},
        };
        for (const Accepted &a : accepted) {
            CVariable v;
            std::memset(&v, 0, sizeof(v));
            if (parseVariable(&v, nullptr, a.declaration) != TRUE)
                std::fprintf(stderr, "parseVariable refused \"%s\"\n", a.declaration);
            NW_CHECK(parseVariable(&v, nullptr, a.declaration) == TRUE);
            NW_CHECK(v.container == a.container);
            NW_CHECK(v.type == a.type);
            NW_CHECK(v.numItems == a.numItems);
            NW_CHECK(v.numFloats == a.numFloats);
            NW_CHECK(v.storage == a.storage);
            NW_CHECK(std::strcmp(v.name, a.name) == 0);
        }

        // a name given by the caller wins over an absent one in the text
        CVariable named;
        std::memset(&named, 0, sizeof(named));
        NW_CHECK(parseVariable(&named, "given", "uniform float") == TRUE);
        NW_CHECK(std::strcmp(named.name, "given") == 0 && named.container == CONTAINER_UNIFORM && named.type == TYPE_FLOAT);

        // every reference declaration is refused, as an unknown word is
        const char *const refused[] = {
            "reference float x",
            "reference color Kd",
            "reference point P",
            "reference vector v",
            "reference normal n",
            "reference matrix M",
            "reference string s",
            "reference float[2] a",
            "uniform reference float x",
            "varying reference color c",
            "reference",
            "reference reference",
            "reference float reference",
        };
        for (const char *declaration : refused) {
            CVariable v;
            std::memset(&v, 0, sizeof(v));
            if (parseVariable(&v, nullptr, declaration) != FALSE)
                std::fprintf(stderr, "parseVariable accepted \"%s\"\n", declaration);
            NW_CHECK(parseVariable(&v, nullptr, declaration) == FALSE);
        }
    }

} // namespace

int main() {
    run();
    if (g_failures != 0) {
        std::printf("Reference_ParseVariableRefuses: FAILED (%d)\n", g_failures);
        return 1;
    }
    std::printf("Reference_ParseVariableRefuses: ok\n");
    return 0;
}
