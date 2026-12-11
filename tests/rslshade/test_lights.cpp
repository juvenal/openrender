// Spec 052 (libRSLShade) Phase 9, lights and scenes (US4; FR-020 to FR-023; SC-002, SC-012; tasks T126 and T127). One program, one mode per ctest entry.
// A scene is built through the public API (orRslsSceneCreate, orRslsSceneAddLight) and evaluated with a surface; the engine oracle
// (tests/rslshade/oracle/engine_oracle.cpp: the engine alone, the lights bound as the renderer binds them) is given the same lights in the same order and
// the two must agree bit for bit, in both formats and mixed (a `.rslo` light under a `.slo` surface and the reverse). A light alone is run through the
// probe surface (src/libshader/shade/probe/rsls_lightprobe.sl): the oracle reads the probe's output parameters, the library returns L, Cl and Ol.
//
//   order        Shade_Lights_Order: several lights, in the order added, with the Ol of each, equal the engine's illuminance; the order matters (A, B, C
//                differs from C, B, A) and each equals the oracle
//   mixed        Shade_Lights_MixedFormats: lights `.rslo` and a `.slo` surface, and the reverse
//   category     Shade_Lights_Category: a light's __category set after its other parameters reaches createCategories() again (gotcha 40, #199) and an
//                illuminance(category, ...) honours it
//   flags        Shade_Lights_NonDiffuseSpecular: a light's __nondiffuse and __nonspecular scale diffuse() and specular()
//   ambient      Shade_Lights_Ambient: an ambient light (no illuminate block) through ambient()
//   none         Shade_NoLights: no scene, an empty scene and a cleared one: the illuminance body does not run
//   alone        Shade_LightAlone: one light through the probe: L, Cl, Ol equal the oracle's probe run; the per-kind rule for an ambient light
//   errors       Shade_Scene_Refusals: a light of another session, a surface instance as a light, a light with a surface, a scene of another session, a
//                null light: OR_STATUS_BAD_ARGUMENT; a bound area light is not offered (OR_RSLS_FEATURE_AREALIGHTS)
//   concurrent   Shade_Scene_ConcurrentLight: one light in a scene used by two evaluations at once
//   release      Shade_Scene_ReleaseWhileHeld: a light released while a scene still holds it; the scene keeps it
//   lightsource  Shade_Lights_Lightsource: lightsource() reads a parameter of the light the loop is on (getMessage's light source)
//   shadow       Shade_Lights_ShadowNoTracer: a traced shadow() in a light shader and in a surface inside illuminance, with no tracer: equal the oracle
//   transform    Shade_Lights_Transform: a light bound with a transform (a translation, and a rotation and scale) equals the engine bound with the same one and not
//                the identity's, in a scene and alone
//   twoblocks    Shade_LightAlone_TwoBlocks: a light with two illuminate blocks alone: L, Cl and Ol are the first block's, equal to the oracle's
//   inuse        Shade_Scene_ChangeWhileInUse: setting a value or the transform of a light while an evaluation uses it is BAD_ARGUMENT; after it, it works
//   flip         Shade_Phase9_NoUnsupported: an evaluation with a light, a scene and named outputs is never OR_STATUS_UNSUPPORTED (Phase 7 refused all three)
//   parity       Shade_EngineParity_Lights (T127): every shipped light shader but arealight x {.rslo, .slo} x {grid, point set} x {defaults, one non-default
//                set}: L, Cl, Ol equal the oracle's, bit for bit; the count per format is reported
//
// Usage: rslshade_test_lights <mode> --probes=<dir> --shipped=<dir> --oracle-exe=<engine_oracle> --work=<dir>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <thread>

#include "oracle_run.h"
#include "probe_support.h"

using namespace rslsprobe;
using namespace rslshost;

namespace {

    std::string g_probes, g_shipped, g_oracle, g_work;

    // A light as a test describes it: the shader (found in the probe directory, else the shipped one), its format and what it sets, in this order
    struct SLight {
            std::string shader;
            uint8_t format = 1;
            std::vector<std::pair<std::string, std::vector<float>>> floats;
            std::vector<std::pair<std::string, std::string>> strings; // set after the floats (a __category: gotcha 40)
            std::vector<float> xform;                                 // 16 floats: the light's "shader" space at bind (OrRslsBindOptions.from); empty = identity
    };

    SLight light(const std::string &shader, uint8_t format) {
        SLight l;
        l.shader = shader;
        l.format = format;
        return l;
    }
    SLight &withFloats(SLight &l, const std::string &name, std::vector<float> v) {
        l.floats.emplace_back(name, std::move(v));
        return l;
    }
    SLight &withString(SLight &l, const std::string &name, const std::string &v) {
        l.strings.emplace_back(name, v);
        return l;
    }

    // A float as text that reads back to the same bits (std::to_string keeps six decimals: a rotation's entries would lose their low bits)
    std::string exactFloat(float v) {
        char text[32];
        std::snprintf(text, sizeof(text), "%.9g", (double)v);
        return text;
    }

    // `shader@format,name=v1:v2:v3,name=s:text`: the oracle's own spelling
    std::string spec(const SLight &l) {
        std::string s = "--light=" + l.shader + "@" + (l.format == 2 ? "slo" : "rslo");
        for (const auto &kv : l.floats) {
            s += "," + kv.first + "=";
            for (size_t i = 0; i < kv.second.size(); ++i)
                s += (i == 0 ? "" : ":") + exactFloat(kv.second[i]);
        }
        for (const auto &kv : l.strings)
            s += "," + kv.first + "=s:" + kv.second;
        if (l.xform.size() == 16) {
            s += ",xform=";
            for (size_t i = 0; i < 16; ++i)
                s += (i == 0 ? "" : ":") + exactFloat(l.xform[i]);
        }
        return s;
    }

    std::string shaderFile(const std::string &name, uint8_t format) {
        const std::string ext = format == 2 ? "slo" : "rslo";
        std::string f = findShaderFile(g_probes + ":" + g_shipped, name, ext);
        return f;
    }

    std::string dirs() {
        return g_probes + ":" + g_shipped;
    }

    // A light instance of the session with the test's values applied (the floats first, then the strings, as a RIB statement's list is applied and the
    // categories made after it)
    struct SHeld {
            OrRslsShader *shader = nullptr;
            OrRslsInstance *instance = nullptr;
            SHeld() = default;
            SHeld(const SHeld &) = delete;
            SHeld &operator=(const SHeld &) = delete;
            SHeld(SHeld &&o) noexcept : shader(o.shader), instance(o.instance) {
                o.shader = nullptr;
                o.instance = nullptr;
            }
            ~SHeld() {
                orRslsInstanceRelease(instance);
                orRslsShaderRelease(shader);
            }
    };

