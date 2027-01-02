#include <cassert>
#include <cstdio>
#include <cstring>

#include "common/algebra.h"
#include "ri/dataviewer/dataLoad.h"
#include "ri/render/photonMap.h"
#include "ri/render/renderer.h"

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

// Spec 064 (FR-013): a photon map takes the world matrices as values. The ones it is constructed with are the ones
// write(NULL) puts in the file (the data viewer's tests write with no world), and nothing reads the CRenderer
// statics: they are poisoned here and must not show in the file. The map is read back through the data viewer,
// which constructs the reader with identity matrices, so the read map holds the file's own pair (swapped: see the checks).

static void fill(float *m, float base) {
    for (int row = 0; row < 4; row++)
        for (int col = 0; col < 4; col++)
            m[row + 4 * col] = base + (float)(row * 4 + col) * 0.25f; // exact in binary floating point
}

static bool sameBits(const float *a, const float *b) {
    return memcmp(a, b, sizeof(matrix)) == 0;
}

int main() {
    const char *path = "test_photonmap_by_value_scratch.ptm";

    matrix fromWorld, toWorld;
    fill(fromWorld, 1.0f);
    fill(toWorld, -3.0f);

    // The statics a map must not read
    memset(CRenderer::fromWorld, 0, sizeof(matrix));
    memset(CRenderer::toWorld, 0, sizeof(matrix));

    {
        CPhotonMap *map = new CPhotonMap(path, NULL, fromWorld, toWorld);

        float P[3] = {1, 2, 3};
        float N[3] = {0, 0, 1};
        float I[3] = {0, 0, 1};
        float C[3] = {1, 1, 1};
        map->store(P, N, I, C);

        map->modifying = TRUE;
        map->write(NULL);
        delete map;
    }

    CDataDocument doc;
    EDataFileType type = doc.open(path);

    CHECK(type == DATA_PHOTONMAP);
    CPhotonMap *pm = dynamic_cast<CPhotonMap *>(doc.view());
    CHECK(pm != NULL);
    if (pm != NULL) {
        // The reader stores to = (file's fromWorld) * (given toWorld) and from = (given fromWorld) * (file's toWorld)
        CHECK(sameBits(pm->to, fromWorld));
        CHECK(sameBits(pm->from, toWorld));
    }

    remove(path);

    printf("test_photonmap_by_value: %d pass, %d fail\n", g_pass, g_fail);
    return g_fail > 0 ? 1 : 0;
}
