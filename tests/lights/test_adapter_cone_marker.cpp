/*
 * Spec 041, Phase 7 (T075), LightAdapter_ConeMarker-{rslo,slo,sources} (labels light_service, shading): every saved light entry says whether it came from a cone `solar`,
 * `CShadedLight::cone` (data-model.md "New fields", research R8 risk 3: the classic adapter reports a cone entry as CONE, never selected). Written at every site that fills
 * an entry; no existing reader reads it, so no image changes.
 *
 * rslo, slo: a consumer hook (raytrace, one thread, under closuremode "closures", in the named format) first POISONS the thread's arena (a block of 0xFF bytes allocated and
 * released with memBegin/memEnd, so the memory the run reuses holds non-zero bytes and an entry whose `cone` is never written reads true). Four lights are bound, each in a
 * category of its own: lt_category_light (illuminate) "a", lt_solar_cone and lt_solar_cone_angle "b", lt_solar_delta "c" (and the shipped ambientlight, no category).
 * The public iterateLights then runs five times, each with a different saveCat (so the lighting cache misses and `freeLights` recycles the nodes of the run before), and the
 * `cone` flag of every entry of `ss->lights` is checked each time (by the multiset of flags: a recycled node keeps the `instance` it was first made for, so it is not a
 * key):
 *     saveCat 0   all four lights: cone false for the illuminate and for solar(axis, 0), true for the bare solar() and for solar(axis, 0.1)   {F, F, T, T}
 *     +b          the two cone solars                                                                                                       {T, T}
 *     +a          the illuminate alone: it recycles the node a cone solar left (the head of the free list) and must write false              {F}
 *     +c          solar(axis, 0) alone, recycling the illuminate's node                                                                      {F}
 *     -a          everything outside "a": the two cones and the delta                                                                       {T, T, F}
 * Then callAmbient runs the shipped ambientlight (after a second poisoning): its entry in `alights` exists and has cone false.
 * sources: a source scan (the file API, no git) of the three files that write `distant`: every `distant =` write in src/libshader/shading/shading.cpp (4: the two ambient
 * entries, jitIlluminateEnd, jitSolarEnd), src/libshader/shading/execute.cpp (2: the saveLighting macro and runAmbientLights) and src/ri/hiders/photon.cpp (1: the photon
 * hook's ambient entry) has a `cone =` write within three lines, and there are seven of them. callAmbient reaches only one of the three ambient sites at run time, the
 * photon hook is not observable without the photon pass: the scan is what guards the others.
 *
 * Red on the Phase 6 tree: does not build (no CShadedLight::cone).
 */
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "attributes.h"
#include "serviceTestSupport.h"
#include "shaderRefs.h"

using namespace lighttest;
using namespace lighttest::service;

namespace {

    // Fills the memory the next allocations of the thread's arena will reuse with non-zero bytes
    void poisonThreadArena(CShadingContext &ctx) {
        memBegin(ctx.threadMemory);
        for (int i = 0; i < 16; ++i) {
            void *p = ralloc(32768, ctx.threadMemory);
            std::memset(p, 0xFF, 32768);
        }
        memEnd(ctx.threadMemory);
    }

