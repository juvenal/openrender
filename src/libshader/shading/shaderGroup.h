/**
 * Project: openRender
 *
 * File: shaderGroup.h
 *
 * Description:
 *   The group-shaped API of the shading engine's shaders (spec 033, FR-011, FR-012, contracts/shader-group.md). Every binding the
 *   renderer makes is a group of one layer, built through ShaderGroupBuilder, and shade(), the volume step and the imager run a
 *   group through groupPrepare()/groupExecute(). A group of one layer IS its layer's instance (P-Q5): the group handle the slots
 *   hold, the light handle and shaderInstanceOf() are unchanged. Spec 034 replaces "the instance is the group" with a group
 *   object of several layers behind this API, and gives connect() a body; no caller changes when it does.
 *
 *   Phase 3 of spec 034 (contracts/shader-group.md, contracts/reference-parameters.md): connect() stages a reference, shader() and node() check
 *   every staged reference against the pattern table and the shader's description (find(): no instance, no key) before bind(), and a statement
 *   whose references all check out is refused with an interim CODE_INCAPABLE until the group exists (Phase 4): a valid connection is never
 *   silently dropped.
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

#include <string>
#include <vector>

#include "common/memory.h"
#include "common/variable.h" // EVariableType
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
            // in the statement's order, then the interim refusal. Every check that can refuse runs before bind(), so a refused statement takes no key.
            // A second shader()/node() in one group is CODE_BUG (O-6)
            bool shader(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np, const char **tokens,
                        const void **values);

            // A pattern node: shader() plus the node rules (a surface shader with no parameter that is a declared global: R4), checked on the
            // find() description before the reference checks and before bind(), so a refused Pattern takes no key. request.type is kAnyShaderType
            bool node(const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np, const char **tokens,
                      const void **values);

            // The bound group: its single layer's instance with one reference (the caller owns it), or nullptr if no layer was bound
            CShaderInstance *end();

        private:
            bool bindLayer(bool asNode, const ShaderRequest &request, CAttributes *attributes, CXform *xform, IShaderBindHost &host, int np,
                           const char **tokens, const void **values);
            bool checkNodeRules(const CShader *description, const ShaderRequest &request);
            bool checkReferences(const CShader *description, const ShaderRequest &request, CAttributes *attributes);
            std::string where(const ShaderRequest &request) const; // `RiSurface "name"`, `RiPattern "name" "handle"`

            ShadingSystem &system;
            CShaderInstance *instance; // the one layer, held until end()
            std::vector<SStagedReference> staged;
            std::string statement, handle;
            Failure failed;
    };

} // namespace openrender::shading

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
