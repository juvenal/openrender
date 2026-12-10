/**
 * tests/unit/texture_tile/test_pointcloud_write_lookup.cpp
 *
 * GitHub #122: a texture3d() lookup on a point cloud that bake3d() is still writing crashed (an intermittent
 * segmentation fault on Linux, in CPointCloud::lookup's recursion). Two defects, one mode each:
 *
 *   field        CMap's `numItemsh` (the depth of the kd-tree walk) is initialised by the constructor. It was set only
 *                by read() and balance(), so a cloud made for writing (no balance()) held whatever the heap held.
 *                The cloud is constructed in storage filled with 0x7f bytes, as a recycled heap block might be.
 *   unbalanced   a lookup on a cloud that has points stored but is not balanced yet answers "nothing found" (zeros)
 *                and does not walk the unordered array (same poisoned storage as `field`); likewise after a store into
 *                a balanced cloud, whose tree is then stale.
 *   concurrent   a lookup that runs while another thread stores across the 10000 and 30000 item reallocations
 *                of CMap::store() must not read the freed array. Probabilistic on the unfixed tree: the red rate
 *                is reported with the fix proposal.
 *   loaded       a store into a cloud loaded from a file changes nothing and reports one warning naming the file; a lookup still
 *                finds the file's data (the read-only cloud takes no lock, so it takes no stores)
 *   balanced     control, green before and after: after balance() a lookup finds the stored data.
 *
 * Needs no renderer and no session: the channel list is given by name and type (the ptcapi form).
 */

#include "ri/texture/pointCloud.h"

#include "common/algebra.h"
#include "common/diagnostics.h"
#include "common/fileResource.h"
#include "common/os.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <thread>
#include <vector>

#include <unistd.h>
#include "../../support/scopedTempDir.h"

#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            fprintf(stderr, "CHECK FAILED: %s at %s:%d\n", #cond, __FILE__, __LINE__); \
            return 1;                                                                  \
        }                                                                              \
    } while (0)

namespace {

    class CRecordingDiagnostics : public CDiagnosticSink {
        public:
            std::vector<std::string> messages;
            void report(EErrorCode code, EDiagnosticSeverity, const char *message) override { messages.push_back(std::to_string((int)code) + ":" + message); }
    };

    // The test reads the protected field through a derived class.
    class CProbeCloud : public CPointCloud {
        public:
            using CPointCloud::CPointCloud;
            int treeDepthLimit() const { return numItemsh; }
    };

    // A cloud of one float channel built in storage that holds `fillByte` everywhere, like a recycled heap block.
    CProbeCloud *makeCloud(const std::string &path, unsigned char fillByte, void *&storage) {
        matrix from, to;
        identitym(from);
        identitym(to);
        char *names[1] = {(char *)"_radiosity"};
        char *types[1] = {(char *)"float"};
        storage = malloc(sizeof(CProbeCloud));
        memset(storage, fillByte, sizeof(CProbeCloud));
        return new (storage) CProbeCloud(path.c_str(), from, to, NULL, 1, names, types, TRUE);
    }

    void destroyCloud(CProbeCloud *cloud, void *storage) {
        cloud->~CProbeCloud(); // writes the file of a cloud made for writing
        free(storage);
    }

    // A plane of points 0.05 apart in x and y, each with radius 0.1 and data 1
    void storeGrid(CProbeCloud *cloud, int nx, int ny) {
        for (int j = 0; j < ny; j++) {
            for (int i = 0; i < nx; i++) {
                const float P[3] = {i * 0.05f, j * 0.05f, 0};
                const float N[3] = {0, 0, 1};
                const float C[1] = {1.0f};
                cloud->store(C, P, N, 0.1f);
            }
        }
    }

    float lookupAt(CProbeCloud *cloud, float x, float y) {
        const float P[3] = {x, y, 0};
        const float N[3] = {0, 0, 1};
        float Cl[1] = {-1.0f};
        cloud->lookup(Cl, P, N, 0);
        return Cl[0];
    }

} // namespace

