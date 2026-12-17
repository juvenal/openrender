/*
 * Spec 041, Phase 3 (T024): the call sites and the keys of contracts/sampling-keys.md (FR-006, FR-007, SC-006).
 *
 *   LightService_SamplingSites (labels light_service, common), modelled on AreaLight_SamplingSites:
 *     - the four values 0xFF30 to 0xFF33 (kLightSelectSite, kLightDirectSite, kLightVisibilitySite, kLightSubpathSite);
 *     - no overlap with 0xFF11 and 0xFF12 (photon.cpp's file-local sites), with 057's range 0xFF20 to 0xFF2F, nor with each other; all in
 *       spec 041's block 0xFF30 to 0xFF3F, above 0xFF00 and inside the 16-bit call-site argument;
 *     - the comment list of src/common/sampling.h names spec 041 as the owner of each constant and of the reserved 0xFF34 to 0xFF3F.
 *   LightService_SubpathKeys (labels light_service, common): lightKeys.h's three keyed helpers are pure functions of their identities.
 *     - the subpath root is mix(0x11A5, frame, seed, index), a SampleKey with full == path and pixelSampleIndex -1, and changes with the
 *       frame, the seed and the index;
 *     - the selection draw of a subpath does not depend on the light, the position and direction draws do, and each equals the
 *       sub-stream the contract names;
 *     - selectDraw and lightDraw equal the sub-streams of the contract's table for a camera point and for a cell point; the same inputs twice
 *       give the same bits; a different sample index, sample count or depth gives a different number.
 *
 * Decision recorded for the implementation (the contract's table and its prose differ: the table keys the selection with the depth, the
 * helper list names no depth): selectDraw takes the depth too, and every helper takes the sampling backend first ("the backend is
 * samplingConfig().backend"). T028/T033 fix the spelling and update the contract file if it differs.
 *
 * Red on the starting tree: does not build (no kLight*Site constant, no lightKeys.h).
 */
#include <cstdint>
#include <cstring>
#include <set>
#include <string>

#include "common/sampling.h"
#include "lightHarness.h"
#include "lightKeys.h"

namespace sp = openrender::sampling;
namespace lk = openrender::shading::lightkeys;

namespace {

    static_assert(sp::kLightSelectSite == 0xFF30, "the 1D light selection of a direct query");
    static_assert(sp::kLightDirectSite == 0xFF31, "the position or direction on the chosen light");
    static_assert(sp::kLightVisibilitySite == 0xFF32, "the probe ray of an exact visibility query");
    static_assert(sp::kLightSubpathSite == 0xFF33, "a light-subpath start");

    // photon.cpp's sites, file-local there, named here by value (as AreaLight_SamplingSites does)
    constexpr uint32_t kPhotonEmitSite = 0xFF11;
    constexpr uint32_t kPhotonTraceSite = 0xFF12;

    uint32_t bits(float f) {
        uint32_t x;
        std::memcpy(&x, &f, 4);
        return x;
    }

    void sites() {
        const uint32_t ours[] = {sp::kLightSelectSite, sp::kLightDirectSite, sp::kLightVisibilitySite, sp::kLightSubpathSite};
        const uint32_t others[] = {kPhotonEmitSite, kPhotonTraceSite, sp::kAreaLightSampleSite, sp::kAreaLightShadowSite, sp::kAreaLightPhotonSite};

        std::set<uint32_t> all(std::begin(ours), std::end(ours));
        all.insert(std::begin(others), std::end(others));
        LT_CHECK_INT(all.size(), sizeof(ours) / sizeof(ours[0]) + sizeof(others) / sizeof(others[0])); // every listed site is unique

        for (uint32_t s : ours) {
            LT_CHECK(s >= 0xFF30 && s <= 0xFF3F); // spec 041's block
            LT_CHECK(s >= 0xFF00 && s <= 0xFFFF); // above any compiler ordinal, inside the uint16_t call-site argument
            LT_CHECK(s < 0xFF20 || s > 0xFF2F);   // outside 057's reserved range
            LT_CHECK(s != kPhotonEmitSite && s != kPhotonTraceSite);
        }
        for (uint32_t s : {kPhotonEmitSite, kPhotonTraceSite, (uint32_t)sp::kAreaLightSampleSite, (uint32_t)sp::kAreaLightShadowSite, (uint32_t)sp::kAreaLightPhotonSite})
            LT_CHECK(s < 0xFF30 || s > 0xFF3F); // and none of the others lies in 041's block

        // the comment list of sampling.h: every site and the reserved range name spec 041 as their owner
        const std::string text = lighttest::readSourceFile("src/common/sampling.h");
        LT_CHECK(!text.empty());
        auto lineWith = [&text](const std::string &needle) {
            const size_t at = text.find(needle);
            if (at == std::string::npos)
                return std::string();
            const size_t end = text.find('\n', at);
            return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
        };
        for (const char *name : {"0xFF30  kLightSelectSite", "0xFF31  kLightDirectSite", "0xFF32  kLightVisibilitySite", "0xFF33  kLightSubpathSite"}) {
            const std::string line = lineWith(name);
            if (line.find("spec 041") == std::string::npos)
                lighttest::fail(__FILE__, __LINE__, std::string("the sampling.h comment list has no line naming spec 041 for: ") + name);
        }
        const std::string reserved = lineWith("0xFF34-0xFF3F");
        if (reserved.find("reserved") == std::string::npos || reserved.find("spec 041") == std::string::npos)
            lighttest::fail(__FILE__, __LINE__, "the sampling.h comment list does not say that 0xFF34-0xFF3F is reserved for spec 041");
        // 057's block is still named as it was
        LT_CHECK(text.find("0xFF23-0xFF2F  reserved for spec 057") != std::string::npos);
    }

