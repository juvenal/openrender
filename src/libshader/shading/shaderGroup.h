/**
 * Project: openRender
 *
 * File: shaderGroup.h
 *
 * Description:
 *   The group-shaped API of the shading engine's shaders (spec 033, FR-011, FR-012, contracts/shader-group.md). Every binding the
 *   renderer makes is a group of one layer, built through ShaderGroupBuilder, and shade(), the volume step and the imager run a
 *   group through groupPrepare()/groupExecute(). A group of one layer IS its layer's instance (P-Q5): the group handle the slots
 *   hold, the light handle and shaderInstanceOf() are unchanged. Spec 034 replaced "the instance is the group" with a group
 *   object of several layers behind this API (CShaderGroup, below), gave connect() a body, and no caller changed.
 *
 *   Spec 034 (contracts/shader-group.md, contracts/reference-parameters.md): connect() stages a reference, shader() and node() check every staged
 *   reference against the pattern table and the shader's description (find(): no instance, no key) before bind(), and end() assembles what they
 *   resolved into a CShaderGroup: the terminal (the statement's own shader) behind a CShaderNetwork of its upstream nodes. A binding with no reference
 *   is still the plain instance.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef SHADERGROUP_H
#define SHADERGROUP_H

#include <memory>
#include <string>
#include <vector>

#include "common/memory.h"
#include "common/variable.h" // EVariableType
#include "libshader/closures/bxdfInstance.h" // SBxdfConnection
#include "shader.h" // CShaderInstance: the base of CShaderGroup
#include "shaderNetwork.h"
#include "shadingSystem.h"

class CShaderGroupRefTarget;
class CShadingContext;

namespace openrender::shading {

    // The name of a variable type as the diagnostics spell it ("float", "color", "point", ...)
    const char *variableTypeName(EVariableType type);

    // A reference parameter staged by connect(): "<handle>:<output>" feeding `parameter` of the layer bound next, declared as `declaredType`
    struct SStagedReference {
            std::string handle, output, parameter;
            EVariableType declaredType;
    };

    // A reference parameter that passed the checks: the node it names (a plain instance, or a group: its terminal is the source), the output of that node
    // and the parameter of the layer being bound that it feeds
    struct SResolvedReference {
            CShaderInstance *source;
            const CVariable *output;
            std::string parameter;
            SEdge::Pair pair;
    };

    class ShaderGroupBuilder {
        public:
            explicit ShaderGroupBuilder(ShadingSystem &system) : system(system), instance(nullptr), failed(Failure::None) {}

            // Why the last shader()/node() returned false: NotBound (the shader was not found or is of another type: the shading system's diagnostic
            // was given, and a Surface binding then binds nothing, as it always did) or Refused (a check of this builder refused the statement: the
            // previous binding stays)
            enum class Failure { None, NotBound, Refused };
            Failure failure() const { return failed; }

            // Start a group (a layer an earlier use never ended is dropped, not released). `statement` ("RiSurface", "RiPattern", ...) and `handle`
            // (a Pattern's) are only the words of the diagnostics of this group
            void begin(const char *statement = nullptr, const char *handle = nullptr);

            // Stage: parameter toParameter of the layer bound next (toLayer must be null or "") is fed by output fromParameter of the pattern node
            // named fromLayer, resolved in the binding's attributes->patterns when shader()/node() runs. false only for a toLayer that names
            // something else (CODE_BUG)
            bool connect(const char *fromLayer, const char *fromParameter, const char *toLayer, const char *toParameter, EVariableType declaredType);

            // Bind one layer. Without a staged reference: ShadingSystem::bind() then setParameters(np, tokens, values); false when the layer was not
            // bound (its diagnostics were given). With staged references: find(), the checks of rows 6 to 13 (contracts/reference-parameters.md)
            // in the statement's order, then bind() and setParameters(); end() assembles the references into the group. Every check that can refuse runs
            // before bind(), so a refused statement takes no key.
            // A second shader()/node() in one group is CODE_BUG (O-6)
            bool shader(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np, const char **tokens,
                        const void **values);

            // A pattern node: shader() plus the node rules (a surface shader with no parameter that is a declared global: R4), checked on the
            // find() description before the reference checks and before bind(), so a refused Pattern takes no key. request.type is kAnyShaderType
            bool node(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np, const char **tokens,
                      const void **values);

            // The bound group (the caller owns its one reference): a CShaderGroup when references were resolved, else the one layer's plain instance;
            // nullptr if no layer was bound
            CShaderInstance *end();

        private:
            bool bindLayer(bool asNode, const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np,
                           const char **tokens, const void **values);
            bool checkNodeRules(const CShader *description, const ShaderRequest &request);
            bool checkReferences(const CShader *description, const ShaderRequest &request, CAttributes *attributes);
            std::string where(const ShaderRequest &request) const; // `RiSurface "name"`, `RiPattern "name" "handle"`

            ShadingSystem &system;
            CShaderInstance *instance; // the one layer, held until end()
            CShaderInstance *assemble(CShaderInstance *terminal, const std::vector<SResolvedReference> &references);

            std::vector<SStagedReference> staged;
            std::vector<SResolvedReference> resolved; // filled by checkReferences(), consumed by end()
            std::string statement, handle;
            Failure failed;
    };

    // A reference parameter of a Bxdf statement after the split: "<handle>:<output>" feeding the table parameter `parameter`, declared as `declaredType`
    struct SBxdfReference {
            std::string handle, output, parameter;
            EVariableType declaredType;
    };

    // Spec 034 (contracts/bxdf-1.1.md, reference-parameters.md rows 6 to 13): resolve a Bxdf statement's references against `table` and the pattern table of
    // `attributes`, in the statement's order, and assemble the network of the nodes they read (a network with no terminal: its connections feed the Bxdf's own
    // parameters, per point). Returns false with one diagnostic and nothing built on the first failure. `at` names the statement for the diagnostics. The
    // connections carry no warnKey: the caller (which knows the instance) sets it
    bool buildBxdfNetwork(const OrBxdfTable &table, const std::string &at, CAttributes *attributes, const std::vector<SBxdfReference> &references,
                          std::shared_ptr<const CShaderNetwork> &network, std::vector<SBxdfConnection> &connections);

    // The terminal of a group, or the instance itself (a plain instance is a group of one layer)
    CShaderInstance *terminalOf(CShaderInstance *instance);

    // The test seam of the run (data-model.md, helpers): called once per layer run with the batch's vertex count; null in production
    using NetworkRunObserver = void (*)(const CShaderInstance *layer, int numVertices);
    void setNetworkRunObserver(NetworkRunObserver observer);
    NetworkRunObserver networkRunObserver();

} // namespace openrender::shading

// A shader group of several layers (spec 034, R1): the terminal is the statement's own shader, behind a network of the pattern nodes it reads. The group is
// a CShaderInstance, so every slot, table and site that holds one is unchanged; every virtual forwards to the terminal except execute() (the network runs,
// then the terminal) and requiredParameters() (the union over the layers). `parameters` aliases the terminal's list, so a primitive variable, a message and
// shadername() reach the terminal only (O-1, FR-018); the group takes no key of its own, it is its terminal's identity.
class CShaderGroup final : public CShaderInstance {
    public:
        // Adopts the caller's reference of `terminal` and takes the network
        CShaderGroup(CShaderInstance *terminal, std::shared_ptr<const openrender::shading::CShaderNetwork> network);
        ~CShaderGroup() override;

        void illuminate(CShadingContext *, float **) override; // unreachable: a light never has references (FR-013)
        void setParameters(int n, const char **tokens, const void **values) override { terminalInstance->setParameters(n, tokens, values); }
        int getParameter(const char *name, void *value, CVariable **variable, int *items) override { return terminalInstance->getParameter(name, value, variable, items); }
        bool getParameterShape(const char *name, EVariableType &type, int &numFloats) const override { return terminalInstance->getParameterShape(name, type, numFloats); }
        void execute(CShadingContext *context, float **locals) override;
        unsigned int requiredParameters() override { return terminalInstance->requiredParameters() | networkOf->usedParameters; }
        // Specs 034 and 060: the time bits the terminal and every node read as globals decide whether a frame is static for shading
        unsigned int timeGlobals() const override { return terminalInstance->timeGlobals() | networkOf->timeGlobals; }
        const char *getName() override { return terminalInstance->getName(); }
        float **prepare(CMemPage *&memory, float **varying, int numVertices) override { return terminalInstance->prepare(memory, varying, numVertices); }
        // GitHub #285 (F7): the base body is a no-op, so the override is required; the node layers are refreshed by runShaderNetwork
        void refreshMovingDefaults(float **locals, int numVertices, const float *fraction) override { terminalInstance->refreshMovingDefaults(locals, numVertices, fraction); }
        const CShader *shaderDescription() const override { return terminalInstance->shaderDescription(); }

        CShaderInstance *terminal() const { return terminalInstance; }
        const openrender::shading::CShaderNetwork &network() const { return *networkOf; }

    private:
        CShaderInstance *terminalInstance;
        std::shared_ptr<const openrender::shading::CShaderNetwork> networkOf;
};

namespace libshader {

    // Allocate the group's locals for numVertices points from memory and copy the parameter defaults
    float **groupPrepare(const CShaderGroupRefTarget *group, CMemPage *&memory, float **varying, int numVertices);

    // GitHub #285: after the batch's complete(), give the defaults of a group that read a moving coordinate system the value they have at each
    // point's shutter fraction (CShaderInstance::refreshMovingDefaults); nothing for a group that did not
    void groupRefreshMovingDefaults(const CShaderGroupRefTarget *group, float **locals, int numVertices, const float *fraction);

    // Run the group for the context's current batch
    void groupExecute(CShadingContext &context, const CShaderGroupRefTarget *group, float **locals);

} // namespace libshader

#endif