int main(int argc, char **argv) {
    CHECK(argc == 2);
    const std::string mode = argv[1];

    ScopedTempDir scratch("pointcloud_write_lookup");
    const char *dir = scratch.ok() ? scratch.path().c_str() : nullptr;
    CHECK(dir != nullptr);
    const std::string path = std::string(dir) + "/cloud.ptc";
    int rc = 0;

    if (mode == "field") {
        void *storage;
        CProbeCloud *cloud = makeCloud(path, 0x7f, storage);
        const int limit = cloud->treeDepthLimit();
        if (limit != 0) {
            fprintf(stderr, "CHECK FAILED: numItemsh is %d after construction, expected 0\n", limit);
            rc = 1;
        }
        destroyCloud(cloud, storage);
    }
    else if (mode == "unbalanced") {
        void *storage;
        CProbeCloud *cloud = makeCloud(path, 0x7f, storage);
        storeGrid(cloud, 20, 20);
        const float found = lookupAt(cloud, 0.5f, 0.5f); // not balanced: nothing to find, and no walk of the array
        if (found != 0.0f) {
            fprintf(stderr, "CHECK FAILED: lookup on an unbalanced cloud gave %g, expected 0\n", found);
            rc = 1;
        }
        // Balanced, then written again: the tree is stale, the cloud is not searchable until the next balance()
        cloud->balance();
        const float balancedFound = lookupAt(cloud, 0.5f, 0.5f);
        if (balancedFound < 0.999f || balancedFound > 1.001f) {
            fprintf(stderr, "CHECK FAILED: lookup on the balanced cloud gave %g, expected 1\n", balancedFound);
            rc = 1;
        }
        storeGrid(cloud, 1, 1);
        const float stale = lookupAt(cloud, 0.5f, 0.5f);
        if (stale != 0.0f) {
            fprintf(stderr, "CHECK FAILED: lookup after another store gave %g, expected 0\n", stale);
            rc = 1;
        }
        destroyCloud(cloud, storage);
    }
    else if (mode == "balanced") {
        void *storage;
        CProbeCloud *cloud = makeCloud(path, 0x00, storage);
        storeGrid(cloud, 20, 20);
        cloud->balance();
        const float found = lookupAt(cloud, 0.5f, 0.5f);
        if (found < 0.999f || found > 1.001f) {
            fprintf(stderr, "CHECK FAILED: lookup on a balanced cloud gave %g, expected 1\n", found);
            rc = 1;
        }
        destroyCloud(cloud, storage);
    }
    else if (mode == "loaded") {
        // Write a cloud, load it back (a cloud made by the file constructor), try to store into it twice
        {
            void *storage;
            CProbeCloud *cloud = makeCloud(path, 0x00, storage);
            storeGrid(cloud, 20, 20);
            destroyCloud(cloud, storage);
        }
        CRecordingDiagnostics diagnostics;
        CDiagnosticSink *previous = installDiagnosticSink(&diagnostics);
        FILE *in = ropen(path.c_str(), "rb", filePointCloud, TRUE);
        CHECK(in != nullptr);
        matrix from, to;
        identitym(from);
        identitym(to);
        CPointCloud *loaded = new CPointCloud(path.c_str(), from, to, in);
        const int before = loaded->getNumPoints();
        const float C[1] = {5.0f};
        const float P[3] = {0.5f, 0.5f, 0};
        const float N[3] = {0, 0, 1};
        loaded->store(C, P, N, 0.1f);
        loaded->store(C, P, N, 0.1f);
        float Cl[1] = {-1};
        loaded->lookup(Cl, P, N, 0);
        if (loaded->getNumPoints() != before || before != 400 || Cl[0] < 0.999f || Cl[0] > 1.001f) {
            fprintf(stderr, "CHECK FAILED: points %d -> %d, lookup %g (expected 400 -> 400, 1)\n", before, loaded->getNumPoints(), Cl[0]);
            rc = 1;
        }
        if (diagnostics.messages.size() != 1 || diagnostics.messages[0].find(path) == std::string::npos) {
            fprintf(stderr, "CHECK FAILED: %zu warnings, expected 1 naming the file\n", diagnostics.messages.size());
            for (const std::string &m : diagnostics.messages)
                fprintf(stderr, "  %s\n", m.c_str());
            rc = 1;
        }
        delete loaded;
        installDiagnosticSink(previous);
    }
    else if (mode == "concurrent") {
        // Three readers look up while one thread stores 35000 points: the array grows at 10000 and at 30000 items.
        // Three clouds, so three pairs of reallocations.
        for (int round = 0; round < 3 && rc == 0; round++) {
            void *storage;
            CProbeCloud *cloud = makeCloud(path, 0x00, storage);
            storeGrid(cloud, 1, 1); // the readers start with one point there (an empty array is a different case)
            std::atomic<bool> done(false);
            std::atomic<long> lookups(0);
            std::vector<std::thread> readers;
            for (int t = 0; t < 3; t++) {
                readers.emplace_back([&, t]() {
                    float x = 0.01f * t;
                    while (!done.load(std::memory_order_acquire)) {
                        lookupAt(cloud, x, 0.5f);
                        lookups.fetch_add(1, std::memory_order_relaxed);
                    }
                });
            }
            storeGrid(cloud, 250, 140);
            done.store(true, std::memory_order_release);
            for (std::thread &r : readers)
                r.join();
            cloud->balance();
            const float found = lookupAt(cloud, 5.0f, 3.0f);
            if (found < 0.999f || found > 1.001f) {
                fprintf(stderr, "CHECK FAILED: lookup after the stores gave %g, expected 1\n", found);
                rc = 1;
            }
            destroyCloud(cloud, storage);
        }

        // A balanced cloud has no spare room (maxItems == numItems), so the first store after balance() reallocates at once, while
        // readers that began their walk before it are still in the old array. 20000 points: the array is large enough to be
        // unmapped when freed, so a walk that outlives it faults. A new cloud each time: CMap::store() doubles its step on every
        // reallocation, so a cloud balanced and stored into again and again would soon ask for gigabytes (not part of this test).
        for (int cycle = 0; cycle < 40 && rc == 0; cycle++) {
            void *storage;
            CProbeCloud *cloud = makeCloud(path, 0x00, storage);
            storeGrid(cloud, 200, 100);
            cloud->balance();
            std::atomic<bool> done(false);
            std::vector<std::thread> readers;
            for (int t = 0; t < 3; t++) {
                readers.emplace_back([&, t]() {
                    float x = 0.5f + 0.37f * t;
                    while (!done.load(std::memory_order_acquire))
                        lookupAt(cloud, x, 2.5f);
                });
            }
            std::this_thread::sleep_for(std::chrono::microseconds(300 + 50 * (cycle % 8))); // the readers are walking the tree
            storeGrid(cloud, 1, 1);
            done.store(true, std::memory_order_release);
            for (std::thread &r : readers)
                r.join();
            destroyCloud(cloud, storage);
        }
    }
    else {
        fprintf(stderr, "unknown mode %s\n", mode.c_str());
        rc = 2;
    }

    unlink(path.c_str());
    rmdir(dir);
    return rc;
}
