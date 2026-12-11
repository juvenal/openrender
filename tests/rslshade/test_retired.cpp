// Spec 052 (libRSLShade) Phase 8, Shade_RetiredAddressesBounded (E11; the coordinator's review of SEngine::retired). White box: it links the internal
// archive and reads the engine's list of retired instance addresses through the seam of api/testSeam.h.
//
// The engine keys per-call-site caches (a texture handle, bound parameters, the shader key) by an instance's ADDRESS, so the library tells each shading
// context which instances were freed. A burst that opens several slots, followed by single-threaded create/release churn, leaves the other contexts
// behind for ever: the list of retired addresses must stay bounded (kMaxRetiredAddressesSeam) however long the churn, and the idle contexts must still
// read the right texture afterwards (a context that was behind when the list was cleared forgets everything).
//
//   1. open N slots at once (N evaluations held together inside the host's getAttribute, each then reading a texture of its own name)
//   2. 4000 create / evaluate / release cycles on one thread; after every one the list's length is checked against the bound
//   3. rounds of N concurrent evaluations of NEW instances (their addresses are the freed ones') reading other textures: each sees its own pixels
//
// Usage: rslshade_test_retired --probes=<dir of the compiled probes>
#include <chrono>
#include <condition_variable>
#include <thread>

#include "api/testSeam.h"
#include "probe_support.h"

using namespace rslsprobe;
using namespace rslshost;

namespace {

    constexpr int kSlots = 4;
    constexpr int kChurn = 4000;
    constexpr int kRounds = 8;

    // Holds `target` threads inside a host callback until all have arrived (or gives up after 10 s)
    struct SBarrier {
            std::mutex lock;
            std::condition_variable cv;
            int target = 0, arrived = 0;
            bool timedOut = false;
            void arm(int n) {
                std::lock_guard<std::mutex> g(lock);
                target = n;
                arrived = 0;
            }
            void arrive() {
                std::unique_lock<std::mutex> g(lock);
                if (target == 0)
                    return;
                if (++arrived >= target) {
                    cv.notify_all();
                    return;
                }
                if (!cv.wait_for(g, std::chrono::seconds(10), [&] { return arrived >= target; }))
                    timedOut = true;
            }
    };

    SImage image(unsigned shift) {
        SImage img;
        img.info.structSize = sizeof(img.info);
        img.info.width = 16;
        img.info.height = 16;
        img.info.channels = 3;
        img.info.sampleType = OR_RSLS_SAMPLE_U8;
        img.pixels.resize(16 * 16 * 3);
        for (unsigned y = 0; y < 16; ++y)
            for (unsigned x = 0; x < 16; ++x)
                for (unsigned c = 0; c < 3; ++c)
                    img.pixels[(y * 16 + x) * 3 + c] = (unsigned char)((x + shift) * 37u + y * 11u + c * 71u + (x + shift) * y) % 251u;
        return img;
    }

