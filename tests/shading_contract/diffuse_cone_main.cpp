/**
 * GitHub #245: main of the diffuse(P, N, angle) contract program.
 *   test_shading_contract_diffuse_cone Interp|Jit
 */
#include <cstdio>
#include <cstring>

#include "cases_245.h"

int main(int argc, char **argv) {
    const char *which = argc > 1 ? argv[1] : "";
    if (strcmp(which, "Interp") == 0)
        return caseDiffuseCone(false);
#ifdef SHADING_CONTRACT_HAVE_JIT
    if (strcmp(which, "Jit") == 0)
        return caseDiffuseCone(true);
#endif
    fprintf(stderr, "usage: %s Interp|Jit\n", argv[0]);
    return 2;
}