    sp::SampleKey cameraPoint(int px, int py, uint32_t sampleIndex, uint32_t frame, uint32_t seed) { return sp::cameraKey(sp::SampleId{px, py, sampleIndex, frame, seed}); }
    sp::SampleKey cellPoint(uint64_t id, float u, float v) { return sp::cellKey(id, u, v, 0, 1, 7); }

    void subpathKeys() {
        constexpr uint64_t kSalt = 0x11A5;
        const sp::Backend backends[] = {sp::Backend::Sobol, sp::Backend::PMJ02, sp::Backend::Independent};

        // the root: mix(0x11A5, frame, seed, index); full == path; no pixel sample
        LT_CHECK_INT(lk::kSubpathSalt, kSalt);
        const sp::SampleKey root = lk::subpathRoot(3, 11, 42);
        LT_CHECK(root.full == sp::detail::mix(kSalt, 3, 11, 42));
        LT_CHECK(root.path == root.full);
        LT_CHECK_INT(root.pixelSampleIndex, -1);
        // it changes with the frame, the seed and the index, and with nothing else
        const sp::SampleKey other[] = {lk::subpathRoot(4, 11, 42), lk::subpathRoot(3, 12, 42), lk::subpathRoot(3, 11, 43)};
        for (const sp::SampleKey &k : other)
            LT_CHECK(k.full != root.full);
        LT_CHECK(other[0].full != other[1].full && other[1].full != other[2].full && other[0].full != other[2].full);
        LT_CHECK(lk::subpathRoot(3, 11, 42).full == root.full); // pure
        // the camera and cell families (0xCA3E4A, 0xCE11) never produce it: the salt keeps the roots apart
        LT_CHECK(root.full != cameraPoint(3, 11, 42, 3, 11).full && root.full != cellPoint(42, 0.5f, 0.5f).full);

        const uint64_t lightA = 0x1234567890ABCDEFull, lightB = 0x0FEDCBA987654321ull;
        for (sp::Backend b : backends) {
            const lk::SubpathDraws a = lk::subpathDraws(b, 3, 11, 42, lightA);
            const lk::SubpathDraws a2 = lk::subpathDraws(b, 3, 11, 42, lightA);
            const lk::SubpathDraws c = lk::subpathDraws(b, 3, 11, 42, lightB);
            LT_CHECK(a.root.full == root.full && a.root.pixelSampleIndex == -1);

            // the draws are the sub-streams of the contract, by name
            const sp::SubstreamKey selectKey = sp::substream(root, 0, sp::kLightSubpathSite, 0, 0, 1);
            const sp::SubstreamKey placeKey = sp::substream(root, lightA, sp::kLightSubpathSite, 1, 0, 1);
            LT_CHECK_BITS(a.select, sp::get1D(b, selectKey, 0, 0));
            LT_CHECK_BITS(a.position.u, sp::get2D(b, placeKey, 0, 0).u);
            LT_CHECK_BITS(a.position.v, sp::get2D(b, placeKey, 0, 0).v);
            LT_CHECK_BITS(a.direction.u, sp::get2D(b, placeKey, 1, 0).u);
            LT_CHECK_BITS(a.direction.v, sp::get2D(b, placeKey, 1, 0).v);

            // pure: the same inputs twice give the same bits
            LT_CHECK(bits(a.select) == bits(a2.select) && bits(a.position.u) == bits(a2.position.u) && bits(a.position.v) == bits(a2.position.v) &&
                     bits(a.direction.u) == bits(a2.direction.u) && bits(a.direction.v) == bits(a2.direction.v));
            // the selection has no light in its key; the position and direction have
            LT_CHECK_BITS(a.select, c.select);
            LT_CHECK(bits(a.position.u) != bits(c.position.u) || bits(a.position.v) != bits(c.position.v));
            LT_CHECK(bits(a.direction.u) != bits(c.direction.u) || bits(a.direction.v) != bits(c.direction.v));
            // and the subpath index, the frame and the seed change every draw
            const lk::SubpathDraws byIndex = lk::subpathDraws(b, 3, 11, 43, lightA), byFrame = lk::subpathDraws(b, 4, 11, 42, lightA), bySeed = lk::subpathDraws(b, 3, 12, 42, lightA);
            for (const lk::SubpathDraws *d : {&byIndex, &byFrame, &bySeed}) {
                LT_CHECK(bits(d->select) != bits(a.select));
                LT_CHECK(bits(d->position.u) != bits(a.position.u));
            }
        }
        // lightKey32 folds a 64-bit key as the probe-ray key of the contract does
        LT_CHECK_INT(lk::lightKey32(0x1234567890ABCDEFull), (uint32_t)(0x1234567890ABCDEFull ^ (0x1234567890ABCDEFull >> 32)));
        LT_CHECK_INT(lk::lightKey32(0), 0);
    }

