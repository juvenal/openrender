/*
 * Spec 041, Phase 4 (coordinator addition to T043), LightKind_Params (labels light_service, shading): light-abi.md rule 5, for the six analytic kinds (point, spot,
 * distant, rect, sphere, environment): create() returns a null instance and reports exactly one diagnostic for
 *   - an UNKNOWN parameter                                   (CODE_BADTOKEN, the message names the kind and the parameter);
 *   - a WRONG TYPE (a colour where a float is expected, ...)  (CODE_RANGE);
 *   - a WRONG COUNT (the record's count is not the type's)    (CODE_RANGE);
 *   - an OUT-OF-RANGE value                                   (CODE_RANGE): any value that is NaN or infinite, in every kind; and where a kind has a range of its own: a sphere's
 *     radius below 0 (0 is allowed: it answers NO_SAMPLE), a spot's coneangle below 0 or above pi, conedeltaangle below 0, beamdistribution below 0.
 * A valid list (every parameter, and none) creates an instance and reports nothing, and destroy(nullptr) is safe for every kind (rule 5). Angles are in radians.
 *
 * Mutation (recorded in validation.md): the type check of checkParams skipped makes the wrong-type cases fail; the range checks removed make the out-of-range cases fail.
 */
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>

#include "kindTestSupport.h"

using namespace lighttest;
using namespace lighttest::kind;

namespace {

    const float kInf = std::numeric_limits<float>::infinity(), kNan = std::numeric_limits<float>::quiet_NaN();
    constexpr float kPiF = 3.14159265f;

    // the full valid list of each kind
    void validList(const std::string &kind, Params &p) {
        p.f("intensity", 2.0f).color("lightcolor", 1.0f, 0.5f, 0.25f);
        if (kind == "point") {
            p.point("from", 1, 2, 3);
        }
        else if (kind == "spot") {
            p.point("from", 1, 2, 3).point("to", 1, 2, 4).f("coneangle", 0.5f).f("conedeltaangle", 0.1f).f("beamdistribution", 2.0f);
        }
        else if (kind == "distant") {
            p.point("from", 1, 2, 3).point("to", 4, 6, 3);
        }
        else if (kind == "rect") {
            p.point("P0", 0, 0, 0).vector("edge1", 1, 0, 0).vector("edge2", 0, 1, 0).f("twosided", 0.0f);
        }
        else if (kind == "sphere") {
            p.point("center", 0, 0, 5).f("radius", 1.0f);
        }
    }

    // `build` adds the single offending parameter to an otherwise empty list
    struct Case {
            const char *what;
            std::function<void(Params &)> build;
            int expectedCode;
            const char *mustName; // a word the message contains besides the kind's name ("" for none)
    };

    // create() with the case's list: null, exactly one diagnostic with the code, naming the kind
    void expectRefusal(const char *kind, const Case &c) {
        Params p;
        c.build(p);
        CaptureSink sink;
        const OrLightKindTable *table = openrender::shading::findLightKind(kind);
        LT_CHECK(table != nullptr);
        if (table == nullptr)
            return;
        OrLightInstance *made = table->create(p.size(), p.data());
        const std::string label = std::string(kind) + " / " + c.what;
        if (made != nullptr) {
            lighttest::fail(__FILE__, __LINE__, label + ": create returned an instance");
            table->destroy(made);
        }
        if (sink.total() != 1)
            lighttest::fail(__FILE__, __LINE__, label + ": " + std::to_string(sink.total()) + " diagnostics, expected exactly 1");
        else {
            const CaptureSink::Record r = sink.first();
            LT_CHECK_INT(r.code, c.expectedCode);
            if (r.message.find(kind) == std::string::npos)
                lighttest::fail(__FILE__, __LINE__, label + ": the message does not name the kind: " + r.message);
            if (c.mustName[0] != '\0' && r.message.find(c.mustName) == std::string::npos)
                lighttest::fail(__FILE__, __LINE__, label + ": the message does not name " + c.mustName + ": " + r.message);
        }
    }

    void common() {
        for (const char *kind : {"point", "spot", "distant", "rect", "sphere", "environment"}) {
            const OrLightKindTable *table = openrender::shading::findLightKind(kind);
            LT_CHECK(table != nullptr);
            if (table == nullptr)
                continue;
            // valid: none and all parameters create an instance and report nothing
            {
                CaptureSink sink;
                OrLightInstance *none = table->create(0, nullptr);
                LT_CHECK(none != nullptr);
                Params all;
                validList(kind, all);
                OrLightInstance *full = table->create(all.size(), all.data());
                LT_CHECK(full != nullptr);
                LT_CHECK_INT(sink.total(), 0);
                table->destroy(none);
                table->destroy(full);
            }
            table->destroy(nullptr); // rule 5: destroy takes null

            const std::vector<Case> cases = {
                {"unknown parameter", [](Params &p) { p.f("lt_bogus", 1.0f); }, CODE_BADTOKEN, "lt_bogus"},
                {"wrong type: intensity as a colour", [](Params &p) { p.color("intensity", 1, 1, 1); }, CODE_RANGE, "intensity"},
                {"wrong type: lightcolor as a float", [](Params &p) { p.f("lightcolor", 1.0f); }, CODE_RANGE, "lightcolor"},
                {"wrong count: intensity with 2 values", [](Params &p) { p.raw("intensity", OR_LIGHT_PARAM_FLOAT, 2, {1.0f, 2.0f}); }, CODE_RANGE, "intensity"},
                {"wrong count: lightcolor with 2 values", [](Params &p) { p.raw("lightcolor", OR_LIGHT_PARAM_COLOR, 2, {1.0f, 2.0f, 3.0f}); }, CODE_RANGE, "lightcolor"},
                {"NaN intensity", [](Params &p) { p.f("intensity", kNan); }, CODE_RANGE, "intensity"},
                {"infinite intensity", [](Params &p) { p.f("intensity", kInf); }, CODE_RANGE, "intensity"},
                {"NaN in lightcolor", [](Params &p) { p.color("lightcolor", 1.0f, kNan, 1.0f); }, CODE_RANGE, "lightcolor"},
            };
            for (const Case &c : cases)
                expectRefusal(kind, c);
        }
    }