    std::vector<float> lookup(OrRslsSession *session, OrRslsInstance *in, const char *name) {
        setString(in, "name", name);
        const SOut out = evaluateBoth(session, in, nullptr, makeBatch(true));
        EXPECT_MSG(out.status == OR_STATUS_OK, name << ": " << recordsText(out.records));
        std::vector<float> data = out.ci;
        data.insert(data.end(), out.oi.begin(), out.oi.end());
        return data;
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    const std::string probes = argValue(argc, argv, "probes");
    if (probes.empty()) {
        fprintf(failStream(), "usage: rslshade_test_retired --probes=<dir>\n");
        return 2;
    }
    for (uint8_t fmt : formats()) {
        const std::string f = fmt == 2 ? " .slo" : " .rslo";
        SBarrier barrier;
        CHost host;
        host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "f", {1.0f}, OR_RSLS_VALUE_FLOAT);
        host.images["pa"] = image(0);
        host.images["pb"] = image(5);
        for (int k = 0; k < kSlots; ++k)
            host.images["burst" + std::to_string(k)] = image(0);
        for (int k = 0; k < kSlots; ++k)
            host.images["check" + std::to_string(k)] = image(5);
        host.inCallback = [&](const std::string &member) {
            if (member == "attribute")
                barrier.arrive();
        };
        OrRslsSession *session = hostSession(&host, nullptr, kSlots);
        if (session == nullptr)
            return 1;
        OrRslsShader *shader = loadFile(session, probePath(probes, "rsls_probe_attr_tex", fmt), formatOf(fmt));
        if (shader == nullptr) {
            orRslsSessionDestroy(session);
            return 1;
        }
        auto make = [&]() {
            OrRslsInstance *in = nullptr;
            EXPECT(orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, nullptr, &in, nullptr) == OR_STATUS_OK);
            return in;
        };
        // the pixels each image must give
        const std::vector<float> refA = [&] {
            OrRslsInstance *in = make();
            auto r = lookup(session, in, "pa");
            orRslsInstanceRelease(in);
            return r;
        }();
        const std::vector<float> refB = [&] {
            OrRslsInstance *in = make();
            auto r = lookup(session, in, "pb");
            orRslsInstanceRelease(in);
            return r;
        }();
        EXPECT_MSG(!sameBits(refA, refB), "the two images do not differ" << f);

        // 1. N slots at once
        {
            barrier.arm(kSlots);
            std::vector<std::thread> threads;
            for (int k = 0; k < kSlots; ++k)
                threads.emplace_back([&, k] {
                    OrRslsInstance *in = make();
                    const auto got = lookup(session, in, ("burst" + std::to_string(k)).c_str());
                    EXPECT_MSG(sameBits(got, refA), "the burst lookup " << k << " is not its image" << f);
                    orRslsInstanceRelease(in);
                });
            for (std::thread &t : threads)
                t.join();
            barrier.arm(0);
            EXPECT_MSG(!barrier.timedOut, "the " << kSlots << " evaluations were never held together" << f);
        }

        // 2. churn on one thread: the list stays bounded
        size_t worst = 0;
        for (int i = 0; i < kChurn; ++i) {
            OrRslsInstance *in = make();
            if (in == nullptr)
                break;
            const auto got = lookup(session, in, (i % 2) == 0 ? "pa" : "pb");
            if (i < 4)
                EXPECT_MSG(sameBits(got, (i % 2) == 0 ? refA : refB), "churn " << i << f);
            orRslsInstanceRelease(in);
            const size_t held = openrender::rsls::internal::retiredAddressCount(session);
            if (held > worst)
                worst = held;
        }
        EXPECT_MSG(worst <= openrender::rsls::internal::kMaxRetiredAddressesSeam,
                   "the list of retired addresses reached " << worst << " (the bound is " << openrender::rsls::internal::kMaxRetiredAddressesSeam << ")" << f);

        // 3. the N slots again, with new instances (made at addresses the churn freed), reading other textures
        size_t wrong = 0;
        for (int round = 0; round < kRounds; ++round) {
            barrier.arm(kSlots);
            std::vector<std::thread> threads;
            std::mutex m;
            for (int k = 0; k < kSlots; ++k)
                threads.emplace_back([&, k] {
                    OrRslsInstance *in = make();
                    const auto got = lookup(session, in, ("check" + std::to_string(k)).c_str());
                    if (!sameBits(got, refB)) {
                        std::lock_guard<std::mutex> g(m);
                        ++wrong;
                    }
                    orRslsInstanceRelease(in);
                });
            for (std::thread &t : threads)
                t.join();
            barrier.arm(0);
            EXPECT_MSG(!barrier.timedOut, "the " << kSlots << " evaluations were never held together" << f);
        }
        EXPECT_MSG(wrong == 0, wrong << " of " << kRounds * kSlots << " evaluations after the churn saw another instance's texture" << f);
        orRslsShaderRelease(shader);
        orRslsSessionDestroy(session);
    }
    return finish("retired");
}
