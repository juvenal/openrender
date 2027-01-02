#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unistd.h>

#include "common/algebra.h"
#include "ri/dataviewer/dataLoad.h"
#include "ri/parse/riInterface.h"
#include "ri/parse/riServices.h"
#include "ri/render/renderer.h"
#include "ri/texture/irradianceCache.h"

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

// Spec 064 (FR-013): the data viewer gives the readers the world matrices and the world bound as values, and
// never through the CRenderer statics (which a headless load never sets). A cache file whose tree cannot be read
// makes the reader build a fresh cache from the bound it was given (irradianceCache.cpp, "Are we creating a
// fresh cache"), so its bound() is a function of that argument alone. The test poisons every CRenderer world
// static two different ways and requires the same bound both times, and requires it to differ from the bound of
// a cache built from the poison (the zero bound).

// Writes a cache with no samples, then cuts the file after the header and the tree depth: the header names an
// irradiance cache, and reading the tree fails.
static bool writeTruncatedCache(const char *path) {
    matrix from, to;
    identitym(from);
    identitym(to);
    vector bmin, bmax;
    initv(bmin, -1, -1, -1);
    initv(bmax, 1, 1, 1);

    delete new CIrradianceCache(path, CACHE_WRITE, NULL, from, to, NULL, bmin, bmax);

    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return false;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fclose(f);

    // One node with no samples: centre (12) + side (4) + sample count (4) + eight child markers (32), and the int before it
    const long treeBytes = 4 + 12 + 4 + 4 + 8 * 4;
    if (size <= treeBytes)
        return false;
    return truncate(path, size - treeBytes + 4) == 0;
}

static void poison(float value, float matrixValue) {
    initv(CRenderer::worldBmin, value, value, value);
    initv(CRenderer::worldBmax, value, value, value);
    float *matrices[6] = {CRenderer::fromWorld, CRenderer::toWorld, CRenderer::fromWorld1, CRenderer::toWorld1, CRenderer::fromNDC, CRenderer::toNDC};
    for (float *m : matrices)
        for (int i = 0; i < 16; i++)
            m[i] = matrixValue;
}

static bool sameBits(const float *a, const float *b, int n) {
    return memcmp(a, b, n * sizeof(float)) == 0;
}

static void loadBound(const char *path, float *bmin, float *bmax) {
    CDataDocument doc;
    EDataFileType type = doc.open(path);
    CHECK(type == DATA_IRRADIANCECACHE);
    CHECK(doc.view() != NULL);
    if (doc.view() != NULL)
        doc.view()->bound(bmin, bmax);
}

int main() {
    const char *path = "test_data_cache_by_value_scratch.ic";

    // The writer needs what the document makes for itself: a session for the file search, the arena and a sink
    CRiStandardSession *session = new CRiStandardSession();
    globalArena.init();
    CRiInterface *sink = new CRiInterface();
    riInstallContext(sink);
    bool written = writeTruncatedCache(path);
    delete sink;
    globalArena.tini();
    delete session;
    CHECK(written);

    float zeroMin[3], zeroMax[3], garbageMin[3], garbageMax[3];

    poison(0.0f, 0.0f);
    loadBound(path, zeroMin, zeroMax);

    poison(1.0e30f, 7.0f);
    loadBound(path, garbageMin, garbageMax);

    printf("bound with zero statics:    (%g %g %g) (%g %g %g)\n", zeroMin[0], zeroMin[1], zeroMin[2], zeroMax[0], zeroMax[1], zeroMax[2]);
    printf("bound with garbage statics: (%g %g %g) (%g %g %g)\n", garbageMin[0], garbageMin[1], garbageMin[2], garbageMax[0], garbageMax[1], garbageMax[2]);

    // The same bound whatever the statics held
    CHECK(sameBits(zeroMin, garbageMin, 3));
    CHECK(sameBits(zeroMax, garbageMax, 3));

    // and the bound of the +-infinity seed the data viewer passes (transformWorldBound clamps it to a finite box), not the
    // single point at the origin a cache built from the zero statics has
    for (int i = 0; i < 3; i++) {
        CHECK(std::isfinite(zeroMin[i]) && std::isfinite(zeroMax[i]));
        CHECK(zeroMin[i] < zeroMax[i]);
    }

    remove(path);

    printf("test_data_cache_by_value: %d pass, %d fail\n", g_pass, g_fail);
    return g_fail > 0 ? 1 : 0;
}
