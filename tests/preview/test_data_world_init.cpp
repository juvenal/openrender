#include <cassert>
#include <cstdio>
#include <cstring>

#include "common/algebra.h"
#include "ri/dataviewer/dataLoad.h"
#include "ri/render/photonMap.h"

static int g_pass = 0, g_fail = 0;
#define CHECK(expr)                                                         \
    do {                                                                    \
        if (expr) {                                                         \
            ++g_pass;                                                       \
        }                                                                   \
        else {                                                              \
            ++g_fail;                                                       \
            fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #expr); \
        }                                                                   \
    } while (0)

// A photon map's read constructor combines its own stored fromWorld/toWorld matrices with the
// matrices the caller gives it (the data viewer gives identity) -- if the caller handed over
// zeros instead of identity, the combined transform silently degenerates to the zero matrix.
// Writing identity as the file's own matrices means the correct combined result is exactly
// identity, bit for bit -- any deviation pins the landmine.
static void writePhotonMapFixture(const char *path) {
    // CPhotonMap::write(NULL) persists the matrices the map was constructed with as the file's own
    // stored matrices -- identity here, so the read-side assertions below rest on open()'s own
    // pass-through and not on a zero * identity coincidence.
    matrix identity;
    identitym(identity);
    CPhotonMap *map = new CPhotonMap(path, NULL, identity, identity);

    float P[3] = {1, 2, 3};
    float N[3] = {0, 0, 1};
    float I[3] = {0, 0, 1};
    float C[3] = {1, 1, 1};
    map->store(P, N, I, C);

    map->modifying = TRUE;
    map->write(NULL);
    delete map;
}

static bool isIdentity(const float *m) {
    for (int row = 0; row < 4; row++)
        for (int col = 0; col < 4; col++) {
            float expected = (row == col) ? 1.0f : 0.0f;
            if (m[row + 4 * col] != expected)
                return false;
        }
    return true;
}

int main() {
    const char *path = "test_data_world_init_scratch.ptm";
    writePhotonMapFixture(path);

    CDataDocument doc;
    EDataFileType type = doc.open(path);

    CHECK(type == DATA_PHOTONMAP);
    CHECK(doc.view() != NULL);

    CPhotonMap *pm = dynamic_cast<CPhotonMap *>(doc.view());
    CHECK(pm != NULL);
    if (pm != NULL) {
        CHECK(isIdentity(pm->to));
        CHECK(isIdentity(pm->from));
    }

    float bmin[3], bmax[3];
    doc.view()->bound(bmin, bmax);
    for (int i = 0; i < 3; i++) {
        CHECK(bmin[i] > -C_INFINITY && bmin[i] < C_INFINITY);
        CHECK(bmax[i] > -C_INFINITY && bmax[i] < C_INFINITY);
    }

    remove(path);

    printf("test_data_world_init: %d pass, %d fail\n", g_pass, g_fail);
    return g_fail > 0 ? 1 : 0;
}