    SHeld makeLight(OrRslsSession *session, const SLight &l) {
        SHeld h;
        const std::string file = shaderFile(l.shader, l.format);
        EXPECT_MSG(!file.empty(), l.shader << " is not compiled");
        if (file.empty())
            return h;
        h.shader = loadFile(session, file, formatOf(l.format));
        EXPECT_MSG(h.shader != nullptr, l.shader << " does not load");
        if (h.shader == nullptr)
            return h;
        OrRslsResult *r = nullptr;
        OrRslsBindOptions bind;
        std::memset(&bind, 0, sizeof(bind));
        bind.structSize = sizeof(bind);
        if (l.xform.size() == 16)
            std::memcpy(bind.from, l.xform.data(), sizeof(bind.from));
        const OrStatus st = orRslsInstanceCreate(h.shader, OR_RSLS_ROLE_LIGHT, l.xform.size() == 16 ? &bind : nullptr, &h.instance, &r);
        EXPECT_MSG(st == OR_STATUS_OK, l.shader << ": " << recordsText(takeRecords(r)));
        if (st != OR_STATUS_OK)
            return h;
        orRslsResultRelease(r);
        for (const auto &kv : l.floats) {
            OrRslsVarType type = OR_RSLS_VAR_FLOAT;
            for (size_t i = 0; i < orRslsShaderParameterCount(h.shader); ++i) {
                OrRslsParameter p;
                std::memset(&p, 0, sizeof(p));
                p.structSize = sizeof(p);
                if (orRslsShaderParameter(h.shader, i, &p) == OR_STATUS_OK && kv.first == p.name)
                    type = p.type;
            }
            OrRslsResult *rr = nullptr;
            const OrStatus s2 = orRslsInstanceSetFloats(h.instance, kv.first.c_str(), type, (uint32_t)kv.second.size(), 0, kv.second.data(), &rr);
            EXPECT_MSG(s2 == OR_STATUS_OK, l.shader << " " << kv.first << ": " << recordsText(takeRecords(rr)));
        }
        for (const auto &kv : l.strings)
            setString(h.instance, kv.first.c_str(), kv.second.c_str());
        return h;
    }

    struct SScene {
            OrRslsScene *scene = nullptr;
            SScene() = default;
            SScene(const SScene &) = delete;
            SScene &operator=(const SScene &) = delete;
            ~SScene() { orRslsSceneRelease(scene); }
    };

    // The scene of the lights, in the order given; the lights stay owned by `held`
    bool makeScene(OrRslsSession *session, SScene &sc, std::vector<SHeld> &held) {
        const OrStatus st = orRslsSceneCreate(session, &sc.scene);
        EXPECT_MSG(st == OR_STATUS_OK && sc.scene != nullptr, "orRslsSceneCreate gave " << (int)st);
        if (st != OR_STATUS_OK)
            return false;
        for (SHeld &h : held) {
            const OrStatus a = orRslsSceneAddLight(sc.scene, h.instance);
            EXPECT_MSG(a == OR_STATUS_OK, "orRslsSceneAddLight gave " << (int)a);
        }
        return true;
    }

    // A surface instance, its string parameter if any, evaluated over a scene: Ci then Oi
    std::vector<float> evaluateScene(OrRslsSession *session, OrRslsInstance *surface, const OrRslsScene *scene, bool grid, std::vector<rslstest::SRecord> *records = nullptr, OrStatus *status = nullptr) {
        const SBatch batch = makeBatch(grid);
        const OrRslsBatch cb = toBatch(batch);
        std::vector<float> ci(3 * batch.numPoints, -12345.0f), oi(3 * batch.numPoints, -12345.0f);
        OrRslsOutputs out;
        std::memset(&out, 0, sizeof(out));
        out.structSize = sizeof(out);
        out.Ci = ci.data();
        out.Oi = oi.data();
        OrRslsEvaluation what;
        std::memset(&what, 0, sizeof(what));
        what.structSize = sizeof(what);
        what.surface = surface;
        what.scene = scene;
        OrRslsResult *r = nullptr;
        const OrStatus st = orRslsEvaluate(session, &what, &cb, &out, &r);
        if (records != nullptr)
            *records = takeRecords(r);
        else
            orRslsResultRelease(r);
        if (status != nullptr)
            *status = st;
        else
            EXPECT_MSG(st == OR_STATUS_OK, "evaluation gave status " << (int)st);
        ci.insert(ci.end(), oi.begin(), oi.end());
        return ci;
    }

    // The engine's answer for the same surface and lights
    bool oracleSurface(const std::string &tag, const std::string &surface, uint8_t format, const std::vector<SLight> &lights, bool grid, std::vector<float> &data, const std::string &extra = "") {
        std::string args = "--shaders=" + dirs() + " --only=" + surface + " --formats=" + (format == 2 ? "slo" : "rslo") + " --shapes=" + (grid ? "grid" : "set") + " --paramsets=default";
        for (const SLight &l : lights)
            args += " \"" + spec(l) + "\"";
        args += extra;
        std::vector<rslsparity::SOracleEntry> entries;
        if (!rslsoracle::run(g_oracle, g_work, tag, args, entries))
            return false;
        const rslsparity::SOracleEntry *e = rslsoracle::find(entries, format, grid ? 1 : 2);
        if (e == nullptr)
            return false;
        data = e->data;
        return true;
    }

    SProbe surfaceProbe(OrRslsSession *session, const std::string &name, uint8_t format) {
        return SProbe(session, probePath(g_probes, name, format), formatOf(format), OR_RSLS_ROLE_SURFACE);
    }

