// Spec 052 (libRSLShade) Phase 8, the host services (US2; FR-011, FR-013, FR-014; SC-004; tasks T111, T112, T117). One program, one mode per ctest
// entry, the probes of tests/rslshade/probes written for it (each writes what its builtin returned and what it left in the destination into
// Ci and Oi). Every case runs in both formats; a probe that is not what the host said fails the test (SC-004: all of them).
//
//   attribute | option | rendererinfo   Shade_Services_Attribute, _Option, _RendererInfo: a stored float, triple, matrix and string reaches the
//                                       shader; a name the host does not know and a status the host sets (not found) leave the destination
//                                       untouched and the builtin returns 0; a table with no such member does the same and the engine's one
//                                       warning is a record; the host is asked with the right scope, name and expected type
//   matrix                              Shade_Services_Matrix: a host-named system is applied as the engine applies it; `current`, `camera`,
//                                       `world`, `object` and `shader` are answered by the library and never asked of the host (the batch's
//                                       matrices and the instance's own); an unknown name, and a table with no getMatrix, are the identity
//   matrixmotion                        Shade_Services_MatrixMotion: a moving system blends its shutter-close key at each point's shutter fraction
//   message                             Shade_Services_Message: surface(), displacement() between the instances of one evaluation (the library
//                                       answers); atmosphere() and a missing shader are "not found"
//   shadername                          Shade_Services_ShaderName: shadername() names the bound shaders
//   mismatch                            Shade_TypeMismatch: a stored value the destination cannot take is refused: the destination untouched, the
//                                       builtin returns 0, one record
//   reentry                             Shade_Services_Reentry: a callback of each of the five host members (getAttribute, getMatrix, resolveTexture,
//                                       describeImage, readImage) that calls the library gets OR_STATUS_ERROR and a record, the outer call goes on,
//                                       and another thread is not affected
//   throws                              Shade_Services_Throwing: a host callback that throws a C++ exception does not unwind through the library: the
//                                       service is answered as unavailable, one OR_RSLS_CAT_SERVICE record, the evaluation is OK
//
// Usage: rslshade_test_services <mode> --probes=<dir of the compiled probes> --shaders=<dir of the compiled test shaders>
#include <atomic>
#include <thread>

#include "probe_support.h"

using namespace rslsprobe;
using namespace rslshost;

namespace {

    std::string g_probes, g_shaders; // the compiled probes; the compiled test shaders (rsls_displace, rsls_surface_params)

    // The point set of the cases: 64 points, every point the same expectation unless the case says otherwise
    SBatch pointSet() {
        return makeBatch(false);
    }

    // ---- attribute(), option(), rendererinfo() ------------------------------------------------------------------------------------------

    struct SKindCase {
            const char *label;
            int kind;           // the probe's destination: 0 float, 1 color, 2 matrix, 3 string
            const char *name;   // what the shader asks for
            const char *expect; // kind 3: the string the shader compares with
            float ci[3], oi[3]; // what the probe must write when the host answers
    };

