/**
 * GitHub #362: main of the camera-sample draws contract program.
 *   test_shading_contract_sampler_indexbase Interp|Jit
 */
#include <cstdio>
#include <cstring>

#include "cases_362.h"

int main(int argc, char **argv) {
    const char *which = argc > 1 ? argv[1] : "";
    if (strcmp(which, "Interp") == 0)
        return caseSamplerIndexBase(false);
#ifdef SHADING_CONTRACT_HAVE_JIT
    if (strcmp(which, "Jit") == 0)
        return caseSamplerIndexBase(true);
#endif
    fprintf(stderr, "usage: %s Interp|Jit\n", argv[0]);
    return 2;
}