    // One scene case: the lights (each with its format), the surface with its format; the facade over the scene against the oracle over the same lights
    bool sceneCase(const std::string &label, const std::string &surfaceName, uint8_t surfaceFormat, const std::vector<SLight> &lights, bool grid, std::vector<float> *outData = nullptr, const std::string &surfaceString = "", const std::string &surfaceStringValue = "", const std::string &oracleExtra = "") {
        std::vector<float> engine;
        std::string extra = oracleExtra;
        if (!surfaceString.empty())
            extra += " --string=" + surfaceString + "=" + surfaceStringValue;
        const bool haveOracle = oracleSurface("scene_" + std::to_string(std::hash<std::string>()(label)), surfaceName, surfaceFormat, lights, grid, engine, extra);
        EXPECT_MSG(haveOracle, label << ": the oracle gave no answer");
        OrRslsSession *session = hostSession(nullptr);
        if (session == nullptr)
            return false;
        bool same = false;
        {
            std::vector<SHeld> held;
            for (const SLight &l : lights)
                held.push_back(makeLight(session, l));
            SScene sc;
            const bool ok = makeScene(session, sc, held);
            SProbe surf = surfaceProbe(session, surfaceName, surfaceFormat);
            if (ok && surf.instance != nullptr) {
                if (!surfaceString.empty())
                    setString(surf.instance, surfaceString.c_str(), surfaceStringValue.c_str());
                const std::vector<float> got = evaluateScene(session, surf.instance, sc.scene, grid);
                same = haveOracle && sameBits(got, engine);
                EXPECT_MSG(same, label << ": the facade differs from the engine's own run over the same lights");
                if (outData != nullptr)
                    *outData = got;
            }
        }
        orRslsSessionDestroy(session);
        return same;
    }

    // ---- the lights of the tests ---------------------------------------------------------------------------------------------------------

    SLight pointA(uint8_t f) {
        SLight l = light("rsls_light_point", f);
        withFloats(l, "intensity", {2.0f});
        withFloats(l, "from", {0.0f, 0.0f, 0.5f});
        withFloats(l, "olv", {0.8f});
        return l;
    }
    SLight pointB(uint8_t f) {
        SLight l = light("rsls_light_point", f);
        withFloats(l, "intensity", {1.0f});
        withFloats(l, "lightcolor", {1.0f, 0.5f, 0.25f});
        withFloats(l, "from", {0.4f, 0.2f, 0.3f});
        withFloats(l, "olv", {0.4f});
        return l;
    }
    SLight pointC(uint8_t f) {
        SLight l = light("rsls_light_point", f);
        withFloats(l, "intensity", {0.5f});
        withFloats(l, "from", {-0.5f, 0.3f, 1.0f});
        withFloats(l, "olv", {0.2f});
        return l;
    }

    // ---- the modes -------------------------------------------------------------------------------------------------------------------

