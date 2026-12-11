// Spec 052 (libRSLShade) the parity oracle (research R11, tasks T090): the shading engine driven DIRECTLY, the way a hider drives it, with
// nothing of the library's facade in between. It is the "same batch through the engine alone" that Shade_EngineParity and the other parity
// tests compare the facade with. It differs from the facade in exactly the parts under test (the public API, the buffer route, `adopt`) and
// never in the engine:
//
//   1. a ShadingSystem, the PATH route (`find` over a resolver on the shader directories), then `bind` with the shader's defaults: the
//      backend's init runs, which the standalone harness of tests/shading_contract never does (research R11);
//   2. a CShadingContext whose services are the contract double (installed as the default services, as tests/shading_contract does), answering what the facade's
//      adapter answers: the standard globals, a maximum grid size of 256, the named spaces as identity;
//   3. the batch (oracle/parity_support.h) written into the context's varyings and an IPointSource, then shade(ShaderGlobals, source):
//      rayType Camera, hit mode Shade, pass Full for a surface and DisplaceOnly for a displacement, a Grid or a PointSet.
//
// The presence protocol is the engine's own (data-model.md, "Presence"): a primitive's sample() clears, from the `parameters` reference it is
// given, the bits of what it supplies (patches.cpp, polygons.cpp: P, dPdu, dPdv, Ng, dPdtime and the primitive variables it has), shade() ORs the
// shaders' used parameters in before it samples, and complete() then fills only the bits still set (S, T, Cs, Os, and N from Ng). So the source
// below clears the bit of every field the batch supplies and leaves the others to the engine:
//
//   P, dPdu, dPdv, dPdtime   always supplied (zero when the batch leaves one out: the engine has no fill for them)
//   N, Ng     the batch's own when it gives them (both: both seen as given); only N given: Ng = N; only Ng given: N is derived from it by
//             complete(); neither: Ng is zero and N is (0, 1, 0), the engine's degenerate-normal rule
//   s, t      given: the batch's, and the bit is cleared; absent: the engine fills s = u, t = v (the attributes' own mapping)
//   Cs, Os    given: the batch's; absent: the attributes' own colour and opacity, (1, 1, 1) by default
//   u, v, time  the producer's, written before shade(): the batch's; absent: u and v are the point's position in a grid,
//             i % gridU / (gridU - 1) and i / gridU / (gridV - 1) (0 for a dimension of 1) and 0 for a point set; time is 0
//   I, du, dv given: the batch's, written before shade() and named by providedParameters() (E9), so shade() leaves them alone; absent:
//             the engine's own, I = P at ray depth 0 and, on a grid, the du and dv of the footprint rule; a point set has no du and dv of its
//             own: 0
//   sampleKey mix(seed, batchId, point index), the engine's mixer (research R12); the batch key is mix(seed, batchId)
//
// Usage: engine_oracle --shaders=<dir[:dir]> --out=<file> [--masks] [--only=a,b] [--types=surface,displacement] [--formats=rslo,slo]
//                      [--shapes=grid,set] [--paramsets=default,nondefault] [--omit=<mask>] [--tag=<n>] [--set=<name>=<float>]
// Each shader x format runs in a child process: an engine crash on a shader in this bare harness is a record with status "crashed", never the
// end of the oracle. The records go to <file> (oracle_format.h), in shader, format, shape, parameter-set order.
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "RSLShade.h"
#include "common/memory.h"
#include "common/sampling.h"
#include "contract_services.h"
#include "libshader/shading/pointSource.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shaderBackend.h"
#include "libshader/shading/shaderGlobals.h"
#include "libshader/shading/shaderRefs.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/shadingSystem.h"
#include "loader_support.h"
#include "oracle/oracle_format.h"
#include "oracle/parity_support.h"
#include "ri/state/attributes.h"
#include "ri/state/declarations.h"
#include "ri/state/xform.h"
#include "ri/texture/textureResolver.h"
#include "ri/texture/textureSystem.h"

using namespace openrender::shading;
using namespace rslsparity;

namespace {

    // texture() reads <dir>/<name>: what a host's resolveTexture gives the library when it answers that path
    class CDirTextureResolver final : public CTextureFileResolver {
        public:
            explicit CDirTextureResolver(std::string d) : dir(std::move(d)) {}
            int locate(char *result, const char *name) const override {
                const std::string path = dir + "/" + name;
                if (!std::ifstream(path).good())
                    return FALSE;
                strncpy(result, path.c_str(), OS_MAX_PATH_LENGTH - 1);
                result[OS_MAX_PATH_LENGTH - 1] = '\0';
                return TRUE;
            }
            std::string dir;
    };

