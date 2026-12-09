/**
 * Project: openRender
 *
 * File: textureSystem.cpp
 *
 * Description:
 *   The texture system (spec 027): CTextureSystemImpl owns the name caches, one family per kind (spec 060, GitHub #104: the 2D
 *   textures, and the environments, shadow and deep shadow maps; texture-info records go into the family of what they load, one
 *   entry per name in each), the tile
 *   cache and the per-thread data behind it, and finds files through the resolver it was given.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva@v2-labs.press>
 *
 * Copyright (c) 2025 - 2026, Juvenal A. Silva Jr.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "textureSystem.h"

#include <assert.h>
#include <string.h>
#include <string>

#include "common/containers.h"
#include "common/diagnostics.h"
#include "common/fileResource.h"
#include "texture.h"
#include "textureInternal.h"
#include "textureResolver.h"

namespace {

    // The handle behind a TextureHandle: the cached CTextureInfoBase (the base of CTexture and CEnvironment)
    inline TextureHandle *toHandle(CFileResource *resource) {
        return reinterpret_cast<TextureHandle *>(static_cast<CTextureInfoBase *>(resource));
    }

    inline CTextureInfoBase *fromHandle(TextureHandle *handle) {
        return reinterpret_cast<CTextureInfoBase *>(handle);
    }

    // How many handle() calls this thread is inside, across all systems. The load lock is a plain
    // (non-recursive) mutex and the core passes the one that guards the services' getters, so a
    // load that reached back into handle() would self-deadlock; debug builds assert instead (T071a).
#ifndef NDEBUG
    thread_local int t_handleDepth = 0;
#endif

    // Holds a mutex for the length of a scope
    class CScopedLock {
        public:
            explicit CScopedLock(TMutex &m) : mutex(m) { osLock(mutex); }
            ~CScopedLock() { osUnlock(mutex); }

        private:
            TMutex &mutex;
    };

    ///////////////////////////////////////////////////////////////////////
    // Class				:	CTextureSystemImpl
    // Description			:	The texture system
    // Comments				:
    class CTextureSystemImpl : public CTextureSystem {
        public:
            explicit CTextureSystemImpl(const CTextureSystemSettings &s) : settings(s), cache(s.numThreads, s.maxMemory) {
                if (s.diskCacheDirectory != NULL) {
                    cacheDirectory = s.diskCacheDirectory;
                    settings.diskCacheDirectory = cacheDirectory.c_str();
                }
                textures = new CTrie<CFileResource *>;
                environments = new CTrie<CFileResource *>;

                // The load lock: the creator's when it supplies one, else our own
                osCreateMutex(ownMutex);
                loadMutex = (s.loadMutex != NULL) ? s.loadMutex : &ownMutex;
            }

            ~CTextureSystemImpl() override {
                // Delete the textures first (they unregister their blocks), then the cache goes. The two families hold distinct objects
                textures->destroy();
                environments->destroy();
                osDeleteMutex(ownMutex);
            }

            TextureHandle *handle(const char *name, ETextureKind kind) override {
                CFileResource *tex;

#ifndef NDEBUG
                assert(t_handleDepth == 0 && "CTextureSystem::handle() re-entered: the load lock is not recursive");
                struct CDepth {
                        CDepth() { ++t_handleDepth; }
                        ~CDepth() { --t_handleDepth; }
                } depth;
#endif

                // One lock across find -> load -> insert, so a name is located and loaded once and a missing
                // name is reported once, however many threads ask for it first (FR-016, GitHub #20)
                CScopedLock lock(*loadMutex);

                switch (kind) {
                    case ETextureKind::Texture:
                        if (textures->find(name, tex) == FALSE) {
                            tex = textureLoadTexture(name, settings.resolver, &cache, settings.diskCacheEnabled, settings.diskCacheDirectory, settings.imageBackend);

                            if (tex == NULL) {
                                // Not found, substitude with a dummy one
                                if (*name != 0)
                                    error(CODE_NOFILE, "Failed open texture \"%s\"\n", name);
                                tex = new CDummyTexture(name);
                            }

                            textures->insert(tex->name, tex);
                        }
                        break;

                    case ETextureKind::Environment:
                        if (environments->find(name, tex) == FALSE) {
                            tex = textureLoadEnvironment(name, settings.resolver, &cache, settings.toWorld);

                            if (tex == NULL) {
                                // Not found (or not an environment): substitute with a dummy one of this kind
                                error(CODE_NOFILE, "Failed open environment \"%s\"\n", name);
                                tex = new CDummyEnvironment(name);
                            }

                            environments->insert(tex->name, tex);
                        }
                        break;

                    case ETextureKind::Info:
                        // A real object of either kind that is already here (environments first), else try to load: environments first, then
                        // textures, each into the family of what it loaded. A substitute left by an earlier failed lookup is only the answer
                        // when nothing loads (a miss is not an error and is not cached).
                        tex = NULL;
                        if (!findReal(*environments, name, tex) && !findReal(*textures, name, tex)) {
                            CFileResource *dummy = NULL;
                            environments->find(name, dummy);
                            if (dummy == NULL)
                                textures->find(name, dummy);

                            tex = textureLoadEnvironment(name, settings.resolver, &cache, settings.toWorld);
                            if (tex != NULL) {
                                environments->insert(tex->name, tex);
                            }
                            else {
                                tex = textureLoadTexture(name, settings.resolver, &cache, settings.diskCacheEnabled, settings.diskCacheDirectory, settings.imageBackend);
                                if (tex != NULL)
                                    textures->insert(tex->name, tex);
                                else
                                    tex = dummy;
                            }
                        }
                        break;
                }

                return toHandle(tex);
            }

            TexturePerthread *perthread(int thread) override {
                return &cache.perthread[thread];
            }

            void texture(TextureHandle *handle, TextureOpt &opt, TexturePerthread *pt, const float *s4, const float *t4, float *result) override {
                static_cast<CTexture *>(fromHandle(handle))->lookup4(result, s4, t4, opt, pt);
            }

            void texturePoint(TextureHandle *handle, TextureOpt &opt, TexturePerthread *pt, float s, float t, float *result) override {
                static_cast<CTexture *>(fromHandle(handle))->lookup(result, s, t, opt, pt);
            }

            void environment(TextureHandle *handle, TextureOpt &opt, TexturePerthread *pt, const float *D0, const float *D1, const float *D2,
                             const float *D3, float *result) override {
                static_cast<CEnvironment *>(fromHandle(handle))->lookup(result, D0, D1, D2, D3, opt, pt);
            }

            void describe(TextureHandle *handle, TextureInfo &out) override {
                memset(&out, 0, sizeof(out));

                CTextureInfoBase *info = fromHandle(handle);
                if (info == NULL)
                    return;

                info->getResolution(out.resolution);
                out.type = info->getTextureType();
                out.numChannels = info->getNumChannels();
                out.hasViewMatrix = info->getViewMatrix(out.viewMatrix);
                out.hasProjectionMatrix = info->getProjectionMatrix(out.projectionMatrix);
            }

        private:
            // The object of `name` in a family when it is a real one (a load that gave the kind), not the substitute left by a failed lookup
            static bool findReal(CTrie<CFileResource *> &family, const char *name, CFileResource *&result) {
                CFileResource *found = NULL;
                if (family.find(name, found) == FALSE || found == NULL)
                    return false;
                if (dynamic_cast<CDummyTexture *>(found) != NULL || dynamic_cast<CDummyEnvironment *>(found) != NULL)
                    return false;
                result = found;
                return true;
            }

            CTextureSystemSettings settings;   // a copy; the directory points into cacheDirectory
            std::string cacheDirectory;        // the disk-cache directory, copied
            CTextureCache cache;               // the tile cache and the per-thread data
            CTrie<CFileResource *> *textures;     // the 2D textures, one entry per name (spec 060: one family per kind, GitHub #104)
            CTrie<CFileResource *> *environments; // the environment, shadow and deep shadow maps, one entry per name
            TMutex ownMutex;                   // the load lock when the creator supplies none
            TMutex *loadMutex;                 // the lock handle() holds: the creator's or ownMutex
    };

} // namespace

///////////////////////////////////////////////////////////////////////
// Function				:	createTextureSystem
// Description			:	Create the frame's texture system
// Return Value			:	The system, or NULL on invalid settings
// Comments				:
CTextureSystem *createTextureSystem(const CTextureSystemSettings &settings) {
    if (settings.numThreads < 1) {
        error(CODE_BUG, "createTextureSystem: invalid thread count %d\n", settings.numThreads);
        return NULL;
    }

    if (settings.resolver == NULL) {
        error(CODE_BUG, "createTextureSystem: no file resolver\n");
        return NULL;
    }

    return new CTextureSystemImpl(settings);
}