    void pointDraws() {
        const sp::Backend backends[] = {sp::Backend::Sobol, sp::Backend::PMJ02, sp::Backend::Independent};
        const sp::SampleKey points[] = {cameraPoint(5, 9, 3, 1, 7), cellPoint(0xABCDEF, 0.25f, 0.75f)}; // a pixel-sample point and a cell point
        const uint64_t lightA = 0xA11CE5ull, lightB = 0xB0B5ull;
        for (sp::Backend b : backends)
            for (int pi = 0; pi < 2; ++pi) {
                const sp::SampleKey &p = points[pi];
                const sp::SampleKey &otherPoint = points[1 - pi];
                const uint32_t n = 16, j = 5;
                const uint16_t depth = 2;
                // selection: keyed by the point, the sample count and the depth, with no light
                const sp::SubstreamKey sel = sp::substream(p, 0, sp::kLightSelectSite, 0, depth, n);
                LT_CHECK_BITS(lk::selectDraw(b, p, j, n, depth), sp::drawAt1D(b, sel, 0, j));
                // position or direction on the light: the light is in the key
                const sp::SubstreamKey dir = sp::substream(p, lightA, sp::kLightDirectSite, 0, depth, n);
                const sp::Sample2D want = sp::drawAt2D(b, dir, 0, j);
                const sp::Sample2D got = lk::lightDraw(b, p, lightA, j, n, depth);
                LT_CHECK_BITS(got.u, want.u);
                LT_CHECK_BITS(got.v, want.v);
                const sp::Sample2D otherLight = lk::lightDraw(b, p, lightB, j, n, depth);
                LT_CHECK(bits(otherLight.u) != bits(got.u) || bits(otherLight.v) != bits(got.v));

                // pure
                LT_CHECK_BITS(lk::selectDraw(b, p, j, n, depth), lk::selectDraw(b, p, j, n, depth));
                LT_CHECK_BITS(lk::lightDraw(b, p, lightA, j, n, depth).u, got.u);
                // another sample index, another depth, another point: another number
                LT_CHECK(bits(lk::selectDraw(b, p, j + 1, n, depth)) != bits(lk::selectDraw(b, p, j, n, depth)));
                LT_CHECK(bits(lk::selectDraw(b, p, j, n, depth + 1)) != bits(lk::selectDraw(b, p, j, n, depth)));
                LT_CHECK(bits(lk::selectDraw(b, otherPoint, j, n, depth)) != bits(lk::selectDraw(b, p, j, n, depth)));
            }
    }

} // namespace

int main(int argc, char **argv) {
    const lighttest::CommandLine cl = lighttest::parseCommandLine(argc, argv);
    if (cl.section == "Sites")
        sites();
    else if (cl.section == "SubpathKeys") {
        subpathKeys();
        pointDraws();
    }
    else {
        std::printf("usage: test_light_sites <Sites|SubpathKeys>\n");
        return 2;
    }
    return LT_RESULT(("LightService_" + (cl.section == "Sites" ? std::string("SamplingSites") : cl.section)).c_str());
}