    void scopeFamily(OrRslsScope scope, const char *probe) {
        std::vector<float> matrixValue(16);
        for (int k = 0; k < 16; ++k)
            matrixValue[k] = 100.0f + (float)k;
        // the answers: (ok, a, b) in Ci and (c, d, 1) in Oi
        const SKindCase cases[] = {
            {"a float", 0, "f", "", {1, 2.5f, 0}, {0, 0, 1}},
            {"a triple", 1, "c", "", {1, 1, 2}, {3, 0, 1}},
            {"a string", 3, "s", "hello", {1, 1, 0}, {0, 0, 1}},
        };
        size_t warnings = 0; // the engine's one warning per kind per process for a missing service, over every case that had none
        for (uint8_t fmt : formats()) {
            const std::string where = std::string(probe) + (fmt == 2 ? " .slo" : " .rslo");
            for (int answer = 0; answer < 3; ++answer) { // 0: the host answers, 1: the host's status is not found, 2: the table has no such member
                CHost host;
                host.setFloats(scope, "f", {2.5f}, OR_RSLS_VALUE_FLOAT);
                host.setFloats(scope, "c", {1, 2, 3}, OR_RSLS_VALUE_TRIPLE);
                host.setFloats(scope, "m", matrixValue, OR_RSLS_VALUE_MATRIX);
                host.setString(scope, "s", {"hello"});
                host.setStatus(scope, "gone", OR_RSLS_NOT_FOUND);
                if (answer == 2)
                    host.hasAttribute = false;
                OrRslsSession *session = hostSession(&host);
                if (session == nullptr)
                    return;
                std::vector<SKindCase> all(cases, cases + 3);
                all.push_back({"a matrix", 2, "m", "", {1, 100, 105}, {0, 0, 1}}); // c and d are checked below: elements (3,0) and (0,3)
                for (const SKindCase &c : all) {
                    SProbe p(session, probePath(g_probes, probe, fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                    if (p.instance == nullptr)
                        continue;
                    // the probe asks for `c.name`, or for one the host does not have (answer 1) or has with the status "not found"
                    const char *asked = answer == 1 ? "gone" : c.name;
                    setString(p.instance, "name", asked);
                    setFloat(p.instance, "kind", (float)c.kind);
                    setString(p.instance, "expect", c.expect);
                    host.calls.clear();
                    const SOut out = evaluateBoth(session, p.instance, nullptr, pointSet());
                    EXPECT_MSG(out.status == OR_STATUS_OK, where << " " << c.label << ": " << recordsText(out.records));
                    if (answer == 2)
                        warnings += countRecords(out.records, "do not provide");
                    else
                        EXPECT_MSG(countRecords(out.records, "do not provide") == 0, where << " " << c.label << ": a warning for a service the host has");
                    // the destination: untouched when the host did not answer (-5 for a number, "untouched" for a string)
                    float want[3] = {c.ci[0], c.ci[1], c.ci[2]}, wantOi[3] = {c.oi[0], c.oi[1], c.oi[2]};
                    if (answer != 0) {
                        want[0] = 0;
                        want[1] = c.kind == 3 ? 0.0f : -5.0f;
                        want[2] = c.kind == 1 || c.kind == 2 ? -5.0f : c.kind == 3 ? 1.0f
                                                                                   : 0.0f; // a string: Ci.b = (still "untouched")
                        wantOi[0] = c.kind == 0 || c.kind == 3 ? 0.0f : -5.0f;
                        wantOi[1] = c.kind == 2 ? -5.0f : 0.0f;
                        wantOi[2] = 1.0f;
                    }
                    if (c.kind == 2 && answer == 0) {
                        // the matrix: (0,0) and (1,1) are the same in either layout; (3,0) and (0,3) are elements 12 and 3 in some order
                        EXPECT_MSG(out.status == OR_STATUS_OK && near(out.ci[0], 1) && near(out.ci[1], 100) && near(out.ci[2], 105), where << " " << c.label << ": Ci");
                        const bool pair = (out.oi[0] == 112.0f && out.oi[1] == 103.0f) || (out.oi[0] == 103.0f && out.oi[1] == 112.0f);
                        EXPECT_MSG(pair, where << " " << c.label << ": elements (3,0) and (0,3) are " << out.oi[0] << " and " << out.oi[1]);
                    }
                    else {
                        EXPECT_MSG(allPoints(out, want, wantOi), where << " " << c.label << " (answer " << answer << "): Ci (" << out.ci[0] << ", " << out.ci[1] << ", " << out.ci[2] << "), Oi ("
                                                                       << out.oi[0] << ", " << out.oi[1] << ", " << out.oi[2] << ")");
                    }
                    // the host was asked once per call with the scope, the name and the type of the destination
                    if (answer != 2) {
                        EXPECT_MSG(host.count("attribute", asked) == 1, where << " " << c.label << ": the host was asked " << host.count("attribute", asked) << " times for " << asked);
                        for (const CHost::SCall &call : host.calls)
                            if (call.member == "attribute") {
                                EXPECT_MSG(call.scope == (int)scope && call.name == asked, where << ": the scope or name differs");
                                const int expectedType = c.kind == 0 ? OR_RSLS_VALUE_FLOAT : c.kind == 1 ? OR_RSLS_VALUE_TRIPLE
                                                                                         : c.kind == 2   ? OR_RSLS_VALUE_MATRIX
                                                                                                         : OR_RSLS_VALUE_STRING;
                                EXPECT_MSG(call.expected == expectedType, where << " " << c.label << ": the host was told the destination is type " << call.expected);
                            }
                    }
                    else {
                        EXPECT_MSG(host.count("attribute") == 0, where << ": a member that is not in the table was called");
                    }
                }
                orRslsSessionDestroy(session);
            }
        }
        EXPECT_MSG(warnings == 1, "the engine's warning for a missing service is " << warnings << " records over every case without the member (one per kind per process)");
    }

    // ---- matrix ---------------------------------------------------------------------------------------------------------------------------

    // The spaces of the literal probe, by its `which`
    float whichSpace(const std::string &space) {
        static const char *const names[] = {"current", "camera", "world", "object", "shader", "myspace", "nosuchspace"};
        for (int i = 0; i < 7; ++i)
            if (space == names[i])
                return (float)i;
        return 6.0f;
    }

    // One space through the probe with the spaces written as literals (both formats: the engine's JIT does not read a string variable as a space
    // name, orender included, so the variable form is run as .rslo only: validation.md section 22), and, for .rslo, through the variable form too
    void matrixCase(uint8_t fmt, rslshost::CHost *host, const char *space, const float *expected, const char *what, const OrRslsBatch *batch = nullptr, const OrRslsBindOptions *options = nullptr, const SBatch *sb = nullptr, const float *pset = nullptr, const char *probeName = nullptr) {
        for (int variant = 0; variant < (fmt == 2 ? 1 : 2); ++variant) {
            const bool literal = variant == 0;
            OrRslsSession *session = hostSession(host);
            if (session == nullptr)
                return;
            SProbe p(session, probePath(g_probes, probeName != nullptr ? probeName : literal ? "rsls_probe_matrix_lit"
                                                                                             : "rsls_probe_matrix",
                                        fmt),
                     formatOf(fmt), OR_RSLS_ROLE_SURFACE,
                     options);
            if (p.instance != nullptr) {
                if (literal)
                    setFloat(p.instance, "which", whichSpace(space));
                else
                    setString(p.instance, "space", space);
                // the point's value is in the instance's "shader" space (c-api.md "Space of the values"): the test says what it sets
                setPoint(p.instance, "p", pset != nullptr ? pset[0] : 1.0f, pset != nullptr ? pset[1] : 2.0f, pset != nullptr ? pset[2] : 3.0f);
                const SBatch b = sb != nullptr ? *sb : pointSet();
                const SOut out = evaluateBoth(session, p.instance, nullptr, b, batch);
                const std::string where = std::string(what) + (literal ? " (literal)" : " (variable)");
                EXPECT_MSG(out.status == OR_STATUS_OK, where << ": " << recordsText(out.records));
                EXPECT_MSG(allPoints(out, expected, nullptr, 1e-5f), where << ": Ci (" << out.ci[0] << ", " << out.ci[1] << ", " << out.ci[2] << "), expected (" << expected[0] << ", "
                                                                           << expected[1] << ", " << expected[2] << ")");
            }
            orRslsSessionDestroy(session);
        }
    }

    void matrix() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            float m[16], inv[16];
            // a host-named system: x2, x3, x4 and a translation of (10, 20, 30): the point (1, 2, 3) of it is (12, 26, 42) in camera space
            {
                CHost host;
                scaleTranslate(m, 2, 3, 4, 10, 20, 30);
                scaleTranslateInverse(inv, 2, 3, 4, 10, 20, 30);
                host.setMatrix("myspace", m, inv);
                const float want[3] = {12, 26, 42};
                matrixCase(fmt, &host, "myspace", want, ("a host-named system" + f).c_str());
                EXPECT_MSG(host.count("matrix", "myspace") >= 1, "the host was not asked for its own system" << f);
            }
            // the systems the library answers itself are never asked of the host
            {
                CHost host;
                float world[16], object[16];
                scaleTranslate(world, 2, 2, 2, 1, 1, 1);
                scaleTranslate(object, 1, 1, 1, 5, 6, 7);
                SBatch sb = pointSet();
                OrRslsBatch cb = toBatch(sb);
                std::memcpy(cb.worldToCamera, world, sizeof(world));
                std::memcpy(cb.objectToCamera, object, sizeof(object));
                const float wantWorld[3] = {3, 5, 7}, wantObject[3] = {6, 8, 10}, wantIdentity[3] = {1, 2, 3};
                matrixCase(fmt, &host, "world", wantWorld, ("world" + f).c_str(), &cb, nullptr, &sb);
                matrixCase(fmt, &host, "object", wantObject, ("object" + f).c_str(), &cb, nullptr, &sb);
                matrixCase(fmt, &host, "current", wantIdentity, ("current" + f).c_str());
                matrixCase(fmt, &host, "camera", wantIdentity, ("camera" + f).c_str());
                // the "object" of a batch with no object matrix is the identity
                matrixCase(fmt, &host, "object", wantIdentity, ("object with no matrix" + f).c_str());
                // the instance's own "shader" space
                OrRslsBindOptions options;
                std::memset(&options, 0, sizeof(options));
                options.structSize = sizeof(options);
                scaleTranslate(options.from, 1, 1, 1, 0, 0, 100);
                // the shader space is a translation of 100 in z: a value set as (1, 2, -97) is camera (1, 2, 3), and shader -> current adds 100 again
                const float setValue[3] = {1, 2, -97}, wantShader[3] = {1, 2, 103};
                matrixCase(fmt, &host, "shader", wantShader, ("shader" + f).c_str(), nullptr, &options, nullptr, setValue);
                for (const char *name : {"world", "object", "current", "camera", "shader"})
                    EXPECT_MSG(host.count("matrix", name) == 0, "the library's own system " << name << " was asked of the host" << f);
            }
            // a name nobody knows, and a table with no getMatrix: the identity
            {
                CHost host;
                const float identity[3] = {1, 2, 3};
                matrixCase(fmt, &host, "nosuchspace", identity, ("an unknown system" + f).c_str());
                EXPECT_MSG(host.count("matrix", "nosuchspace") >= 1, "the host was not asked for an unknown name" << f);
                CHost none;
                none.hasMatrix = false;
                matrixCase(fmt, &none, "myspace", identity, ("no getMatrix" + f).c_str());
            }
        }
    }