    // The bind host: instance keys 1, 2, 3 ... (the facade's own rule is its business: no shader of the corpus draws from its key unless it
    // calls random() and then the parity of that draw is the facade's to match: see research R12)
    class COracleHost : public IShaderBindHost {
        public:
            uint64_t takeInstanceKey() override { return next++; }
            void registerLight(CShaderInstance *) override {}
            uint64_t next = 1;
    };

    // The primitive: a batch of points, with the presence protocol above
    class CBatchSource final : public IPointSource {
        public:
            CBatchSource(const CAttributes *a, const SBatch &b) : attrs(a), batch(b) {
                if (!b.I.empty())
                    provided |= PARAMETER_I;
                if (!b.du.empty())
                    provided |= PARAMETER_DU;
                if (!b.dv.empty())
                    provided |= PARAMETER_DV;
            }
            const CAttributes *attributes() const override { return attrs; }
            uint64_t stableId() const override { return 1; }
            const CSurface *surface() const override { return nullptr; }
            unsigned int requestedParameters() const override { return PARAMETER_P | PARAMETER_N | PARAMETER_NG | PARAMETER_DPDU | PARAMETER_DPDV; }
            unsigned int providedParameters() const override { return provided; }

            void sample(int start, int count, float **varying, float ***, unsigned int &parameters) const override {
                for (int i = start; i < start + count; ++i) {
                    float p[3] = {batch.P[3 * i], batch.P[3 * i + 1], batch.P[3 * i + 2]};
                    memcpy(varying[VARIABLE_P] + 3 * i, p, sizeof(p));
                    memcpy(varying[VARIABLE_PS] + 3 * i, p, sizeof(p));
                    float ng[3] = {0, 0, 0}, n[3] = {0, 0, 0};
                    if (!batch.Ng.empty())
                        memcpy(ng, &batch.Ng[3 * i], sizeof(ng));
                    if (!batch.N.empty()) {
                        memcpy(n, &batch.N[3 * i], sizeof(n));
                        if (batch.Ng.empty())
                            memcpy(ng, n, sizeof(ng));
                    }
                    else
                        memcpy(n, ng, sizeof(n));
                    memcpy(varying[VARIABLE_NG] + 3 * i, ng, sizeof(ng));
                    memcpy(varying[VARIABLE_N] + 3 * i, n, sizeof(n));
                    copy3(varying[VARIABLE_DPDU] + 3 * i, batch.dPdu, i);
                    copy3(varying[VARIABLE_DPDV] + 3 * i, batch.dPdv, i);
                    copy3(varying[VARIABLE_DPDTIME] + 3 * i, batch.dPdtime, i);
                    if (!batch.s.empty())
                        varying[VARIABLE_S][i] = batch.s[i];
                    if (!batch.t.empty())
                        varying[VARIABLE_T][i] = batch.t[i];
                    if (!batch.Cs.empty())
                        memcpy(varying[VARIABLE_CS] + 3 * i, &batch.Cs[3 * i], 3 * sizeof(float));
                    if (!batch.Os.empty())
                        memcpy(varying[VARIABLE_OS] + 3 * i, &batch.Os[3 * i], 3 * sizeof(float));
                }
                // what this source supplies is no longer the engine's to fill
                parameters &= ~(PARAMETER_P | PARAMETER_DPDU | PARAMETER_DPDV | PARAMETER_DPDTIME);
                if (!batch.N.empty())
                    parameters &= ~PARAMETER_N; // N and Ng (both bits)
                else if (!batch.Ng.empty())
                    parameters &= ~PARAMETER_NG; // N stays set: complete() derives it from Ng
                if (!batch.s.empty())
                    parameters &= ~PARAMETER_S;
                if (!batch.t.empty())
                    parameters &= ~PARAMETER_T;
                if (!batch.Cs.empty())
                    parameters &= ~PARAMETER_CS;
                if (!batch.Os.empty())
                    parameters &= ~PARAMETER_OS;
            }
            void interpolate(int, float **, float ***) const override {}

            float resolvedU(int i) const {
                if (!batch.u.empty())
                    return batch.u[i];
                return batch.grid && batch.gridU > 1 ? (float)((uint32_t)i % batch.gridU) / (float)(batch.gridU - 1) : 0.0f;
            }
            float resolvedV(int i) const {
                if (!batch.v.empty())
                    return batch.v[i];
                return batch.grid && batch.gridV > 1 ? (float)((uint32_t)i / batch.gridU) / (float)(batch.gridV - 1) : 0.0f;
            }

        private:
            static void copy3(float *dst, const std::vector<float> &src, int i, float fill = 0.0f) {
                if (src.empty()) {
                    dst[0] = dst[1] = dst[2] = fill;
                    return;
                }
                memcpy(dst, &src[3 * i], 3 * sizeof(float));
            }
            const CAttributes *attrs;
            const SBatch &batch;
            unsigned int provided = 0;
    };

