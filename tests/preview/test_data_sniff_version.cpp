// GitHub #427: the data viewer's sniff reads a saved file by the saved-file format's own rule. A file of the reader's
// format major loads whatever its minor (a newer minor is the reader's ropen() warning, not a refusal); another
// major is DATA_BAD_VERSION, so orender-wire still exits 4 for it.
#include <cstdio>
#include <unistd.h>

#include "common/algebra.h"
#include "ri/core/fileResource.h"
#include "ri/dataviewer/dataLoad.h"
#include "ri/texture/pointCloud.h"

static int g_fail = 0;
#define CHECK(expr)                                                         \
    do {                                                                    \
        if (!(expr)) {                                                      \
            ++g_fail;                                                       \
            fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #expr); \
        }                                                                   \
    } while (0)

static void writePointCloud(const char *path) {
    matrix from, to;
    identitym(from);
    identitym(to);
    char *names[1] = {(char *)"_radiosity"};
    char *types[1] = {(char *)"float"};
    CPointCloud *cloud = new CPointCloud(path, from, to, NULL, 1, names, types, TRUE);
    float P[3] = {0, 0, 0}, N[3] = {0, 0, 1}, C[1] = {0.5f};
    cloud->store(C, P, N, 0.1f);
    delete cloud;
}

static void patchVersion(const char *path, int major, int minor) {
    FILE *f = fopen(path, "r+b");
    CHECK(f != NULL);
    if (f == NULL)
        return;
    const int v[2] = {major, minor};
    fseek(f, sizeof(int), SEEK_SET);
    fwrite(v, sizeof(int), 2, f);
    fclose(f);
}

int main() {
    char path[128];
    snprintf(path, sizeof(path), "data_sniff_version_%d.ptc", (int)getpid());
    writePointCloud(path);
    CHECK(dataSniff(path) == DATA_POINTCLOUD);

    patchVersion(path, kSavedFileFormatMajor, kSavedFileFormatMinor + 3); // a newer minor of the same major
    CHECK(dataSniff(path) == DATA_POINTCLOUD);

    patchVersion(path, kSavedFileFormatMajor + 1, 0); // a later major
    CHECK(dataSniff(path) == DATA_BAD_VERSION);

    patchVersion(path, kSavedFileFormatMajor - 1, 0); // an earlier major
    CHECK(dataSniff(path) == DATA_BAD_VERSION);

    remove(path);
    if (g_fail != 0)
        return 1;
    printf("test_data_sniff_version: ok\n");
    return 0;
}