    void matrixMotion() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            CHost host;
            float from0[16], inv0[16], from1[16], inv1[16];
            scaleTranslate(from0, 1, 1, 1, 0, 0, 0);
            scaleTranslateInverse(inv0, 1, 1, 1, 0, 0, 0);
            scaleTranslate(from1, 1, 1, 1, 8, 0, 0); // at shutter close the system has moved by 8 in x
            scaleTranslateInverse(inv1, 1, 1, 1, 8, 0, 0);
            host.setMatrix("myspace", from0, inv0, from1, inv1);
            OrRslsSession *session = hostSession(&host);
            if (session == nullptr)
                return;
            SProbe p(session, probePath(g_probes, "rsls_probe_matrix_lit", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
            if (p.instance != nullptr) {
                setFloat(p.instance, "which", whichSpace("myspace"));
                setPoint(p.instance, "p", 1, 2, 3);
                SBatch b = pointSet();
                for (uint32_t i = 0; i < b.numPoints; ++i)
                    b.time[i] = 0.25f * (float)(i % 5); // the shutter fractions 0, .25, .5, .75, 1
                const SOut out = evaluateBoth(session, p.instance, nullptr, b);
                EXPECT_MSG(out.status == OR_STATUS_OK, recordsText(out.records));
                size_t bad = 0;
                std::ostringstream first;
                for (uint32_t i = 0; i < b.numPoints; ++i) {
                    const float t = b.time[i];
                    // the engine blends the two keys at each point's fraction: from(t) = from * (1 - t) + from1 * t
                    if (!near(out.ci[3 * i], 1.0f + 8.0f * t) || !near(out.ci[3 * i + 1], 2.0f) || !near(out.ci[3 * i + 2], 3.0f)) {
                        if (bad++ == 0)
                            first << " (first: point " << i << " at t = " << t << " gives (" << out.ci[3 * i] << ", " << out.ci[3 * i + 1] << ", " << out.ci[3 * i + 2] << "), expected x = " << 1.0f + 8.0f * t << ")";
                    }
                }
                EXPECT_MSG(bad == 0, bad << " of " << b.numPoints << " points do not blend the shutter-close key" << f << first.str());
            }
            orRslsSessionDestroy(session);
        }
    }

