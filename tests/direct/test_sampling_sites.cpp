/*
 * Spec 042, Phase 1 (T022): the call sites of data-model.md section 11 and research R11 (FR-036).
 *
 *   Direct_SamplingSites (labels direct, common), modelled on LightService_SamplingSites:
 *     - the four values 0xFF50 to 0xFF53 (kDirectBsdfSite, kDirectCornerSite, kDirectMisProbeSite, kDirectLayerSite);
 *     - no overlap with 0xFF11 and 0xFF12 (photon.cpp's file-local sites), 057's range 0xFF20 to 0xFF2F, spec 041's block 0xFF30 to 0xFF3F, nor
 *       the block 0xFF40 to 0xFF4F reserved for spec 062 (#324); all in spec 042's block 0xFF50 to 0xFF5F, above 0xFF00 and inside the
 *       16-bit call-site argument; every listed site unique;
 *     - the comment list of src/common/sampling.h names spec 042 as the owner of each constant and of 0xFF50 to 0xFF5F (0xFF54 to 0xFF5F reserved
 *       for 042) and spec 062 (#324) as the owner of 0xFF40 to 0xFF4F.
 *
 * Red on the starting tree: does not build (no kDirect*Site constant).
 */
#include <cstdint>
#include <set>
#include <string>

#include "common/sampling.h"
#include "directHarness.h"

namespace sp = openrender::sampling;

namespace {

    static_assert(sp::kDirectBsdfSite == 0xFF50, "the BSDF strategy's lobe and direction");
    static_assert(sp::kDirectCornerSite == 0xFF51, "the corner choice of a blended closure tree");
    static_assert(sp::kDirectMisProbeSite == 0xFF52, "the probe ray of the BSDF strategy");
    static_assert(sp::kDirectLayerSite == 0xFF53, "the key of a transparent layer of a visibility sample");

    // photon.cpp's sites, file-local there, named here by value (as LightService_SamplingSites does)
    constexpr uint32_t kPhotonEmitSite = 0xFF11;
    constexpr uint32_t kPhotonTraceSite = 0xFF12;

    void sites() {
        const uint32_t ours[] = {sp::kDirectBsdfSite, sp::kDirectCornerSite, sp::kDirectMisProbeSite, sp::kDirectLayerSite};
        const uint32_t others[] = {kPhotonEmitSite, kPhotonTraceSite, sp::kAreaLightSampleSite, sp::kAreaLightShadowSite, sp::kAreaLightPhotonSite,
                                   sp::kLightSelectSite, sp::kLightDirectSite, sp::kLightVisibilitySite, sp::kLightSubpathSite};

        std::set<uint32_t> all(std::begin(ours), std::end(ours));
        all.insert(std::begin(others), std::end(others));
        DR_CHECK_INT(all.size(), sizeof(ours) / sizeof(ours[0]) + sizeof(others) / sizeof(others[0])); // every listed site is unique

        for (uint32_t s : ours) {
            DR_CHECK(s >= 0xFF50 && s <= 0xFF5F); // spec 042's block
            DR_CHECK(s >= 0xFF00 && s <= 0xFFFF); // above any compiler ordinal, inside the uint16_t call-site argument
            DR_CHECK(s < 0xFF40 || s > 0xFF4F);   // outside spec 062's reserved block
            DR_CHECK(s < 0xFF20 || s > 0xFF3F);   // outside 057's and 041's ranges
            DR_CHECK(s != kPhotonEmitSite && s != kPhotonTraceSite);
        }
        for (uint32_t s : others)
            DR_CHECK(s < 0xFF40 || s > 0xFF5F); // and none of the others lies in 042's or 062's block

        // the comment list of sampling.h: every site and the reserved ranges name their owner
        const std::string text = directtest::readSourceFile("src/common/sampling.h");
        DR_CHECK(!text.empty());
        auto lineWith = [&text](const std::string &needle) {
            const size_t at = text.find(needle);
            if (at == std::string::npos)
                return std::string();
            const size_t end = text.find('\n', at);
            return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
        };
        for (const char *name : {"0xFF50  kDirectBsdfSite", "0xFF51  kDirectCornerSite", "0xFF52  kDirectMisProbeSite", "0xFF53  kDirectLayerSite"}) {
            const std::string line = lineWith(name);
            if (line.find("spec 042") == std::string::npos)
                directtest::fail(__FILE__, __LINE__, std::string("the sampling.h comment list has no line naming spec 042 for: ") + name);
        }
        const std::string reserved042 = lineWith("0xFF54-0xFF5F");
        if (reserved042.find("reserved") == std::string::npos || reserved042.find("spec 042") == std::string::npos)
            directtest::fail(__FILE__, __LINE__, "the sampling.h comment list does not say that 0xFF54-0xFF5F is reserved for spec 042");
        const std::string reserved062 = lineWith("0xFF40-0xFF4F");
        if (reserved062.find("reserved") == std::string::npos || reserved062.find("spec 062") == std::string::npos || reserved062.find("#324") == std::string::npos)
            directtest::fail(__FILE__, __LINE__, "the sampling.h comment list does not say that 0xFF40-0xFF4F is reserved for spec 062 (#324)");
        // the earlier owners are still named as they were
        DR_CHECK(text.find("0xFF23-0xFF2F  reserved for spec 057") != std::string::npos);
        DR_CHECK(text.find("0xFF34-0xFF3F  reserved for spec 041") != std::string::npos);
    }

} // namespace

int main() {
    sites();
    return DR_RESULT("Direct_SamplingSites");
}