    void order() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            for (bool grid : {true, false}) {
                std::vector<float> abc, cba;
                sceneCase("order ABC" + f + (grid ? " grid" : " set"), "rsls_lit_order", fmt, {pointA(fmt), pointB(fmt), pointC(fmt)}, grid, &abc);
                sceneCase("order CBA" + f + (grid ? " grid" : " set"), "rsls_lit_order", fmt, {pointC(fmt), pointB(fmt), pointA(fmt)}, grid, &cba);
                EXPECT_MSG(!abc.empty() && !sameBits(abc, cba), "the order of the lights does not change the result: the probe proves nothing" << f);
                // one light, then two: each light adds
                std::vector<float> one;
                sceneCase("order A" + f + (grid ? " grid" : " set"), "rsls_lit_order", fmt, {pointA(fmt)}, grid, &one);
                EXPECT_MSG(!one.empty() && !sameBits(one, abc), "one light and three give the same result" << f);
            }
        }
    }

    void mixed() {
        OrRslsCapabilities caps;
        caps.structSize = sizeof(caps);
        orRslsCapabilities(&caps);
        if (!caps.hasJit)
            return;
        // a .slo surface under .rslo lights, and a .rslo surface under .slo lights
        sceneCase("slo surface, rslo lights", "rsls_lit_order", 2, {pointA(1), pointB(1)}, true);
        sceneCase("rslo surface, slo lights", "rsls_lit_order", 1, {pointA(2), pointB(2)}, true);
        // and one scene of both
        sceneCase("slo surface, rslo and slo lights", "rsls_lit_order", 2, {pointA(1), pointB(2), pointC(1)}, false);
        sceneCase("rslo surface, slo and rslo lights", "rsls_lit_order", 1, {pointA(2), pointB(1), pointC(2)}, false);
    }

    void category() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            SLight key = pointA(fmt), fill = pointB(fmt);
            withString(key, "__category", "key"); // set AFTER the other parameters: the categories are made again
            withString(fill, "__category", "fill");
            std::vector<float> forKey, forFill, forAll;
            sceneCase("category key" + f, "rsls_lit_category", fmt, {key, fill}, true, &forKey, "category", "key");
            sceneCase("category fill" + f, "rsls_lit_category", fmt, {key, fill}, true, &forFill, "category", "fill");
            sceneCase("category all" + f, "rsls_lit_category", fmt, {key, fill}, true, &forAll, "category", "");
            EXPECT_MSG(!forKey.empty() && !sameBits(forKey, forFill) && !sameBits(forKey, forAll) && !sameBits(forFill, forAll), "the category does not select: the lights are not told apart" << f);
        }
    }

    void flags() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            SLight plain = pointA(fmt), nd = pointA(fmt), ns = pointA(fmt);
            withFloats(nd, "nondiffuse", {1.0f});
            withFloats(ns, "nonspecular", {0.5f});
            std::vector<float> a, b, c;
            sceneCase("plain" + f, "rsls_lit_diffuse", fmt, {plain}, true, &a);
            sceneCase("nondiffuse" + f, "rsls_lit_diffuse", fmt, {nd}, true, &b);
            sceneCase("nonspecular" + f, "rsls_lit_diffuse", fmt, {ns}, true, &c);
            EXPECT_MSG(!a.empty() && !sameBits(a, b) && !sameBits(a, c), "__nondiffuse and __nonspecular change nothing: the probe proves nothing" << f);
        }
    }

    void ambient() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            SLight amb = light("ambientlight", fmt);
            withFloats(amb, "intensity", {0.3f});
            withFloats(amb, "lightcolor", {0.5f, 0.6f, 0.7f});
            std::vector<float> withAmbient, without;
            sceneCase("ambient and point" + f, "rsls_lit_diffuse", fmt, {amb, pointA(fmt)}, true, &withAmbient);
            sceneCase("point only" + f, "rsls_lit_diffuse", fmt, {pointA(fmt)}, true, &without);
            sceneCase("ambient only" + f, "rsls_lit_diffuse", fmt, {amb}, false);
            EXPECT_MSG(!withAmbient.empty() && !sameBits(withAmbient, without), "an ambient light adds nothing" << f);
        }
    }

    void none() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            std::vector<float> engineNone, engineOne;
            EXPECT(oracleSurface("none_" + std::to_string(fmt), "rsls_lit_count", fmt, {}, true, engineNone));
            EXPECT(oracleSurface("one_" + std::to_string(fmt), "rsls_lit_count", fmt, {pointA(fmt)}, true, engineOne));
            SProbe surf = surfaceProbe(session, "rsls_lit_count", fmt);
            if (surf.instance != nullptr) {
                // no scene at all
                const std::vector<float> noScene = evaluateScene(session, surf.instance, nullptr, true);
                EXPECT_MSG(sameBits(noScene, engineNone), "no scene differs from the engine with no lights" << f);
                // an empty scene
                SScene empty;
                EXPECT(orRslsSceneCreate(session, &empty.scene) == OR_STATUS_OK);
                const std::vector<float> emptyScene = evaluateScene(session, surf.instance, empty.scene, true);
                EXPECT_MSG(sameBits(emptyScene, engineNone), "an empty scene differs from the engine with no lights" << f);
                // a cleared scene
                std::vector<SHeld> held;
                held.push_back(makeLight(session, pointA(fmt)));
                SScene sc;
                makeScene(session, sc, held);
                const std::vector<float> one = evaluateScene(session, surf.instance, sc.scene, true);
                EXPECT_MSG(sameBits(one, engineOne), "one light differs from the engine" << f);
                orRslsSceneClear(sc.scene);
                const std::vector<float> cleared = evaluateScene(session, surf.instance, sc.scene, true);
                EXPECT_MSG(sameBits(cleared, engineNone), "a cleared scene still lights" << f);
                // the body ran for no point with no light, and once per point with one (Ci.x is the count)
                bool bodyRan = false, bodyMissed = false;
                const size_t n = noScene.size() / 6;
                for (size_t i = 0; i < n; ++i) {
                    bodyRan = bodyRan || noScene[3 * i] != 0.0f;
                    bodyMissed = bodyMissed || one[3 * i] != 1.0f;
                }
                EXPECT_MSG(!bodyRan, "the illuminance body ran with no light" << f);
                EXPECT_MSG(!bodyMissed, "the illuminance body did not run once per point with one light" << f);
            }
            orRslsSessionDestroy(session);
        }
    }

    // One light through the probe, against the oracle's probe run
    void aloneCase(const SLight &l, bool nonDefault) {
        const std::string f = std::string(l.format == 2 ? " .slo" : " .rslo") + " " + l.shader + (nonDefault ? " (non-default)" : "");
        for (bool grid : {true, false}) {
            std::string args = "--shaders=" + dirs() + " --only=" + l.shader + " --types=light --formats=" + (l.format == 2 ? "slo" : "rslo") + " --shapes=" + (grid ? "grid" : "set") +
                               " --paramsets=" + (nonDefault ? "nondefault" : "default") + " --probe-dir=" + g_probes;
            if (!nonDefault && (!l.floats.empty() || !l.strings.empty() || l.xform.size() == 16))
                args += " \"" + spec(l) + "\""; // the light's own values and transform: the first --light spec is applied to the light under test
            std::vector<rslsparity::SOracleEntry> entries;
            const bool ran = rslsoracle::run(g_oracle, g_work, "alone_" + l.shader + std::to_string(l.format) + (grid ? "g" : "s") + (nonDefault ? "n" : "d") + (l.xform.empty() ? "" : "x" + std::to_string(l.xform[12] * 1000)), args, entries);
            const rslsparity::SOracleEntry *e = ran ? rslsoracle::find(entries, l.format, grid ? 1 : 2, nonDefault ? 1 : 0) : nullptr;
            EXPECT_MSG(e != nullptr, "the oracle gave no probe run" << f);
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            SHeld held = makeLight(session, l);
            if (held.instance != nullptr) {
                if (nonDefault) {
                    // the oracle's non-default values (rslsparity::nonDefaultValues) through the facade's own rule
                    applyParameters(held.instance, held.shader, true);
                }
                const SBatch batch = makeBatch(grid);
                const OrRslsBatch cb = toBatch(batch);
                const size_t n = batch.numPoints;
                std::vector<float> L(3 * n, -12345.0f), Cl(3 * n, -12345.0f), Ol(3 * n, -12345.0f);
                OrRslsOutputs out;
                std::memset(&out, 0, sizeof(out));
                out.structSize = sizeof(out);
                out.L = L.data();
                out.Cl = Cl.data();
                out.Ol = Ol.data();
                OrRslsEvaluation what;
                std::memset(&what, 0, sizeof(what));
                what.structSize = sizeof(what);
                what.light = held.instance;
                OrRslsResult *r = nullptr;
                const OrStatus st = orRslsEvaluate(session, &what, &cb, &out, &r);
                const std::vector<rslstest::SRecord> records = takeRecords(r);
                EXPECT_MSG(st == OR_STATUS_OK, "evaluating a light alone gave " << (int)st << f << ": " << recordsText(records));
                std::vector<float> got = L;
                got.insert(got.end(), Cl.begin(), Cl.end());
                got.insert(got.end(), Ol.begin(), Ol.end());
                EXPECT_MSG(e != nullptr && sameBits(got, e->data), "L, Cl and Ol differ from the engine's probe run" << f << (grid ? " grid" : " set"));
                if (l.shader == "ambientlight" && e != nullptr) {
                    // the per-kind rule: an ambient light has no direction and the opacity of a light that never sets one
                    bool rule = true;
                    for (size_t i = 0; i < n; ++i)
                        rule = rule && L[3 * i] == 0.0f && L[3 * i + 1] == 0.0f && L[3 * i + 2] == 0.0f && Ol[3 * i] == 1.0f && Ol[3 * i + 1] == 1.0f && Ol[3 * i + 2] == 1.0f && Cl[3 * i] != 0.0f;
                    EXPECT_MSG(rule, "an ambient light alone is not L = 0, Ol = 1 and Cl = ambient()" << f);
                }
            }
            orRslsSessionDestroy(session);
        }
    }

    void alone() {
        for (uint8_t fmt : formats()) {
            aloneCase(pointA(fmt), false);
            aloneCase(pointB(fmt), false);
            aloneCase(light("ambientlight", fmt), false);
            aloneCase(light("distantlight", fmt), false);
            aloneCase(light("spotlight", fmt), false);
            aloneCase(light("rsls_light_point", fmt), true);
        }
    }

    void errors() {
        OrRslsCapabilities caps;
        caps.structSize = sizeof(caps);
        orRslsCapabilities(&caps);
        EXPECT_MSG((caps.features & OR_RSLS_FEATURE_AREALIGHTS) == 0, "OR_RSLS_FEATURE_AREALIGHTS is offered: a bound area light is not (spec 057's emitters are the renderer's)");
        const uint8_t fmt = 1;
        OrRslsSession *a = hostSession(nullptr), *b = hostSession(nullptr);
        if (a == nullptr || b == nullptr)
            return;
        {
            SHeld lightA = makeLight(a, pointA(fmt)), lightB = makeLight(b, pointA(fmt));
            SProbe surfA = surfaceProbe(a, "rsls_lit_count", fmt);
            SScene scA, scB;
            EXPECT(orRslsSceneCreate(a, &scA.scene) == OR_STATUS_OK && orRslsSceneCreate(b, &scB.scene) == OR_STATUS_OK);
            // a light of another session
            EXPECT_MSG(orRslsSceneAddLight(scA.scene, lightB.instance) == OR_STATUS_BAD_ARGUMENT, "a light of another session was added");
            // a surface instance as a light
            EXPECT_MSG(orRslsSceneAddLight(scA.scene, surfA.instance) == OR_STATUS_BAD_ARGUMENT, "a surface instance was added as a light");
            // nothing and nothing
            EXPECT_MSG(orRslsSceneAddLight(scA.scene, nullptr) == OR_STATUS_BAD_ARGUMENT, "a null light was added");
            EXPECT_MSG(orRslsSceneAddLight(nullptr, lightA.instance) == OR_STATUS_BAD_ARGUMENT, "a light was added to no scene");
            OrRslsScene *none = nullptr;
            EXPECT_MSG(orRslsSceneCreate(nullptr, &none) == OR_STATUS_BAD_ARGUMENT && none == nullptr, "a scene was made over no session");
            EXPECT_MSG(orRslsSceneAddLight(scA.scene, lightA.instance) == OR_STATUS_OK, "a light of the session was refused");
            // a scene of another session in an evaluation
            std::vector<rslstest::SRecord> records;
            OrStatus st = OR_STATUS_OK;
            evaluateScene(a, surfA.instance, scB.scene, true, &records, &st);
            EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT, "a scene of another session was evaluated (status " << (int)st << ")");
            // a light together with a surface
            {
                const SBatch batch = makeBatch(true);
                const OrRslsBatch cb = toBatch(batch);
                std::vector<float> ci(3 * batch.numPoints), oi(3 * batch.numPoints);
                OrRslsOutputs out;
                std::memset(&out, 0, sizeof(out));
                out.structSize = sizeof(out);
                out.Ci = ci.data();
                out.Oi = oi.data();
                OrRslsEvaluation what;
                std::memset(&what, 0, sizeof(what));
                what.structSize = sizeof(what);
                what.surface = surfA.instance;
                what.light = lightA.instance;
                OrRslsResult *r = nullptr;
                st = orRslsEvaluate(a, &what, &cb, &out, &r);
                EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT, "a light with a surface was evaluated (status " << (int)st << ")");
                EXPECT_MSG(countRecords(takeRecords(r), "light") >= 1, "the refusal does not name the light");
                // a light of another session, alone
                what.surface = nullptr;
                what.light = lightB.instance;
                std::vector<float> L(3 * batch.numPoints), Cl(3 * batch.numPoints), Ol(3 * batch.numPoints);
                out.Ci = nullptr;
                out.Oi = nullptr;
                out.L = L.data();
                out.Cl = Cl.data();
                out.Ol = Ol.data();
                st = orRslsEvaluate(a, &what, &cb, &out, nullptr);
                EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT, "a light of another session was evaluated alone (status " << (int)st << ")");
                // a surface instance as the light
                what.light = surfA.instance;
                st = orRslsEvaluate(a, &what, &cb, &out, nullptr);
                EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT, "a surface instance was evaluated as a light (status " << (int)st << ")");
            }
        }
        orRslsSessionDestroy(a);
        orRslsSessionDestroy(b);
    }

    void concurrent() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            std::vector<float> engine;
            EXPECT(oracleSurface("conc_" + std::to_string(fmt), "rsls_lit_order", fmt, {pointA(fmt), pointB(fmt)}, true, engine));
            OrRslsSession *session = hostSession(nullptr, nullptr, 2);
            if (session == nullptr)
                return;
            std::vector<SHeld> held;
            held.push_back(makeLight(session, pointA(fmt)));
            held.push_back(makeLight(session, pointB(fmt)));
            SScene sc;
            makeScene(session, sc, held);
            // two surfaces, two threads, the one scene (the same two lights): every result is the engine's
            SProbe s1 = surfaceProbe(session, "rsls_lit_order", fmt), s2 = surfaceProbe(session, "rsls_lit_order", fmt);
            std::atomic<int> wrong{0};
            auto run = [&](OrRslsInstance *in) {
                for (int i = 0; i < 40; ++i) {
                    OrStatus st = OR_STATUS_ERROR;
                    const std::vector<float> got = evaluateScene(session, in, sc.scene, true, nullptr, &st);
                    if (st != OR_STATUS_OK || !sameBits(got, engine))
                        ++wrong;
                }
            };
            std::thread t1(run, s1.instance), t2(run, s2.instance);
            t1.join();
            t2.join();
            EXPECT_MSG(wrong.load() == 0, wrong.load() << " of 80 concurrent evaluations of one scene differ from the engine" << f);
            orRslsSessionDestroy(session);
        }
    }

    void release() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            std::vector<float> engine;
            EXPECT(oracleSurface("rel_" + std::to_string(fmt), "rsls_lit_order", fmt, {pointA(fmt), pointB(fmt)}, true, engine));
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            SProbe surf = surfaceProbe(session, "rsls_lit_order", fmt);
            SScene sc;
            {
                std::vector<SHeld> held;
                held.push_back(makeLight(session, pointA(fmt)));
                held.push_back(makeLight(session, pointB(fmt)));
                makeScene(session, sc, held);
                // the caller's handles to the lights go out of scope here (released): the scene keeps its own
            }
            if (surf.instance != nullptr && sc.scene != nullptr) {
                const std::vector<float> got = evaluateScene(session, surf.instance, sc.scene, true);
                EXPECT_MSG(sameBits(got, engine), "a scene whose lights were released no longer lights as the engine does" << f);
                // and again: nothing was freed by the evaluation
                const std::vector<float> again = evaluateScene(session, surf.instance, sc.scene, true);
                EXPECT_MSG(sameBits(again, engine), "the second evaluation of the scene differs" << f);
            }
            // the session goes while the scene still lives: its release is still safe, and the session's memory goes with the last of them
            orRslsSessionDestroy(session);
            orRslsSceneRelease(sc.scene);
            sc.scene = nullptr;
        }
    }

    void lightsource() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            std::vector<SHeld> held;
            SLight a = pointA(fmt), b = pointB(fmt);
            held.push_back(makeLight(session, a));
            held.push_back(makeLight(session, b));
            SScene sc;
            makeScene(session, sc, held);
            SProbe surf = surfaceProbe(session, "rsls_lit_lightsource", fmt);
            if (surf.instance != nullptr) {
                // lightsource("intensity") of each light the loop is on: (2 + 1, 2 lights found, 2 lights counted)
                const std::vector<float> got = evaluateScene(session, surf.instance, sc.scene, true);
                const float want[3] = {3.0f, 2.0f, 2.0f};
                bool ok = true;
                for (size_t i = 0; i < got.size() / 6; ++i)
                    for (int k = 0; k < 3; ++k)
                        ok = ok && got[3 * i + k] == want[k];
                EXPECT_MSG(ok, "lightsource(\"intensity\") is not each light's intensity: Ci (" << got[0] << ", " << got[1] << ", " << got[2] << ")" << f);
                // a parameter the light does not have: not found, the destination untouched
                setString(surf.instance, "name", "nosuchparameter");
                const std::vector<float> missing = evaluateScene(session, surf.instance, sc.scene, true);
                const float none[3] = {-2.0f, 0.0f, 2.0f};
                bool okMissing = true;
                for (size_t i = 0; i < missing.size() / 6; ++i)
                    for (int k = 0; k < 3; ++k)
                        okMissing = okMissing && missing[3 * i + k] == none[k];
                EXPECT_MSG(okMissing, "lightsource() of a parameter the light lacks is not 'not found'" << f);
            }
            orRslsSessionDestroy(session);
        }
    }

    void shadow() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            SLight sl = light("rsls_light_shadow", fmt);
            withFloats(sl, "from", {0.0f, 0.0f, 0.5f});
            std::vector<float> noTracer;
            EXPECT_MSG(sceneCase("shadow in a light" + f, "rsls_lit_order", fmt, {sl}, true, &noTracer), "a traced shadow() in a light differs from the engine" << f);
            EXPECT_MSG(sceneCase("shadow in a surface" + f, "rsls_lit_shadow", fmt, {pointA(fmt)}, true), "a traced shadow() in a surface differs from the engine" << f);
            // the engine says once, as a record, that it has no tracer
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            std::vector<SHeld> held;
            held.push_back(makeLight(session, sl));
            SScene sc;
            makeScene(session, sc, held);
            SProbe surf = surfaceProbe(session, "rsls_lit_order", fmt);
            std::vector<rslstest::SRecord> records;
            if (surf.instance != nullptr)
                evaluateScene(session, surf.instance, sc.scene, true, &records);
            size_t said = countRecords(records, "provide no tracer");
            EXPECT_MSG(said <= 1, "the no-tracer record repeats" << f);
            // the unshadowed light is lit: Ci is not black
            bool lit = false;
            if (!noTracer.empty())
                for (size_t i = 0; i < noTracer.size() / 2; ++i)
                    lit = lit || noTracer[i] != 0.0f;
            EXPECT_MSG(lit, "a light whose shadow() misses is unlit" << f);
            orRslsSessionDestroy(session);
        }
    }

    // Phase 7 refused a light, a scene and named outputs with OR_STATUS_UNSUPPORTED and a record "... not available in this version of the library": none is left
    void flip() {
        OrRslsSession *session = hostSession(nullptr);
        if (session == nullptr)
            return;
        const uint8_t fmt = 1;
        std::vector<SHeld> held;
        held.push_back(makeLight(session, pointA(fmt)));
        SScene sc;
        makeScene(session, sc, held);
        SProbe surf = surfaceProbe(session, "rsls_lit_count", fmt);
        const SBatch batch = makeBatch(true);
        const OrRslsBatch cb = toBatch(batch);
        const size_t n = batch.numPoints;
        std::vector<float> ci(3 * n), oi(3 * n), L(3 * n), Cl(3 * n), Ol(3 * n), named(n);
        auto notUnsupported = [&](const char *what, OrStatus st, const std::vector<rslstest::SRecord> &records) {
            EXPECT_MSG(st != OR_STATUS_UNSUPPORTED, what << " is still refused as unsupported");
            EXPECT_MSG(countRecords(records, "not available in this version") == 0 && countRecords(records, "is not read in this version") == 0, what << " still leaves the Phase 7 refusal record");
        };
        {
            OrRslsOutputs out;
            std::memset(&out, 0, sizeof(out));
            out.structSize = sizeof(out);
            out.L = L.data();
            out.Cl = Cl.data();
            out.Ol = Ol.data();
            OrRslsEvaluation w;
            std::memset(&w, 0, sizeof(w));
            w.structSize = sizeof(w);
            w.light = held[0].instance;
            OrRslsResult *r = nullptr;
            const OrStatus st = orRslsEvaluate(session, &w, &cb, &out, &r);
            notUnsupported("a light", st, takeRecords(r));
        }
        {
            OrRslsOutputs out;
            std::memset(&out, 0, sizeof(out));
            out.structSize = sizeof(out);
            out.Ci = ci.data();
            out.Oi = oi.data();
            OrRslsEvaluation w;
            std::memset(&w, 0, sizeof(w));
            w.structSize = sizeof(w);
            w.surface = surf.instance;
            w.scene = sc.scene;
            OrRslsResult *r = nullptr;
            const OrStatus st = orRslsEvaluate(session, &w, &cb, &out, &r);
            notUnsupported("a scene", st, takeRecords(r));
        }
        {
            // a named output the surface does not have is BAD_ARGUMENT (the point of the rule), not UNSUPPORTED
            OrRslsOutput extra = {"nosuchoutput", named.data(), 1};
            OrRslsOutputs out;
            std::memset(&out, 0, sizeof(out));
            out.structSize = sizeof(out);
            out.Ci = ci.data();
            out.Oi = oi.data();
            out.extra = &extra;
            out.numExtra = 1;
            OrRslsEvaluation w;
            std::memset(&w, 0, sizeof(w));
            w.structSize = sizeof(w);
            w.surface = surf.instance;
            OrRslsResult *r = nullptr;
            const OrStatus st = orRslsEvaluate(session, &w, &cb, &out, &r);
            notUnsupported("a named output", st, takeRecords(r));
            EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT, "a named output that does not exist is not BAD_ARGUMENT (status " << (int)st << ")");
        }
        orRslsSessionDestroy(session);
    }

    // column-major 4x4: a translation, and a rotation about y, a uniform scale and a translation
    std::vector<float> translation(float x, float y, float z) {
        return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1};
    }
    std::vector<float> rotateScale() {
        const float c = 0.9396926f, s = 0.3420201f, k = 1.5f; // 20 degrees about y, scale 1.5
        return {k * c, 0, -k * s, 0, 0, k, 0, 0, k * s, 0, k * c, 0, 0.1f, 0.2f, 0.3f, 1};
    }

    // Transform: a light whose position is its default `point "shader" (0, 0, 0)`, bound with a transform, equals the engine bound with the same one, and not the
    // identity's; in a scene and alone
    void transform() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            for (int kind = 0; kind < 2; ++kind) {
                const std::vector<float> m = kind == 0 ? translation(0.3f, -0.2f, 0.5f) : rotateScale();
                const std::string what = kind == 0 ? " translation" : " rotation and scale";
                // in a scene: the light at its default position, moved by the transform
                SLight moved = light("rsls_light_point", fmt), home = light("rsls_light_point", fmt);
                moved.xform = m;
                std::vector<float> a, b;
                sceneCase("moved light" + what + f, "rsls_lit_order", fmt, {moved}, true, &a);
                sceneCase("light at home" + what + f, "rsls_lit_order", fmt, {home}, true, &b);
                EXPECT_MSG(!a.empty() && !sameBits(a, b), "a light bound with a transform lights as one bound with the identity" << what << f);
                // and one of the two lights of a scene
                SLight second = pointB(fmt);
                second.xform = m;
                sceneCase("moved second light" + what + f, "rsls_lit_order", fmt, {pointA(fmt), second}, false);
                // alone: the shipped pointlight at its default position
                SLight alone = light("pointlight", fmt);
                alone.xform = m;
                aloneCase(alone, false);
            }
        }
    }

    // A light with two illuminate blocks, alone: L, Cl and Ol are those of the FIRST block (measured with the oracle: the engine's light path gives the loop
    // one run), equal to the oracle's probe run
    void twoBlocks() {
        for (uint8_t fmt : formats()) {
            SLight two = light("rsls_light_two", fmt);
            aloneCase(two, false);
            // L is that of the FIRST block (the engine's light path runs the loop body once, for the first illuminate block: measured with the oracle): from the light at the
            // origin to the point
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            SHeld held = makeLight(session, two);
            if (held.instance != nullptr) {
                const SBatch batch = makeBatch(true);
                const OrRslsBatch cb = toBatch(batch);
                const size_t n = batch.numPoints;
                std::vector<float> L(3 * n), Cl(3 * n), Ol(3 * n);
                OrRslsOutputs out;
                std::memset(&out, 0, sizeof(out));
                out.structSize = sizeof(out);
                out.L = L.data();
                out.Cl = Cl.data();
                out.Ol = Ol.data();
                OrRslsEvaluation what;
                std::memset(&what, 0, sizeof(what));
                what.structSize = sizeof(what);
                what.light = held.instance;
                EXPECT(orRslsEvaluate(session, &what, &cb, &out, nullptr) == OR_STATUS_OK);
                bool last = true;
                const float from1[3] = {0.0f, 0.0f, 0.0f};
                for (size_t i = 0; i < n; ++i)
                    for (int c = 0; c < 3; ++c)
                        last = last && near(L[3 * i + c], batch.P[3 * i + c] - from1[c], 1e-5f);
                EXPECT_MSG(last, "L of a light with two illuminate blocks is not the first block's (the engine's light path gives the loop one run: the first block)" << (fmt == 2 ? " .slo" : " .rslo"));
                EXPECT_MSG(near(Ol[0], 0.2f, 1e-6f), "Ol of the light is not the first block's");
            }
            orRslsSessionDestroy(session);
        }
    }

    // Changing a light while an evaluation uses it is refused (BAD_ARGUMENT, as for a surface instance in use), as is changing the surface; after the evaluation it works
    void inUse() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            CHost host;
            host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "f", {1.0f}, OR_RSLS_VALUE_FLOAT);
            std::mutex m;
            std::condition_variable cv;
            bool inside = false, go = false;
            host.inCallback = [&](const std::string &member) {
                if (member != "attribute")
                    return;
                std::unique_lock<std::mutex> g(m);
                inside = true;
                cv.notify_all();
                cv.wait_for(g, std::chrono::seconds(10), [&] { return go; });
            };
            OrRslsSession *session = hostSession(&host, nullptr, 2);
            if (session == nullptr)
                return;
            std::vector<SHeld> held;
            held.push_back(makeLight(session, pointA(fmt)));
            SScene sc;
            makeScene(session, sc, held);
            SProbe surf = surfaceProbe(session, "rsls_lit_attr", fmt);
            if (surf.instance != nullptr) {
                std::thread t([&] { evaluateScene(session, surf.instance, sc.scene, true); });
                {
                    std::unique_lock<std::mutex> g(m);
                    EXPECT_MSG(cv.wait_for(g, std::chrono::seconds(10), [&] { return inside; }), "the evaluation never reached the host" << f);
                }
                // the evaluation is running, inside the host's callback, over the scene's light and the surface
                const float value = 3.0f;
                OrRslsResult *r = nullptr;
                OrStatus st = orRslsInstanceSetFloats(held[0].instance, "intensity", OR_RSLS_VAR_FLOAT, 1, 0, &value, &r);
                EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT, "a light's value was set while an evaluation used it (status " << (int)st << ")" << f);
                EXPECT_MSG(countRecords(takeRecords(r), "in use") >= 1, "the refusal does not say the light is in use" << f);
                const std::vector<float> m16 = translation(1, 0, 0);
                r = nullptr;
                st = orRslsInstanceSetTransform(held[0].instance, m16.data(), nullptr, &r);
                EXPECT_MSG(st == OR_STATUS_BAD_ARGUMENT, "a light's transform was set while an evaluation used it (status " << (int)st << ")" << f);
                orRslsResultRelease(r);
                {
                    std::lock_guard<std::mutex> g(m);
                    go = true;
                }
                cv.notify_all();
                t.join();
                // the evaluation is over: the light can be changed
                st = orRslsInstanceSetFloats(held[0].instance, "intensity", OR_RSLS_VAR_FLOAT, 1, 0, &value, nullptr);
                EXPECT_MSG(st == OR_STATUS_OK, "a light's value cannot be set after the evaluation (status " << (int)st << ")" << f);
                st = orRslsInstanceSetTransform(held[0].instance, m16.data(), nullptr, nullptr);
                EXPECT_MSG(st == OR_STATUS_OK, "a light's transform cannot be set after the evaluation (status " << (int)st << ")" << f);
            }
            orRslsSessionDestroy(session);
        }
    }

    // T127: every shipped light shader, against the oracle
    void parity() {
        // the shipped light shaders: the compiled shaders of the build's own directory by type, minus the named list
        const std::set<std::string> excluded = {"arealight"}; // a bound area light is the renderer's (spec 057), not offered (OR_RSLS_FEATURE_AREALIGHTS)
        std::vector<rslsparity::SOracleEntry> entries;
        const std::string args = "--shaders=" + g_shipped + " --types=light --probe-dir=" + g_probes;
        const bool ran = rslsoracle::run(g_oracle, g_work, "parity_lights", args, entries);
        EXPECT_MSG(ran && !entries.empty(), "the oracle gave no light records: a comparison of nothing proves nothing");
        OrRslsSession *session = hostSession(nullptr);
        if (session == nullptr)
            return;
        std::map<std::string, size_t> cases, values, skipped;
        std::set<std::string> crashed, lights;
        size_t differing = 0;
        std::map<std::string, OrRslsShader *> loaded;
        for (const rslsparity::SOracleEntry &e : entries) {
            const rslsparity::SOracleRecord &r = e.record;
            std::string name(r.name);
            if (excluded.count(name) != 0 || r.type != 4)
                continue;
            const std::string fmt = r.format == 2 ? "slo" : "rslo";
            if (r.status == rslsparity::kOracleCrashed) {
                crashed.insert(name + "." + fmt);
                ++skipped[fmt];
                continue;
            }
            EXPECT_MSG(r.status == rslsparity::kOracleOk, name << "." << fmt << ": the oracle could not load or run it (status " << (int)r.status << ")");
            if (r.status != rslsparity::kOracleOk)
                continue;
            lights.insert(name);
            const std::string file = findShaderFile(g_shipped, name, fmt);
            const std::string id = name + "." + fmt;
            if (loaded.count(id) == 0) {
                loaded[id] = loadFile(session, file, formatOf(r.format));
                EXPECT_MSG(loaded[id] != nullptr, id << ": the facade did not load it");
            }
            OrRslsShader *sh = loaded[id];
            if (sh == nullptr)
                continue;
            OrRslsResult *rr = nullptr;
            OrRslsInstance *in = nullptr;
            // the oracle binds the light first, so its instance key is 1; a light that calls random() (quadlight, spherelight) draws from the key
            OrRslsBindOptions bind;
            std::memset(&bind, 0, sizeof(bind));
            bind.structSize = sizeof(bind);
            bind.instanceKey = 1;
            EXPECT_MSG(orRslsInstanceCreate(sh, OR_RSLS_ROLE_LIGHT, &bind, &in, &rr) == OR_STATUS_OK, id << ": no light instance");
            orRslsResultRelease(rr);
            if (in == nullptr)
                continue;
            applyParameters(in, sh, r.paramSet == 1);
            const SBatch batch = makeBatch(r.shape == 1);
            const OrRslsBatch cb = toBatch(batch);
            const size_t n = batch.numPoints;
            std::vector<float> L(3 * n, -12345.0f), Cl(3 * n, -12345.0f), Ol(3 * n, -12345.0f);
            OrRslsOutputs out;
            std::memset(&out, 0, sizeof(out));
            out.structSize = sizeof(out);
            out.L = L.data();
            out.Cl = Cl.data();
            out.Ol = Ol.data();
            OrRslsEvaluation what;
            std::memset(&what, 0, sizeof(what));
            what.structSize = sizeof(what);
            what.light = in;
            OrRslsResult *er = nullptr;
            const OrStatus st = orRslsEvaluate(session, &what, &cb, &out, &er);
            EXPECT_MSG(st == OR_STATUS_OK, id << ": evaluation gave " << (int)st << ": " << recordsText(takeRecords(er)));
            std::vector<float> got = L;
            got.insert(got.end(), Cl.begin(), Cl.end());
            got.insert(got.end(), Ol.begin(), Ol.end());
            ++cases[fmt];
            values[fmt] += got.size();
            if (!sameBits(got, e.data)) {
                ++differing;
                EXPECT_MSG(false, id << " shape " << (int)r.shape << " paramset " << (int)r.paramSet << " differs from the engine");
            }
            orRslsInstanceRelease(in);
        }
        for (auto &kv : loaded)
            orRslsShaderRelease(kv.second);
        for (const auto &kv : cases)
            printf("light %-5s %5zu cases, %9zu values compared, %zu skipped\n", kv.first.c_str(), kv.second, values[kv.first], skipped[kv.first]);
        printf("light shaders compared: %zu; differing: %zu\n", lights.size(), differing);
        for (const std::string &c : crashed)
            printf("  oracle crashed on %s in the bare harness: not compared\n", c.c_str());
        EXPECT_MSG(crashed.empty(), crashed.size() << " oracle record(s) are crashes of the engine in the bare harness: nothing to compare with");
        EXPECT_MSG(differing == 0, differing << " light cases differ from the engine");
        EXPECT_MSG(lights.size() >= 15, "only " << lights.size() << " shipped light shaders were compared");
        OrRslsCapabilities caps;
        caps.structSize = sizeof(caps);
        orRslsCapabilities(&caps);
        for (const char *format : {"rslo", "slo"}) {
            if (std::string(format) == "slo" && !caps.hasJit)
                continue;
            EXPECT_MSG(cases[format] > 0, "the group 'light " << format << "' compared nothing");
        }
        orRslsSessionDestroy(session);
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_lights <mode> --probes=<dir> --shipped=<dir> --oracle-exe=<exe> --work=<dir>\n");
        return 2;
    }
    const std::string mode = argv[1];
    g_probes = argValue(argc, argv, "probes");
    g_shipped = argValue(argc, argv, "shipped");
    g_oracle = argValue(argc, argv, "oracle-exe");
    g_work = argValue(argc, argv, "work");
    if (g_probes.empty() || g_shipped.empty() || g_oracle.empty() || g_work.empty()) {
        fprintf(failStream(), "a missing argument\n");
        return 2;
    }
    if (mode == "order")
        order();
    else if (mode == "mixed")
        mixed();
    else if (mode == "category")
        category();
    else if (mode == "flags")
        flags();
    else if (mode == "ambient")
        ambient();
    else if (mode == "none")
        none();
    else if (mode == "alone")
        alone();
    else if (mode == "errors")
        errors();
    else if (mode == "concurrent")
        concurrent();
    else if (mode == "release")
        release();
    else if (mode == "lightsource")
        lightsource();
    else if (mode == "shadow")
        shadow();
    else if (mode == "flip")
        flip();
    else if (mode == "transform")
        transform();
    else if (mode == "twoblocks")
        twoBlocks();
    else if (mode == "inuse")
        inUse();
    else if (mode == "parity")
        parity();
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    return finish(mode.c_str());
}