    std::vector<std::string> splitList(const std::string &s, char sep) {
        std::vector<std::string> out;
        std::stringstream ss(s);
        std::string item;
        while (std::getline(ss, item, sep))
            if (!item.empty())
                out.push_back(item);
        return out;
    }

    // A light of a scene: `shader@format[,name=v1:v2:v3][,name=s:text]` (floats, or a string after `s:`), added in the order given
    struct SLightSpec {
            std::string shader, format;
            std::vector<std::pair<std::string, std::vector<float>>> floats;
            std::vector<std::pair<std::string, std::string>> strings;
            std::vector<float> xform; // 16 floats: the light's "shader" space (`from`), empty = identity
    };

    SLightSpec parseLightSpec(const std::string &text) {
        SLightSpec spec;
        std::stringstream ss(text);
        std::string item;
        bool first = true;
        while (std::getline(ss, item, ',')) {
            if (first) {
                const size_t at = item.find('@');
                spec.shader = item.substr(0, at);
                spec.format = at == std::string::npos ? "rslo" : item.substr(at + 1);
                first = false;
                continue;
            }
            const size_t eq = item.find('=');
            if (eq == std::string::npos)
                continue;
            const std::string name = item.substr(0, eq), value = item.substr(eq + 1);
            if (value.compare(0, 2, "s:") == 0) {
                spec.strings.emplace_back(name, value.substr(2));
                continue;
            }
            std::vector<float> v;
            std::stringstream vs(value);
            std::string num;
            while (std::getline(vs, num, ':'))
                v.push_back((float)atof(num.c_str()));
            if (name == "xform")
                spec.xform = v;
            else
                spec.floats.emplace_back(name, v);
        }
        return spec;
    }

    struct SOptions {
            std::vector<std::string> dirs, only;
            std::string out;
            std::set<std::string> types = {"surface", "displacement"};
            std::vector<std::string> formats = {"rslo", "slo"};
            std::vector<std::string> shapes = {"grid", "set"};
            std::vector<std::string> paramSets = {"default", "nondefault"};
            uint32_t omit = 0, tag = 0;
            bool masks = false; // print the attributes' used-parameter mask of each shader (a diagnostic, not a record)
            std::vector<std::pair<std::string, float>> sets;
            std::vector<std::pair<std::string, std::string>> strings; // --string=name=value: a string parameter set
            std::string textureDir;                                   // --texture-dir=<dir>: texture() reads <dir>/<name> through a texture system of the engine's
            std::vector<SLightSpec> lights;                           // --light=<spec>: the lights bound to a surface case, in order (Phase 9)
            std::vector<std::string> outputs;                         // --outputs=a,b: output parameters of the surface read after the run, appended to the record's data
            std::string probeDir;                                     // --probe-dir=<dir>: where rsls_lightprobe.rslo is (a light shader is run alone through it)
            std::vector<float> lightXform;                            // --xform=<16 floats, ':'-separated>: the "shader" space of the light run alone
    };

    struct SChildResult {
            std::vector<SOracleEntry> entries;
    };

    // A light's transform as the library's BindOptions.from makes it: `from` as given and `to` its inverse (common/algebra.h's invertm)
    void setXform(CXform *x, const std::vector<float> &m) {
        if (m.size() != 16)
            return;
        memcpy(x->from, m.data(), 16 * sizeof(float));
        invertm(x->to, x->from);
    }

    // The directory (of the oracle's list) that holds <name>.<ext>
    std::string findDir(const std::vector<std::string> &dirs, const std::string &name, const std::string &ext) {
        for (const std::string &d : dirs)
            if (std::ifstream(d + "/" + name + "." + ext).good())
                return d;
        return dirs.empty() ? std::string() : dirs.front();
    }

    // Writes a spec's values into an instance the way a statement's parameter list would, then makes its categories (gotcha 40: after the parameters)
    void applyLightSpec(CShaderInstance *inst, const SLightSpec &spec) {
        // the engine's parameter-list rule, as the library applies a value (api/instance.cpp applyValue): a point, vector or normal goes through the
        // instance's transform, a colour and a float are copied
        for (const auto &kv : spec.floats) {
            const char *nm = kv.first.c_str();
            const void *vals = kv.second.data();
            inst->setParameters(1, &nm, &vals);
        }
        for (const auto &kv : spec.strings) {
            const char *nm = kv.first.c_str();
            const char *text = kv.second.c_str();
            const void *vals = &text;
            inst->setParameters(1, &nm, &vals);
        }
        inst->createCategories();
    }

