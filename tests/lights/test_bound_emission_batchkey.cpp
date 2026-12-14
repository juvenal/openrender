/*
 * Spec 041, Phase 11 opening, LightBound_EmissionBatchKey (labels light_service, shading): a sample's emission answer depends on its key, its four draws and its time alone (classic-adapter.md
 * "Emission"). A light shader's UNIFORM draw is the one draw a point does not own: it comes from the invocation's batch key (`ss->batchKey`, drawSubstream's `vertex < 0` branch). If the batch key of an
 * emission run were made from the chunk (its first key, its offset), a uniform draw would depend on which chunk a sample falls in and on its chunk-mates. DECISION: the batch key of an emission run is
 * a function of the light alone (and a constant tag), so a uniform draw is the same for every sample, in any chunk, alone or in a batch.
 *
 * It is pinned by a source scan, not by a shader: the RSL compiler refuses to assign `random()` or `urandom()` to a `uniform` variable ("Can not assign to uniform variable"; measured with oshader on
 * `uniform float r = urandom();` and `= random();`), so no light shader can reach the batch key through `random()` today, and the observable it would give has no program to be seen through. The scan
 * reads src/libshader/shading/shading.cpp, finds the one `ss->batchKey = ...` assignment inside serviceEmitBoundLight, and fails when it names the samples' keys or the chunk's offset (`keys`, `first`,
 * `chunk`) or does not name the light (`shaderKey`). The varying draws (`random()` into a float) are pinned where they are observable, by LightBound_EmissionOutsideShading (lt_random_bound: a sample
 * alone against in the batch, bit for bit). The scan has a fixture run (`fixture` argument, a copy of the function with the old assignment) that must fail, so a scan that reads nothing cannot pass.
 *
 * Red on the tree of Phase 10: the assignment is mix(keys[first], shaderKey, tag, first).
 */
#include <cstdio>
#include <string>

#include "lightHarness.h"

using namespace lighttest;

namespace {

    // the text of the batchKey assignment inside the function that starts at `marker`, or "" when it is not found exactly once
    std::string batchKeyAssignment(const std::string &text, const std::string &marker) {
        const size_t f = text.find(marker);
        if (f == std::string::npos)
            return "";
        const size_t end = text.find("\n}\n", f);
        const std::string body = text.substr(f, end == std::string::npos ? std::string::npos : end - f);
        const std::string needle = "ss->batchKey =";
        const size_t a = body.find(needle);
        if (a == std::string::npos || body.find(needle, a + 1) != std::string::npos)
            return "";
        return body.substr(a, body.find(';', a) - a);
    }

    bool grouping(const std::string &assignment) {
        return assignment.find("keys") != std::string::npos || assignment.find("first") != std::string::npos || assignment.find("chunk") != std::string::npos;
    }

} // namespace

int main(int argc, char **argv) {
    const bool fixture = argc > 1 && std::string(argv[1]) == "fixture";
    const std::string marker = "bool CShadingContext::serviceEmitBoundLight(";
    std::string text = readSourceFile("src/libshader/shading/shading.cpp");
    LT_CHECK(!text.empty());
    if (fixture) // the function as it was before the decision: the scan must see it
        text = marker + "...) {\n    ss->batchKey = mix(keys[first], shaderKey, 0xE0155103ull, (uint64_t)first);\n}\n";
    const std::string a = batchKeyAssignment(text, marker);
    std::printf("  the batch key of an emission run: [%s]\n", a.c_str());
    LT_CHECK(!a.empty());                                // found, exactly once
    LT_CHECK(a.find("shaderKey") != std::string::npos);  // the light
    LT_CHECK(!grouping(a));                              // nothing that varies by grouping
    return LT_RESULT(fixture ? "LightBound_EmissionBatchKey_Fixture" : "LightBound_EmissionBatchKey");
}