    // the parameters that only some kinds have
    void perKind() {
        const struct {
                const char *kind;
                Case c;
        } cases[] = {
            {"point", {"wrong type: from as a float", [](Params &p) { p.f("from", 1.0f); }, CODE_RANGE, "from"}},
            {"point", {"NaN from", [](Params &p) { p.point("from", 0, kNan, 0); }, CODE_RANGE, "from"}},
            {"spot", {"wrong count: to with 2 values", [](Params &p) { p.raw("to", OR_LIGHT_PARAM_POINT, 2, {0.0f, 0.0f, 1.0f}); }, CODE_RANGE, "to"}},
            {"spot", {"negative coneangle", [](Params &p) { p.f("coneangle", -0.1f); }, CODE_RANGE, "coneangle"}},
            {"spot", {"coneangle above pi", [](Params &p) { p.f("coneangle", 3.5f); }, CODE_RANGE, "coneangle"}},
            {"spot", {"infinite coneangle", [](Params &p) { p.f("coneangle", kInf); }, CODE_RANGE, "coneangle"}},
            {"spot", {"negative conedeltaangle", [](Params &p) { p.f("conedeltaangle", -0.1f); }, CODE_RANGE, "conedeltaangle"}},
            {"spot", {"negative beamdistribution", [](Params &p) { p.f("beamdistribution", -1.0f); }, CODE_RANGE, "beamdistribution"}},
            {"spot", {"NaN beamdistribution", [](Params &p) { p.f("beamdistribution", kNan); }, CODE_RANGE, "beamdistribution"}},
            {"distant", {"NaN to", [](Params &p) { p.point("to", kNan, 0, 0); }, CODE_RANGE, "to"}},
            {"distant", {"wrong type: to as a vector", [](Params &p) { p.vector("to", 0, 0, 1); }, CODE_RANGE, "to"}},
            {"rect", {"wrong type: edge1 as a point", [](Params &p) { p.point("edge1", 1, 0, 0); }, CODE_RANGE, "edge1"}},
            {"rect", {"NaN P0", [](Params &p) { p.point("P0", kNan, 0, 0); }, CODE_RANGE, "P0"}},
            {"rect", {"infinite edge2", [](Params &p) { p.vector("edge2", 0, kInf, 0); }, CODE_RANGE, "edge2"}},
            {"rect", {"wrong count: twosided with 2 values", [](Params &p) { p.raw("twosided", OR_LIGHT_PARAM_FLOAT, 2, {0.0f, 1.0f}); }, CODE_RANGE, "twosided"}},
            {"sphere", {"negative radius", [](Params &p) { p.f("radius", -1.0f); }, CODE_RANGE, "radius"}},
            {"sphere", {"NaN radius", [](Params &p) { p.f("radius", kNan); }, CODE_RANGE, "radius"}},
            {"sphere", {"infinite center", [](Params &p) { p.point("center", kInf, 0, 0); }, CODE_RANGE, "center"}},
            {"sphere", {"wrong type: radius as a point", [](Params &p) { p.point("radius", 1, 1, 1); }, CODE_RANGE, "radius"}},
        };
        for (const auto &e : cases)
            expectRefusal(e.kind, e.c);
        // the boundary values are NOT refused: radius 0, coneangle 0 and pi, conedeltaangle 0, beamdistribution 0 (the light answers NO_SAMPLE where it cannot light)
        CaptureSink sink;
        for (const auto &kv : std::vector<std::pair<const char *, std::function<void(Params &)>>>{{"sphere", [](Params &p) { p.f("radius", 0.0f); }},
                                                                                                  {"spot", [](Params &p) { p.f("coneangle", 0.0f); }},
                                                                                                  {"spot", [](Params &p) { p.f("coneangle", kPiF); }},
                                                                                                  {"spot", [](Params &p) { p.f("conedeltaangle", 0.0f); }},
                                                                                                  {"spot", [](Params &p) { p.f("beamdistribution", 0.0f); }}}) {
            Params p;
            kv.second(p);
            Kind k(kv.first, p);
            LT_CHECK(k.ok());
        }
        LT_CHECK_INT(sink.total(), 0);
    }

} // namespace

int main() {
    common();
    perKind();
    return LT_RESULT("LightKind_Params");
}