    // The values of an output parameter of the surface, per point (a uniform one is repeated for every point); empty when the instance has none of that name
    std::vector<float> readOutput(CShaderInstance *inst, CShadingState *ss, const std::string &name, int n, int &channels) {
        std::vector<float> out;
        CVariable *cv = nullptr;
        int global = -1;
        float scratch[64];
        channels = 0;
        if (inst->getParameter(name.c_str(), scratch, &cv, &global) == FALSE || cv == nullptr)
            return out;
        const float *src = ss->locals[ACCESSOR_SURFACE][cv->entry];
        channels = cv->numFloats;
        const bool perPoint = cv->container != CONTAINER_UNIFORM && cv->container != CONTAINER_CONSTANT;
        out.resize((size_t)n * (size_t)channels);
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < channels; ++c)
                out[(size_t)i * channels + c] = perPoint ? src[(size_t)i * channels + c] : src[c];
        return out;
    }

    // One shader x format: every shape and parameter set. Runs in the child process.
    void runShader(const SOptions &opt, const std::string &dir, const std::string &name, const std::string &format, std::vector<SOracleEntry> &out) {
        CContractServices svc;
        svc.maxGridSizeValue = 256;
        // what the library's adapter answers by default (RSLShade.h, OrRslsPreviewSettings): a camera whose pixel is 1/256 of the image plane, clipping at
        // the engine's epsilon and infinity, a world bound of (-1, -1, -1) to (1, 1, 1)
        svc.dxdPixelValue = 1.0f / 256.0f;
        svc.imagePlaneValue = 1.0f;
        svc.clipMinValue = C_EPSILON;
        svc.clipMaxValue = C_INFINITY;
        for (int k = 0; k < 3; ++k) {
            svc.bmin[k] = -1.0f;
            svc.bmax[k] = 1.0f;
        }
        // the variables the renderer declares, with their usage markers (the double's own table has none: an .rslo shader's used-parameter mask
        // would be empty and complete() would fill nothing)
        // a batch with no object matrix has the identity for its "object" system (RSLShade.h, OrRslsBatch.objectToCamera)
        svc.objectIdentity = true;
        svc.setMatrix("object", COORDINATE_OBJECT);
        svc.retrieveHook = [](const char *variable) { return CDeclarations::find(variable); };
        // the instances' own "shader" and "light" spaces, and "current" at bind time, as the library's adapter answers them (adapter/shadeServices.cpp): the
        // transform an instance was bound with, and its shutter-close key
        svc.matrixHook = [](const MatrixRequest &r, MatrixAnswer &a) {
            const CShaderInstance *owner = nullptr;
            ECoordinateSystem kind = COORDINATE_SHADER;
            if (strcmp(r.name, "shader") == 0 && r.shader) {
                owner = static_cast<const CShaderInstance *>(r.shader.ptr);
                kind = COORDINATE_SHADER;
            }
            else if (strcmp(r.name, "light") == 0 && r.light) {
                owner = static_cast<const CShaderInstance *>(r.light.ptr);
                kind = COORDINATE_LIGHT;
            }
            else if (strcmp(r.name, "current") == 0 && r.phase == EMatrixPhase::Bind && r.shader) {
                owner = static_cast<const CShaderInstance *>(r.shader.ptr);
                kind = COORDINATE_CURRENT;
            }
            if (owner == nullptr || owner->xform == nullptr)
                return false;
            a.status = EQueryStatus::Found;
            a.kind = kind;
            a.from = owner->xform->from;
            a.to = owner->xform->to;
            if (owner->xform->next != nullptr) {
                a.from1 = owner->xform->next->from;
                a.to1 = owner->xform->next->to;
            }
            return true;
        };
        loadertest::registerStandardSpaces(svc);
        if (globalArena.top == nullptr)
            globalArena.init();
        // a texture system of the engine's own, over the directory, when the run asks for one (the library's: one per session, same settings)
        static CDirTextureResolver *textureResolver = nullptr;
        if (!opt.textureDir.empty()) {
            textureResolver = new CDirTextureResolver(opt.textureDir);
            CTextureSystemSettings ts;
            memset(&ts, 0, sizeof(ts));
            ts.numThreads = 1;
            ts.maxMemory = 64 << 20;
            ts.resolver = textureResolver;
            ts.diskCacheEnabled = false;
            ts.diskCacheDirectory = nullptr;
            identitym(ts.toWorld);
            ts.loadMutex = nullptr;
            svc.textureSystemValue = createTextureSystem(ts);
        }
        CShadingContext::setDefaultServices(&svc);
        CShadingContext ctx(0);
        ctx.updateState();

        ShadingSystem system;
        loadertest::CDirResolver resolver(dir);
        const ShaderRequest find = {name.c_str(), kAnyShaderType, format.c_str(), nullptr, &resolver};
        CShader *desc = system.find(find);
        SOracleRecord base;
        memset(&base, 0, sizeof(base));
        snprintf(base.name, sizeof(base.name), "%s", name.c_str());
        base.format = format == "slo" ? 2 : 1;
        base.tag = opt.tag;
        if (desc == nullptr) {
            base.status = kOracleLoadFailed;
            SOracleEntry e;
            e.record = base;
            out.push_back(e);
            return;
        }
        const int typeBit = desc->type == SL_SURFACE ? 1 : desc->type == SL_DISPLACEMENT ? 2
                                                       : desc->type == SL_LIGHTSOURCE    ? 4
                                                                                         : 0;
        base.type = (uint8_t)typeBit;
        const char *typeName = typeBit == 1 ? "surface" : typeBit == 2 ? "displacement"
                                                      : typeBit == 4   ? "light"
                                                                       : "other";
        if (opt.types.count(typeName) == 0)
            return;

        for (const std::string &shape : opt.shapes) {
            for (const std::string &set : opt.paramSets) {
                // a fresh binding per case: the parameters of one case never leak into the next
                CAttributes *attrs = new CAttributes();
                CXform *xform = new CXform();
                xform->attach();
                if (desc->type == SL_LIGHTSOURCE)
                    setXform(xform, !opt.lights.empty() && opt.lights[0].xform.size() == 16 ? opt.lights[0].xform : opt.lightXform);
                COracleHost host;
                CShaderInstance *inst = system.bind({name.c_str(), desc->type, format.c_str(), nullptr, &resolver}, attrs, xform, host);
                SOracleRecord rec = base;
                rec.shape = shape == "grid" ? 1 : 2;
                rec.paramSet = set == "nondefault" ? 1 : 0;
                SOracleEntry entry;
                if (inst == nullptr) {
                    rec.status = kOracleLoadFailed;
                    entry.record = rec;
                    out.push_back(entry);
                    continue;
                }
                // the non-default values, then the command line's own
                for (CVariable *v = inst->parameters; v != nullptr; v = v->next) {
                    if (v->storage != STORAGE_PARAMETER || v->defaultValue == nullptr)
                        continue;
                    SParam p;
                    p.name = v->name;
                    p.kind = v->type == TYPE_FLOAT ? kParamFloat : v->type == TYPE_COLOR ? kParamColor
                                                                                         : kParamOther;
                    p.arraySize = v->numItems > 1 ? (uint32_t)v->numItems : 0u;
                    p.output = false;
                    std::vector<float> values;
                    if (rec.paramSet == 1)
                        values = nonDefaultValues(p);
                    for (const auto &kv : opt.sets)
                        if (kv.first == p.name && p.kind == kParamFloat)
                            values.assign(1, kv.second);
                    if (!values.empty())
                        memcpy(v->defaultValue, values.data(), values.size() * sizeof(float));
                }
                for (const auto &kv : opt.strings) {
                    const char *nm = kv.first.c_str();
                    const char *text = kv.second.c_str();
                    const void *vals = &text;
                    inst->setParameters(1, &nm, &vals);
                }
                CShaderInstance *probe = nullptr;
                if (desc->type == SL_SURFACE)
                    attrs->bindSurface(ShaderGroupRef::retain(inst));
                else if (desc->type == SL_DISPLACEMENT)
                    attrs->bindDisplacement(ShaderGroupRef::retain(inst));
                else if (desc->type == SL_LIGHTSOURCE) {
                    // a light alone: the embedded probe surface over a one-light scene (research R14)
                    loadertest::CDirResolver probeResolver(opt.probeDir);
                    CXform *probeXform = new CXform();
                    probeXform->attach();
                    probe = system.bind({"rsls_lightprobe", SL_SURFACE, "rslo", nullptr, &probeResolver}, attrs, probeXform, host);
                    if (probe == nullptr) {
                        rec.status = kOracleLoadFailed;
                        entry.record = rec;
                        out.push_back(entry);
                        continue;
                    }
                    // the light's own values: the first --light spec (its floats and strings, then the categories), as a statement's parameter list is applied
                    if (!opt.lights.empty())
                        applyLightSpec(inst, opt.lights[0]);
                    inst->createCategories();
                    attrs->addLight(inst);
                    attrs->bindSurface(ShaderGroupRef::retain(probe));
                }
                // the scene of a surface case: its lights, in the order given
                if (desc->type == SL_SURFACE)
                    for (const SLightSpec &spec : opt.lights) {
                        const std::string lightDir = findDir(opt.dirs, spec.shader, spec.format);
                        loadertest::CDirResolver lightResolver(lightDir);
                        CXform *lightXform = new CXform();
                        lightXform->attach();
                        setXform(lightXform, spec.xform);
                        CShaderInstance *light = system.bind({spec.shader.c_str(), SL_LIGHTSOURCE, spec.format.c_str(), nullptr, &lightResolver}, attrs, lightXform, host);
                        if (light == nullptr) {
                            fprintf(stderr, "engine_oracle: light %s@%s did not bind\n", spec.shader.c_str(), spec.format.c_str());
                            continue;
                        }
                        applyLightSpec(light, spec);
                        attrs->addLight(light);
                    }

                if (opt.masks && shape == opt.shapes.front() && set == opt.paramSets.front()) {
                    printf("mask %s %s 0x%08x\n", name.c_str(), format.c_str(), attrs->usedParameters);
                    fflush(stdout);
                }
                const SBatch batch = makeBatch(shape == "grid", opt.omit);
                const int n = (int)batch.numPoints;
                CShadingState *ss = ctx.currentShadingState;
                // what a producer writes before shade() (shaderGlobals.h): u, v, du, dv, time and I
                CBatchSource source(attrs, batch);
                for (int i = 0; i < n; ++i) {
                    ss->varying[VARIABLE_U][i] = source.resolvedU(i);
                    ss->varying[VARIABLE_V][i] = source.resolvedV(i);
                    // du, dv and I are the producer's only when the batch gives them (named by providedParameters()); a point set has no du
                    // and dv of its own, so they are zero there
                    if (!batch.du.empty())
                        ss->varying[VARIABLE_DU][i] = batch.du[i];
                    else if (!batch.grid)
                        ss->varying[VARIABLE_DU][i] = 0.0f;
                    if (!batch.dv.empty())
                        ss->varying[VARIABLE_DV][i] = batch.dv[i];
                    else if (!batch.grid)
                        ss->varying[VARIABLE_DV][i] = 0.0f;
                    ss->varying[VARIABLE_TIME][i] = batch.time.empty() ? 0.0f : batch.time[i];
                    if (!batch.I.empty())
                        memcpy(ss->varying[VARIABLE_I] + 3 * i, &batch.I[3 * i], 3 * sizeof(float));
                    // the sample identities (research R12): the caller's, else mix(seed, batchId, index)
                    openrender::sampling::SampleKey key;
                    memset(&key, 0, sizeof(key));
                    key.full = key.path = batch.sampleKey.empty() ? openrender::sampling::detail::mix(batch.seed, batch.batchId, (uint64_t)i) : batch.sampleKey[i];
                    key.pixelSampleIndex = -1; // a key of the cell kind, as the batch key is: drawSubstream() uses `full`, not a ray's `path`
                    key.kind = static_cast<uint8_t>(openrender::sampling::SampleKind::Cell);
                    ss->pointKeys[i] = key;
                }
                ss->batchKey = openrender::sampling::detail::mix(batch.seed, batch.batchId);
                ss->pointKeysFromRays = TRUE;

                ShaderGlobals g;
                g.numPoints = n;
                g.shape = batch.grid ? BatchShape::Grid : BatchShape::PointSet;
                g.gridU = batch.grid ? (int)batch.gridU : n; // a point set: n by 1
                g.gridV = batch.grid ? (int)batch.gridV : 1;
                g.rayType = RayType::Camera;
                g.hitMode = HitMode::Shade;
                g.pass = desc->type == SL_DISPLACEMENT ? ShadingPass::DisplaceOnly : ShadingPass::Full;
                g.shutterOpen = 0.0f;
                g.dtime = 1.0f;
                ctx.shade(g, source);
                ss->pointKeysFromRays = FALSE;

                rec.numPoints = (uint32_t)n;
                if (desc->type == SL_LIGHTSOURCE) {
                    // L, Cl, Ol of the light alone, from the probe's outputs (the rule of the library: where the probe's illuminance ran, the light's own values;
                    // where it did not, the light is an ambient one: L = 0, Cl = ambient(), Ol = 1)
                    int ch = 0;
                    const std::vector<float> ran = readOutput(probe, ss, "ran", n, ch), cl = readOutput(probe, ss, "outCl", n, ch), ol = readOutput(probe, ss, "outOl", n, ch),
                                             lv = readOutput(probe, ss, "outL", n, ch), amb = readOutput(probe, ss, "outAmbient", n, ch);
                    std::vector<float> L(3 * n, 0.0f), Cl(3 * n, 0.0f), Ol(3 * n, 1.0f);
                    if (ran.size() == (size_t)n && cl.size() == (size_t)3 * n && ol.size() == (size_t)3 * n && lv.size() == (size_t)3 * n && amb.size() == (size_t)3 * n)
                        for (int i = 0; i < n; ++i)
                            for (int c = 0; c < 3; ++c) {
                                const bool lit = ran[i] != 0.0f;
                                L[3 * i + c] = lit ? lv[3 * i + c] : 0.0f;
                                Cl[3 * i + c] = lit ? cl[3 * i + c] : amb[3 * i + c];
                                Ol[3 * i + c] = lit ? ol[3 * i + c] : 1.0f;
                            }
                    else
                        rec.status = kOracleCrashed; // the probe's outputs could not be read: the record says so
                    entry.data = L;
                    entry.data.insert(entry.data.end(), Cl.begin(), Cl.end());
                    entry.data.insert(entry.data.end(), Ol.begin(), Ol.end());
                }
                else {
                    const float *first = desc->type == SL_DISPLACEMENT ? ss->varying[VARIABLE_P] : ss->varying[VARIABLE_CI];
                    const float *second = desc->type == SL_DISPLACEMENT ? ss->varying[VARIABLE_N] : ss->varying[VARIABLE_OI];
                    entry.data.assign(first, first + 3 * n);
                    entry.data.insert(entry.data.end(), second, second + 3 * n);
                    // the named outputs of the surface, in the order asked, each n x channels floats
                    if (desc->type == SL_SURFACE)
                        for (const std::string &o : opt.outputs) {
                            int ch = 0;
                            const std::vector<float> v = readOutput(inst, ss, o, n, ch);
                            entry.data.insert(entry.data.end(), v.begin(), v.end());
                        }
                }
                rec.numFloats = (uint32_t)entry.data.size();
                entry.record = rec;
                out.push_back(entry);
            }
        }
    }

    // Child: runs one shader x format and writes its records to the pipe
    int childMain(const SOptions &opt, const std::string &dir, const std::string &name, const std::string &format, int fd) {
        std::vector<SOracleEntry> entries;
        runShader(opt, dir, name, format, entries);
        FILE *f = fdopen(fd, "wb");
        for (const SOracleEntry &e : entries) {
            fwrite(&e.record, sizeof(e.record), 1, f);
            if (!e.data.empty())
                fwrite(e.data.data(), sizeof(float), e.data.size(), f);
        }
        fclose(f);
        return 0;
    }

} // namespace