    void markers(const std::string &format) {
        const std::string rib =
            "Projection \"orthographic\"\n"
            "LightSource \"lt_category_light\" \"illum\" \"string __category\" [\"a\"]\n"
            "LightSource \"lt_solar_delta\" \"delta\" \"string __category\" [\"c\"]\n"
            "LightSource \"lt_solar_cone\" \"cone\" \"string __category\" [\"b\"]\n"
            "LightSource \"lt_solar_cone_angle\" \"coneangle\" \"string __category\" [\"b\"]\n"
            "LightSource \"ambientlight\" \"amb\"\n"
            "WorldBegin\n  AttributeBegin\n    Bxdf \"diffuse\"\n    Polygon \"P\" [-4 -4 1  4 -4 1  4 4 1  -4 4 1]\n  AttributeEnd\nWorldEnd\n";
        struct Run {
                const char *what;
                char category; // 0: none; 'a', 'b', 'c': the category; capital: inverted ('A' is -a)
                std::vector<bool> expected;
        };
        // the multiset of flags each run must leave, as sorted vectors of bool (false before true)
        const std::vector<Run> runs = {{"all four", 0, {false, false, true, true}},
                                       {"+b: the two cones", 'b', {true, true}},
                                       {"+a: the illuminate recycles a cone's node", 'a', {false}},
                                       {"+c: solar(axis, 0) recycles the illuminate's node", 'c', {false}},
                                       {"-a: everything outside a", 'A', {false, true, true}}};
        std::vector<std::vector<bool>> got(runs.size());
        int ambientEntries = 0, ambientCone = -1;
        bool ran = false, haveIds = false;
        std::mutex lock;
        CHarnessConsumer consumer([&](CShadingContext &ctx, const openrender::shading::ClosureBatch &, CRecorder &) {
            std::lock_guard<std::mutex> l(lock);
            CShadingState *ss = ctx.currentShadingState;
            if (ran || ss == nullptr || ss->currentAttributes == nullptr)
                return;
            ran = true;
            int idA = 0, idB = 0, idC = 0;
            for (const CActiveLight *a = ss->currentAttributes->lightSources; a != nullptr; a = a->next) {
                const CShaderInstance *inst = lightInstanceOf(*a);
                const std::string name = inst->shaderDescription()->name;
                const int id = (inst->categories != nullptr) ? inst->categories[0] : 0;
                if (name == "lt_category_light")
                    idA = id;
                else if (name == "lt_solar_cone")
                    idB = id;
                else if (name == "lt_solar_delta")
                    idC = id;
            }
            haveIds = idA != 0 && idB != 0 && idC != 0 && idA != idB && idB != idC && idA != idC;
            const int n = ss->numVertices;
            std::vector<float> unitN(3 * (size_t)n), costheta((size_t)n, -1.0f);
            for (int i = 0; i < n; ++i) {
                const float *N = ss->varying[VARIABLE_N] + 3 * i;
                const float len = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
                for (int k = 0; k < 3; ++k)
                    unitN[3 * (size_t)i + k] = len > 0.0f ? N[k] / len : N[k];
            }
            std::vector<int> tags((size_t)n, 0);
            poisonThreadArena(ctx);
            for (size_t r = 0; r < runs.size(); ++r) {
                int saveCat = 0;
                switch (runs[r].category) {
                case 'a': saveCat = idA; break;
                case 'b': saveCat = idB; break;
                case 'c': saveCat = idC; break;
                case 'A': saveCat = -idA; break;
                default: break;
                }
                std::fill(ss->tags, ss->tags + n, 0); // a light runs with the state's tags: every point active
                std::fill(tags.begin(), tags.end(), 0);
                int numActive = n, numPassive = 0;
                ctx.iterateLights(ss->varying[VARIABLE_P], unitN.data(), costheta.data(), n, tags.data(), numActive, numPassive, saveCat, FALSE, ss->varying, ss->currentShaderInstance);
                for (const CShadedLight *e = ss->lights; e != nullptr; e = e->next)
                    got[r].push_back(e->cone);
                std::sort(got[r].begin(), got[r].end());
            }
            // the ambient entry: its own run, after a fresh poisoning
            poisonThreadArena(ctx);
            std::vector<float> result(3 * (size_t)n, 0.0f);
            std::fill(ss->tags, ss->tags + n, 0);
            ss->ambientLightsExecuted = FALSE;
            ctx.callAmbient(result.data());
            for (const CShadedLight *e = ss->alights; e != nullptr; e = e->next) {
                ++ambientEntries;
                ambientCone = e->cone ? 1 : 0;
            }
        });
        SessionOptions o;
        o.hider = "raytrace";
        o.threads = 1;
        o.size = 8;
        o.format = format;
        o.consumer = &consumer;
        o.rib = rib;
        const SessionResult r = runSession(o);
        for (const std::string &t : r.errorTexts)
            lighttest::fail(__FILE__, __LINE__, "the session reported an error: " + t);
        LT_CHECK(ran);
        LT_CHECK(haveIds); // the three categories bound, with ids of their own
        for (size_t i = 0; i < runs.size(); ++i) {
            std::vector<bool> expected = runs[i].expected;
            std::sort(expected.begin(), expected.end());
            if (got[i] != expected) {
                std::string g, e;
                for (bool b : got[i])
                    g += b ? " T" : " F";
                for (bool b : expected)
                    e += b ? " T" : " F";
                lighttest::fail(__FILE__, __LINE__, std::string(runs[i].what) + " (" + format + "): the entries' cone flags are {" + g + " }, expected {" + e + " }");
            }
        }
        LT_CHECK(ambientEntries >= 1); // the ambient run left an entry (so the check below sees one)
        LT_CHECK_INT(ambientCone, 0);  // and its cone is false, on a poisoned arena
    }

    // every write of `distant` in the three files that fill a CShadedLight has a write of `cone` within three lines (the seven sites of the cone marker)
    void sourcesScan() {
        const char *const files[] = {"src/libshader/shading/shading.cpp", "src/libshader/shading/execute.cpp", "src/ri/hiders/photon.cpp"};
        int total = 0, paired = 0;
        for (const char *file : files) {
            const std::string text = readSourceFile(file);
            LT_CHECK(!text.empty());
            std::vector<std::string> lines;
            size_t pos = 0;
            while (pos <= text.size()) {
                const size_t e = text.find('\n', pos);
                lines.push_back(text.substr(pos, e == std::string::npos ? std::string::npos : e - pos));
                if (e == std::string::npos)
                    break;
                pos = e + 1;
            }
            int inFile = 0, pairedInFile = 0;
            for (size_t i = 0; i < lines.size(); ++i) {
                const size_t d = lines[i].find("distant = ");
                if (d == std::string::npos)
                    continue;
                // a write, not a declaration or a comment: `->distant = ` (the macro's line is `cLight->distant = (__distant)`)
                if (d < 2 || lines[i].compare(d - 2, 2, "->") != 0)
                    continue;
                ++inFile;
                bool has = false;
                for (size_t j = (i >= 3 ? i - 3 : 0); j <= i + 3 && j < lines.size() && !has; ++j)
                    has = lines[j].find("->cone = ") != std::string::npos;
                if (has)
                    ++pairedInFile;
                else
                    lighttest::fail(__FILE__, __LINE__, std::string(file) + ":" + std::to_string(i + 1) + ": a `distant` write with no `cone` write within three lines");
            }
            std::printf("  %s: %d distant write(s), %d with a cone write beside\n", file, inFile, pairedInFile);
            total += inFile;
            paired += pairedInFile;
        }
        LT_CHECK_INT(total, 7);
        LT_CHECK_INT(paired, total);
    }

} // namespace

int main(int argc, char **argv) {
    const CommandLine c = parseCommandLine(argc, argv);
    if (c.section == "rslo" || c.section == "slo")
        markers(c.section);
    else if (c.section == "sources")
        sourcesScan();
    else {
        std::fprintf(stderr, "usage: test_adapter_cone_marker rslo|slo|sources\n");
        return 2;
    }
    return LT_RESULT(("LightAdapter_ConeMarker-" + c.section).c_str());
}
