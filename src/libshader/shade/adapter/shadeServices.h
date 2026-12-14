/**
 * Project: openRender
 *
 * File: adapter/shadeServices.h
 *
 * Description:
 *   The services the shading engine asks of its host, answered by the library (spec 052, research R9, tasks T102): the 29 standard globals from
 *   Graphics State's declarations, the limits of the session, the preview camera (shutter, projection, clipping, world bound), the coordinate
 *   systems (the standard ones, the instances' own "shader" and "light" transforms, and the "object" and "world" matrices of the batch being
 *   evaluated), the filters, global identifiers, and shadeop operands over the session's search directories. The host-answered members
 *   (attributes, options, renderer information, named coordinate systems, texture files) go to the host's table, each call inside a CHostCallbackGuard and a try block; a member the table does not have answers "unavailable". One adapter per
 *   session, shared by every concurrent evaluation: what differs per evaluation is reached through CEvaluationMatrices, a thread-local scope.
 *   Internal; never leaves the library.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLSHADE_ADAPTER_SHADESERVICES_H
#define RSLSHADE_ADAPTER_SHADESERVICES_H

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "adapter/textureHost.h"
#include "libshader/shading/rendererServices.h"

class CAttributes;
class CShaderInstance;

class CShadeopRegistry;

namespace openrender::rsls::internal {
    struct SSessionSettings;
}

namespace openrender::rsls::detail {

    // The matrices of the evaluation the calling thread is in: "object" (the batch's objectToCamera, NoObject when the caller gave none) and
    // "world". The caller's arrays are copied, so an answer stays valid as long as the scope.
    struct SEvaluationMatrices {
            bool hasObject = false;
            float object[16], objectInverse[16];
            bool hasObject1 = false;
            float object1[16], object1Inverse[16];
            float world[16], worldInverse[16];
            // The attributes the evaluation binds its surface and displacement to: what surface(), displacement() and shadername() read (the
            // object's slots, as getMessage() reads them in the renderer)
            const CAttributes *attributes = nullptr;
    };

    class CEvaluationScope {
        public:
            explicit CEvaluationScope(const SEvaluationMatrices *matrices);
            ~CEvaluationScope();
            CEvaluationScope(const CEvaluationScope &) = delete;
            CEvaluationScope &operator=(const CEvaluationScope &) = delete;

        private:
            const SEvaluationMatrices *previous_;
    };

    class CShadeServices final : public CRendererServices {
        public:
            explicit CShadeServices(const openrender::rsls::internal::SSessionSettings &settings);
            ~CShadeServices() override;

            // ---- the members a load, a bind and an evaluation need ----
            int maxGridSize() const override;
            int numGlobalVariables() const override;
            CVariable *globalVariable(int i) const override;
            float shutterOpen() const override;
            float shutterClose() const override;
            float invShutterTime() const override;
            float dxdPixel() const override;
            float imagePlane() const override;
            int projection() const override;
            unsigned int additionalParameters() const override { return 0; }
            float clipMin() const override;
            float clipMax() const override;
            bool hasIlluminationHook() const override { return false; }
            const float *worldBmin() const override;
            const float *worldBmax() const override;
            openrender::shading::IPhotonLookup *getPhotonMap(const char *) override { return nullptr; }
            CTexture3d *getCache(const char *, const char *, const float *, const float *) override { return nullptr; }
            CTexture3d *getTexture3d(const char *, int, const char *, const float *, const float *, int = FALSE) override { return nullptr; }
            int texture3dResolve(CTexture3d *, int, const char **, int *, int *) override { return 0; }
            void texture3dLookup(CTexture3d *, float *, const float *, const float *, float) override {}
            void texture3dStore(CTexture3d *, const float *, const float *, const float *, float) override {}
            CTextureSystem *textureSystem() override { return textures_ != nullptr ? textures_->system() : nullptr; }
            int getGlobalID(const char *name) override;
            void setOffendingObject(openrender::shading::ObjectHandle) override {}
            int shootStep() const override { return 16; }
            RtFilterFunc getFilter(const char *name) const override;
            RtStepFilterFunc getStepFilter(const char *name) const override;
            CVariable *retrieveVariable(const char *name) const override;
            CDSO *getDSO(const char *name, const char *prototype) override;
            openrender::shading::MatrixAnswer getMatrix(const openrender::shading::MatrixRequest &request) const override;
            openrender::shading::ITracer *tracer() override { return nullptr; }
            void getAttribute(const openrender::shading::AttributeRequest &request, openrender::shading::AttributeValue &answer) const override;
            openrender::shading::MessageAnswer getMessage(const openrender::shading::MessageRequest &request) const override;
            openrender::shading::ShaderNameAnswer getShaderName(const openrender::shading::ShaderNameRequest &request) const override;

            // The shadeop operands' per-thread data are sized for this many threads (the session's concurrent evaluations)
            void sizeForThreads(int threads);

        private:
            openrender::shading::MatrixAnswer hostMatrix(const char *name) const;
            const openrender::rsls::internal::SSessionSettings &settings_;
            std::mutex idLock_;
            std::map<std::string, int> globalIds_;
            std::mutex dsoLock_;
            std::unique_ptr<CShadeopRegistry> shadeops_;
            std::vector<std::string> shadeopDirectories_; // each ends with a separator, as the shadeop module takes them
            std::unique_ptr<CSessionTextures> textures_;  // the session's texture system over the host's table (null when the system could not be made)
    };

} // namespace openrender::rsls::detail

#endif