int main(int argc, char **argv) {
    SOptions opt;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto value = [&](const char *key) -> const char * {
            const std::string k = std::string("--") + key + "=";
            return a.compare(0, k.size(), k) == 0 ? argv[i] + k.size() : nullptr;
        };
        if (const char *v = value("shaders"))
            opt.dirs = splitList(v, ':');
        else if (const char *v = value("out"))
            opt.out = v;
        else if (const char *v = value("only"))
            opt.only = splitList(v, ',');
        else if (const char *v = value("types")) {
            const auto l = splitList(v, ',');
            opt.types = std::set<std::string>(l.begin(), l.end());
        }
        else if (const char *v = value("formats"))
            opt.formats = splitList(v, ',');
        else if (const char *v = value("shapes"))
            opt.shapes = splitList(v, ',');
        else if (const char *v = value("paramsets"))
            opt.paramSets = splitList(v, ',');
        else if (const char *v = value("string")) {
            const std::string t = v;
            const size_t eq = t.find('=');
            if (eq != std::string::npos)
                opt.strings.emplace_back(t.substr(0, eq), t.substr(eq + 1));
        }
        else if (const char *v = value("texture-dir"))
            opt.textureDir = v;
        else if (const char *v = value("light"))
            opt.lights.push_back(parseLightSpec(v));
        else if (const char *v = value("outputs"))
            opt.outputs = splitList(v, ',');
        else if (const char *v = value("probe-dir"))
            opt.probeDir = v;
        else if (const char *v = value("xform")) {
            std::stringstream xs(v);
            std::string num;
            while (std::getline(xs, num, ':'))
                opt.lightXform.push_back((float)atof(num.c_str()));
        }
        else if (a == "--masks")
            opt.masks = true;
        else if (const char *v = value("omit"))
            opt.omit = (uint32_t)strtoul(v, nullptr, 0);
        else if (const char *v = value("tag"))
            opt.tag = (uint32_t)strtoul(v, nullptr, 0);
        else if (const char *v = value("set")) {
            const std::string s = v;
            const size_t eq = s.find('=');
            if (eq != std::string::npos)
                opt.sets.emplace_back(s.substr(0, eq), (float)atof(s.c_str() + eq + 1));
        }
        else {
            fprintf(stderr, "engine_oracle: unknown argument %s\n", a.c_str());
            return 2;
        }
    }
    if (opt.dirs.empty() || opt.out.empty()) {
        fprintf(stderr, "usage: engine_oracle --shaders=<dir[:dir]> --out=<file> [options]\n");
        return 2;
    }

    // the process state the engine needs and a program with no renderer has to make for itself: what a session of the library takes
    OrRslsSessionDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.structSize = sizeof(desc);
    desc.apiVersion = OR_RSLS_API_VERSION;
    OrRslsSession *session = nullptr;
    if (orRslsSessionCreate(&desc, &session, nullptr) != OR_STATUS_OK) {
        fprintf(stderr, "engine_oracle: the process state could not be set up\n");
        return 2;
    }

    // the corpus: every compiled shader of the directories, by name, in name order
    std::map<std::string, std::string> corpus; // name -> directory (the first directory that has it)
    for (const std::string &dir : opt.dirs)
        for (const loadertest::SShaderFile &f : loadertest::listShaders(dir, ".rslo"))
            if (corpus.count(f.name) == 0)
                corpus[f.name] = dir;
    // a shader of the directory that has only a .slo is outside the corpus: every shader is compiled to both formats by the build
    if (!opt.only.empty()) {
        std::map<std::string, std::string> filtered;
        for (const std::string &n : opt.only)
            if (corpus.count(n) != 0)
                filtered[n] = corpus[n];
            else
                fprintf(stderr, "engine_oracle: %s is not in the corpus\n", n.c_str());
        corpus = filtered;
    }

    std::vector<SOracleEntry> all;
    for (const auto &item : corpus) {
        for (const std::string &format : opt.formats) {
            if (format == "slo" && !std::ifstream(item.second + "/" + item.first + ".slo").good())
                continue;
            if (format == "slo") {
                OrRslsCapabilities caps;
                caps.structSize = sizeof(caps);
                orRslsCapabilities(&caps);
                if (!caps.hasJit)
                    continue;
            }
            int fds[2];
            if (pipe(fds) != 0)
                return 2;
            fflush(stdout);
            fflush(stderr);
            const pid_t pid = fork();
            if (pid == 0) {
                close(fds[0]);
                _exit(childMain(opt, item.second, item.first, format, fds[1]));
            }
            close(fds[1]);
            std::vector<unsigned char> bytes;
            unsigned char buf[65536];
            ssize_t got;
            while ((got = read(fds[0], buf, sizeof(buf))) > 0)
                bytes.insert(bytes.end(), buf, buf + got);
            close(fds[0]);
            int status = 0;
            waitpid(pid, &status, 0);
            const bool exitedOk = WIFEXITED(status) && WEXITSTATUS(status) == 0;
            // parse what the child wrote
            std::vector<SOracleEntry> got_entries;
            size_t at = 0;
            bool complete = exitedOk;
            while (complete && at < bytes.size()) {
                SOracleEntry e;
                if (at + sizeof(e.record) > bytes.size()) {
                    complete = false;
                    break;
                }
                memcpy(&e.record, bytes.data() + at, sizeof(e.record));
                at += sizeof(e.record);
                const size_t need = (size_t)e.record.numFloats * sizeof(float);
                if (at + need > bytes.size()) {
                    complete = false;
                    break;
                }
                e.data.resize(e.record.numFloats);
                if (need != 0)
                    memcpy(e.data.data(), bytes.data() + at, need);
                at += need;
                got_entries.push_back(std::move(e));
            }
            if (complete) {
                for (SOracleEntry &e : got_entries)
                    all.push_back(std::move(e));
            }
            else {
                // the engine crashed on this shader in this harness: one record per case, so the corpus count stays whole
                for (const std::string &shape : opt.shapes)
                    for (const std::string &set : opt.paramSets) {
                        SOracleEntry e;
                        memset(&e.record, 0, sizeof(e.record));
                        snprintf(e.record.name, sizeof(e.record.name), "%s", item.first.c_str());
                        e.record.format = format == "slo" ? 2 : 1;
                        e.record.shape = shape == "grid" ? 1 : 2;
                        e.record.paramSet = set == "nondefault" ? 1 : 0;
                        e.record.status = kOracleCrashed;
                        e.record.tag = opt.tag;
                        all.push_back(std::move(e));
                    }
            }
        }
    }
    orRslsSessionDestroy(session);
    if (!writeOracleFile(opt.out, all)) {
        fprintf(stderr, "engine_oracle: cannot write %s\n", opt.out.c_str());
        return 2;
    }
    size_t ok = 0, crashed = 0, failed = 0;
    for (const SOracleEntry &e : all)
        (e.record.status == kOracleOk ? ok : e.record.status == kOracleCrashed ? crashed
                                                                               : failed)++;
    printf("engine_oracle: %zu records (%zu ok, %zu crashed, %zu load failed) -> %s\n", all.size(), ok, crashed, failed, opt.out.c_str());
    return 0;
}