    // ---- message passing and shadername --------------------------------------------------------------------------------------------------

    void message() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            // the displacement's parameter Km, read by the surface
            {
                SProbe disp(session, probePath(g_shaders, "rsls_displace", fmt), formatOf(fmt), OR_RSLS_ROLE_DISPLACEMENT);
                SProbe surf(session, probePath(g_probes, "rsls_probe_message_surface", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                if (disp.instance != nullptr && surf.instance != nullptr) {
                    setFloat(disp.instance, "Km", 0.3f);
                    setString(surf.instance, "name", "Km");
                    const SOut out = evaluateBoth(session, surf.instance, disp.instance, pointSet());
                    EXPECT_MSG(out.status == OR_STATUS_OK, recordsText(out.records));
                    const float want[3] = {1, 0.3f, 0};
                    EXPECT_MSG(allPoints(out, want), "displacement(\"Km\") is not the displacement's value" << f);
                    // a name the displacement does not have, and no displacement at all
                    setString(surf.instance, "name", "NoSuchParameter");
                    const SOut missing = evaluateBoth(session, surf.instance, disp.instance, pointSet());
                    const float none[3] = {0, -5, 0};
                    EXPECT_MSG(allPoints(missing, none), "an unknown parameter name is not 'not found, untouched'" << f);
                    setString(surf.instance, "name", "Km");
                    const SOut bare = evaluateBoth(session, surf.instance, nullptr, pointSet());
                    EXPECT_MSG(allPoints(bare, none), "displacement() with no displacement bound is not 'not found'" << f);
                    // atmosphere() is not found: the library has no atmosphere
                    setFloat(surf.instance, "kind", 1.0f);
                    const SOut atmosphere = evaluateBoth(session, surf.instance, disp.instance, pointSet());
                    EXPECT_MSG(allPoints(atmosphere, none), "atmosphere() is not 'not found'" << f);
                }
            }
            // the surface's parameter Kd, read by the displacement: it moves P by (ok, Kd, 0)
            {
                SProbe surf(session, probePath(g_shaders, "rsls_surface_params", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                SProbe disp(session, probePath(g_probes, "rsls_probe_message_disp", fmt), formatOf(fmt), OR_RSLS_ROLE_DISPLACEMENT);
                if (disp.instance != nullptr && surf.instance != nullptr) {
                    setFloat(surf.instance, "Kd", 0.7f);
                    setString(disp.instance, "name", "Kd");
                    const SBatch b = pointSet();
                    const SOut out = evaluateBoth(session, surf.instance, disp.instance, b);
                    EXPECT_MSG(out.status == OR_STATUS_OK, recordsText(out.records));
                    size_t bad = 0;
                    for (uint32_t i = 0; i < b.numPoints; ++i)
                        if (!near(out.p[3 * i], b.P[3 * i] + 1.0f) || !near(out.p[3 * i + 1], b.P[3 * i + 1] + 0.7f) || !near(out.p[3 * i + 2], b.P[3 * i + 2]))
                            ++bad;
                    EXPECT_MSG(bad == 0, "surface(\"Kd\") in a displacement is not the surface's value at " << bad << " points" << f);
                }
            }
            orRslsSessionDestroy(session);
        }
    }

    void shadername() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            OrRslsSession *session = hostSession(nullptr);
            if (session == nullptr)
                return;
            SProbe disp(session, probePath(g_shaders, "rsls_displace", fmt), formatOf(fmt), OR_RSLS_ROLE_DISPLACEMENT);
            SProbe surf(session, probePath(g_probes, "rsls_probe_shadername", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
            if (disp.instance != nullptr && surf.instance != nullptr) {
                setString(surf.instance, "expectSurface", "rsls_probe_shadername");
                setString(surf.instance, "expectDisplacement", "rsls_displace");
                const SOut both = evaluateBoth(session, surf.instance, disp.instance, pointSet());
                EXPECT_MSG(both.status == OR_STATUS_OK, recordsText(both.records));
                const float names[3] = {1, 1, 0};
                EXPECT_MSG(allPoints(both, names), "shadername() and shadername(\"displacement\") are not the bound shaders' names" << f);
                // with no displacement the second name is not the displacement's
                const SOut bare = evaluateBoth(session, surf.instance, nullptr, pointSet());
                const float onlySurface[3] = {1, 0, 0};
                EXPECT_MSG(allPoints(bare, onlySurface), "shadername(\"displacement\") names a displacement that is not bound" << f);
            }
            orRslsSessionDestroy(session);
        }
    }

    // ---- the refused types ---------------------------------------------------------------------------------------------------------------

    void mismatch() {
        size_t warnings = 0;
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            CHost host;
            host.setString(OR_RSLS_SCOPE_ATTRIBUTE, "text", {"hello"});
            host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "four", {1, 2, 3, 4}, OR_RSLS_VALUE_FLOAT);
            host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "sixteen", std::vector<float>(16, 7.0f), OR_RSLS_VALUE_MATRIX);
            host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "seventeen", std::vector<float>(17, 7.0f), OR_RSLS_VALUE_MATRIX);
            host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "number", {7.0f}, OR_RSLS_VALUE_FLOAT);
            OrRslsSession *session = hostSession(&host);
            if (session == nullptr)
                return;
            struct SCase {
                    const char *label, *name;
                    int kind; // the destination
                    float ci[3], oi[3];
            };
            // a refused value leaves the destination as the probe made it: -5 for numbers, "untouched" for a string
            const SCase cases[] = {
                {"a string stored for a float", "text", 0, {0, -5, 0}, {0, 0, 1}},
                {"four floats stored for a color", "four", 1, {0, -5, -5}, {-5, 0, 1}},
                {"a matrix stored for a color", "sixteen", 1, {0, -5, -5}, {-5, 0, 1}},
                {"seventeen floats stored for a matrix", "seventeen", 2, {0, -5, -5}, {-5, -5, 1}},
                {"a number stored for a string", "number", 3, {0, 0, 1}, {0, 0, 1}},
                {"control: a number stored for a float is taken", "number", 0, {1, 7, 0}, {0, 0, 1}},
            };
            for (const SCase &c : cases) {
                SProbe p(session, probePath(g_probes, "rsls_probe_attribute", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                if (p.instance == nullptr)
                    continue;
                setString(p.instance, "name", c.name);
                setFloat(p.instance, "kind", (float)c.kind);
                setString(p.instance, "expect", "never");
                const SOut out = evaluateBoth(session, p.instance, nullptr, pointSet());
                EXPECT_MSG(out.status == OR_STATUS_OK, c.label << f << ": " << recordsText(out.records));
                // the host was asked, and answered FOUND: the refusal is the library's, not an unavailable service
                EXPECT_MSG(host.count("attribute", c.name) >= 1, c.label << f << ": the host was never asked for " << c.name);
                EXPECT_MSG(allPoints(out, c.ci, c.oi), c.label << f << ": Ci (" << out.ci[0] << ", " << out.ci[1] << ", " << out.ci[2] << "), Oi (" << out.oi[0] << ", " << out.oi[1] << ", "
                                                               << out.oi[2] << ")");
                warnings += countRecords(out.records, "cannot be copied");
                EXPECT_MSG(countRecords(out.records, "do not provide") == 0, c.label << f << ": the answer was read as an unavailable service");
                host.calls.clear();
            }
            orRslsSessionDestroy(session);
        }
        EXPECT_MSG(warnings == 1, "the engine's warning for a refused type is " << warnings << " records (one per kind per process)");
    }

    // ---- re-entry ------------------------------------------------------------------------------------------------------------------------

    // One member's callback calls the library: every status-returning entry that can run from there is refused with OR_STATUS_ERROR and a record naming
    // the callback, the outer call goes on and gives the host's value, and a call from another thread is not refused. `scenario` makes the host answer
    // for the member and evaluates the probe that makes the library call it.
    struct SReentryResult {
            bool entered = false;
            std::vector<OrStatus> statuses;
            OrStatus otherThread = OR_STATUS_ERROR;
            size_t innerRecords = 0;
    };

    void reentryRun(uint8_t fmt, const std::string &member, CHost &host, OrRslsSession *session, OrRslsInstance *outer, OrRslsInstance *another, OrRslsShader *anotherShader, OrRslsInstance *spare, OrRslsShader *spareShader, SOut &out, SReentryResult &res, const SBatch &batch) {
        (void)fmt;
        const unsigned char bytes[] = "#!version 2.0.0\n";
        host.inCallback = [&](const std::string &which) {
            if (which != member || res.entered)
                return;
            res.entered = true;
            const float v = 1.0f;
            auto take = [&](OrRslsResult *r) {
                for (const rslstest::SRecord &rec : takeRecords(r))
                    if (rec.message.find("callback") != std::string::npos)
                        ++res.innerRecords;
            };
            OrRslsResult *r = nullptr;
            res.statuses.push_back(orRslsInstanceSetFloats(another, "kind", OR_RSLS_VAR_FLOAT, 1, 0, &v, &r));
            take(r);
            r = nullptr;
            OrRslsShader *s = nullptr;
            res.statuses.push_back(orRslsShaderLoadMemory(session, "reentry", bytes, sizeof(bytes) - 1, OR_RSLS_FORMAT_AUTO, &s, &r));
            take(r);
            orRslsShaderRelease(s);
            r = nullptr;
            OrRslsInstance *in = nullptr;
            res.statuses.push_back(orRslsInstanceCreate(anotherShader, OR_RSLS_ROLE_SURFACE, nullptr, &in, &r));
            take(r);
            orRslsInstanceRelease(in);
            r = nullptr;
            OrRslsSession *s2 = nullptr;
            OrRslsSessionDesc desc = defaultDesc(nullptr);
            res.statuses.push_back(orRslsSessionCreate(&desc, &s2, &r));
            take(r);
            orRslsSessionDestroy(s2);
            r = nullptr;
            const SBatch b = makeBatch(false);
            const OrRslsBatch cb = toBatch(b);
            std::vector<float> ci(3 * b.numPoints), oi(3 * b.numPoints);
            OrRslsOutputs o;
            std::memset(&o, 0, sizeof(o));
            o.structSize = sizeof(o);
            o.Ci = ci.data();
            o.Oi = oi.data();
            OrRslsEvaluation w;
            std::memset(&w, 0, sizeof(w));
            w.structSize = sizeof(w);
            w.surface = another;
            res.statuses.push_back(orRslsEvaluate(session, &w, &cb, &o, &r));
            take(r);
            r = nullptr;
            OrRslsParameter param;
            std::memset(&param, 0, sizeof(param));
            param.structSize = sizeof(param);
            res.statuses.push_back(orRslsShaderParameter(anotherShader, 0, &param));
            // releases are refused, not performed: the spare handles stay valid
            orRslsInstanceRelease(spare);
            orRslsShaderRelease(spareShader);
            // another thread is not affected
            std::thread t([&] { res.otherThread = orRslsInstanceSetFloats(another, "kind", OR_RSLS_VAR_FLOAT, 1, 0, &v, nullptr); });
            t.join();
        };
        out = evaluateBoth(session, outer, nullptr, batch);
        host.inCallback = nullptr;
    }

    void reentry() {
        // the five host members, each with the probe that makes the library call it
        const char *const members[] = {"attribute", "matrix", "resolve", "describe", "read"};
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            for (const char *memberName : members) {
                const std::string member = memberName;
                const std::string where = member + f;
                CHost host;
                host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "f", {2.5f}, OR_RSLS_VALUE_FLOAT);
                float m[16], inv[16];
                scaleTranslate(m, 2, 3, 4, 10, 20, 30);
                scaleTranslateInverse(inv, 2, 3, 4, 10, 20, 30);
                host.setMatrix("myspace", m, inv);
                host.paths["viafile"] = "/nonexistent/viafile.png"; // resolveTexture answers a path nobody can open: the engine's substitute follows
                SImage img;
                img.info.structSize = sizeof(img.info);
                img.info.width = 4;
                img.info.height = 4;
                img.info.channels = 3;
                img.info.sampleType = OR_RSLS_SAMPLE_U8;
                img.pixels.assign(4 * 4 * 3, 90);
                host.images["inmemory"] = img;
                OrRslsSession *session = hostSession(&host);
                if (session == nullptr)
                    return;
                const bool texture = member == "resolve" || member == "describe" || member == "read";
                const char *probe = member == "attribute" ? "rsls_probe_attribute" : member == "matrix" ? "rsls_probe_matrix_lit"
                                                                                                        : "rsls_probe_texture";
                SProbe outer(session, probePath(g_probes, probe, fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                SProbe another(session, probePath(g_probes, "rsls_probe_attribute", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                OrRslsShader *spareShader = loadFile(session, probePath(g_probes, "rsls_probe_attribute", fmt), formatOf(fmt));
                OrRslsInstance *spare = nullptr;
                if (spareShader != nullptr)
                    EXPECT(orRslsInstanceCreate(spareShader, OR_RSLS_ROLE_SURFACE, nullptr, &spare, nullptr) == OR_STATUS_OK);
                if (outer.instance == nullptr || another.instance == nullptr || spare == nullptr) {
                    orRslsSessionDestroy(session);
                    return;
                }
                if (member == "attribute") {
                    setString(outer.instance, "name", "f");
                }
                else if (member == "matrix") {
                    setFloat(outer.instance, "which", whichSpace("myspace"));
                }
                else {
                    // describe and read: a name the host holds in memory; resolve: a name it answers a path for (describe says "not held")
                    setString(outer.instance, "name", member == "resolve" ? "viafile" : "inmemory");
                }
                SReentryResult res;
                SOut out;
                reentryRun(fmt, member, host, session, outer.instance, another.instance, another.shader, spare, spareShader, out, res, texture ? makeBatch(true) : pointSet());
                EXPECT_MSG(out.status == OR_STATUS_OK, "the outer evaluation did not continue (" << where << "): " << recordsText(out.records));
                EXPECT_MSG(res.entered, "the host's " << member << " callback never ran (" << where << ")");
                EXPECT_MSG(res.statuses.size() == 6, "the callback did not make its calls (" << where << ")");
                for (OrStatus st : res.statuses)
                    EXPECT_MSG(st == OR_STATUS_ERROR, "a call from the " << member << " callback returned " << (int)st << " (" << where << ")");
                EXPECT_MSG(res.innerRecords + countRecords(out.records, "callback") >= 5, "the refusals left " << res.innerRecords + countRecords(out.records, "callback") << " records naming the callback (" << where << ")");
                EXPECT_MSG(res.otherThread == OR_STATUS_OK, "a call on another thread was refused (" << where << ")");
                if (member == "attribute") {
                    const float want[3] = {1, 2.5f, 0};
                    EXPECT_MSG(allPoints(out, want), "the outer result is not the host's value (" << where << ")");
                }
                else if (member == "matrix") {
                    const float want[3] = {12, 26, 42};
                    EXPECT_MSG(allPoints(out, want, nullptr, 1e-5f), "the outer result is not the host's matrix applied (" << where << ")");
                }
                // the handles the callback tried to release are still there
                setString(spare, "name", "f");
                const SOut again = evaluateBoth(session, spare, nullptr, pointSet());
                EXPECT_MSG(again.status == OR_STATUS_OK, "a handle released inside a callback is gone (" << where << ")");
                orRslsInstanceRelease(spare);
                orRslsShaderRelease(spareShader);
                orRslsSessionDestroy(session);
            }
        }
    }

    // ---- a host callback that throws ---------------------------------------------------------------------------------------------------

    void throws() {
        for (uint8_t fmt : formats()) {
            const std::string f = fmt == 2 ? " .slo" : " .rslo";
            // getAttribute: answered as unavailable, the destination untouched, one SERVICE record; the evaluation is OK
            {
                CHost host;
                host.setFloats(OR_RSLS_SCOPE_ATTRIBUTE, "f", {2.5f}, OR_RSLS_VALUE_FLOAT);
                host.throwIn.insert("attribute");
                OrRslsSession *session = hostSession(&host);
                if (session == nullptr)
                    return;
                SProbe p(session, probePath(g_probes, "rsls_probe_attribute", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                if (p.instance != nullptr) {
                    setString(p.instance, "name", "f");
                    const SOut out = evaluateBoth(session, p.instance, nullptr, pointSet());
                    EXPECT_MSG(out.status == OR_STATUS_OK, "a throwing getAttribute failed the evaluation" << f << ": " << recordsText(out.records));
                    const float untouched[3] = {0, -5, 0};
                    EXPECT_MSG(allPoints(out, untouched), "a throwing getAttribute left the destination changed" << f);
                    size_t service = 0;
                    for (const rslstest::SRecord &r : out.records)
                        if (r.category == OR_RSLS_CAT_SERVICE && r.message.find("threw") != std::string::npos)
                            ++service;
                    EXPECT_MSG(service >= 1, "a throwing getAttribute left no OR_RSLS_CAT_SERVICE record" << f);
                    EXPECT_MSG(host.count("attribute") >= 1, "the host was not asked" << f);
                }
                orRslsSessionDestroy(session);
            }
            // getMatrix: answered as unavailable, the identity, one SERVICE record
            {
                CHost host;
                float m[16], inv[16];
                scaleTranslate(m, 2, 3, 4, 10, 20, 30);
                scaleTranslateInverse(inv, 2, 3, 4, 10, 20, 30);
                host.setMatrix("myspace", m, inv);
                host.throwIn.insert("matrix");
                OrRslsSession *session = hostSession(&host);
                if (session == nullptr)
                    return;
                SProbe p(session, probePath(g_probes, "rsls_probe_matrix_lit", fmt), formatOf(fmt), OR_RSLS_ROLE_SURFACE);
                if (p.instance != nullptr) {
                    setFloat(p.instance, "which", whichSpace("myspace"));
                    const SOut out = evaluateBoth(session, p.instance, nullptr, pointSet());
                    EXPECT_MSG(out.status == OR_STATUS_OK, "a throwing getMatrix failed the evaluation" << f << ": " << recordsText(out.records));
                    const float identity[3] = {1, 2, 3};
                    EXPECT_MSG(allPoints(out, identity, nullptr, 1e-5f), "a throwing getMatrix did not give the identity" << f);
                    size_t service = 0;
                    for (const rslstest::SRecord &r : out.records)
                        if (r.category == OR_RSLS_CAT_SERVICE && r.message.find("threw") != std::string::npos)
                            ++service;
                    EXPECT_MSG(service >= 1, "a throwing getMatrix left no OR_RSLS_CAT_SERVICE record" << f);
                }
                orRslsSessionDestroy(session);
            }
        }
    }

} // namespace

int main(int argc, char **argv) {
    initFailStream();
    if (argc < 2) {
        fprintf(failStream(), "usage: rslshade_test_services <attribute|option|rendererinfo|matrix|matrixmotion|message|shadername|mismatch|reentry> --probes=<dir> --shaders=<dir>\n");
        return 2;
    }
    const std::string mode = argv[1];
    g_probes = argValue(argc, argv, "probes");
    g_shaders = argValue(argc, argv, "shaders");
    if (mode == "attribute") {
        scopeFamily(OR_RSLS_SCOPE_ATTRIBUTE, "rsls_probe_attribute");
    }
    else if (mode == "option") {
        scopeFamily(OR_RSLS_SCOPE_OPTION, "rsls_probe_option");
    }
    else if (mode == "rendererinfo") {
        scopeFamily(OR_RSLS_SCOPE_RENDERERINFO, "rsls_probe_rendererinfo");
    }
    else if (mode == "matrix")
        matrix();
    else if (mode == "matrixmotion")
        matrixMotion();
    else if (mode == "message")
        message();
    else if (mode == "shadername")
        shadername();
    else if (mode == "mismatch")
        mismatch();
    else if (mode == "reentry")
        reentry();
    else if (mode == "throws")
        throws();
    else {
        fprintf(failStream(), "unknown mode %s\n", mode.c_str());
        return 2;
    }
    return finish(mode.c_str());
}
