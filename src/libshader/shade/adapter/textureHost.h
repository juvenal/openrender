/**
 * Project: openRender
 *
 * File: adapter/textureHost.h
 *
 * Description:
 *   The session's textures (spec 052, research R5, task T120): one CTextureSystem per session over a CTextureFileResolver that asks the host.
 *   A name the host holds in memory (describeImage answers 1) is read once through readImage into a library-owned buffer and handed to the texture
 *   system as a CProvidedImage; otherwise resolveTexture gives a path, and otherwise the name is used as a path (no search path of the library's
 *   own). The description is validated before anything is allocated: a zero or absurd size, a channel count outside 1 to 4, an unknown sample type
 *   or a byte count that overflows or exceeds kMaxHostImageBytes is refused with one OR_RSLS_CAT_TEXTURE record, and readImage is never called.
 *   Environment and shadow maps come from files only in 1.0: a name the host holds in memory and a shader uses as one gets one record naming
 *   OR_RSLS_FEATURE_ENV_MEMORY and the engine's substitute. The disk cache is off. Every call into the host is made inside a CHostCallbackGuard and a
 *   try block: a host callback that throws is answered as "not mine / not found" with one record, never unwinds through the library. Internal.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLSHADE_ADAPTER_TEXTUREHOST_H
#define RSLSHADE_ADAPTER_TEXTUREHOST_H

#include <cstdint>
#include <memory>
#include <mutex>
#include <set>
#include <string>

#include "RSLShade.h"
#include "ri/texture/textureResolver.h"
#include "ri/texture/textureSystem.h"

namespace openrender::rsls::detail {

    // The largest image a host may hand over (bytes of level 0): a description above it is refused before any allocation
    constexpr uint64_t kMaxHostImageBytes = 1ull << 30;
    // The texture budget when the session gave none: the renderer's default (DEFAULT_MAX_TEXTURESIZE)
    constexpr int kDefaultTextureMemory = 20000000;

    // What describeImage said, checked: false (and a record) when the description cannot be a real image
    bool validateImageInfo(const OrRslsImageInfo &info, const char *name, uint64_t &bytes, std::string &why);

    class CHostTextureResolver final : public CTextureFileResolver {
        public:
            explicit CHostTextureResolver(const OrRslsHostServices &host) : host_(host) {}
            bool provideImage(const char *name, CProvidedImage &out) const override;
            int locate(char *result, const char *name) const override;

        private:
            const OrRslsHostServices &host_;
            mutable std::mutex lock_;
            mutable std::set<std::string> offered_;  // names provideImage found in the host's memory
            mutable std::set<std::string> reported_; // names reported once as an environment held in memory
    };

    // The session's texture system and the resolver behind it
    class CSessionTextures {
        public:
            CSessionTextures(const OrRslsHostServices &host, int numThreads, uint64_t textureMemory);
            ~CSessionTextures();
            CSessionTextures(const CSessionTextures &) = delete;
            CSessionTextures &operator=(const CSessionTextures &) = delete;
            CTextureSystem *system() const { return system_; }

        private:
            CHostTextureResolver resolver_;
            CTextureSystem *system_ = nullptr;
    };

} // namespace openrender::rsls::detail

#endif
