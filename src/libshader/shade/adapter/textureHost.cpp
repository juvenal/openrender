/**
 * Project: openRender
 *
 * File: adapter/textureHost.cpp
 *
 * Description:
 *   See textureHost.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "adapter/textureHost.h"

#include <climits>
#include <cstring>
#include <new>
#include <vector>

#include "api/internal.h"
#include "common/algebra.h"
#include "common/os.h"

namespace openrender::rsls::detail {

    using openrender::rsls::internal::CCallScope;
    using openrender::rsls::internal::CHostCallbackGuard;

    namespace {

        // The level-0 pixels of the image being handed to Texturing: the texture system copies them before the lookup that asked returns, so one
        // buffer per thread is enough (a thread loads one texture at a time)
        thread_local std::vector<unsigned char> t_pixels;

        size_t sampleBytes(OrRslsSampleType type) {
            return type == OR_RSLS_SAMPLE_U8 ? 1 : type == OR_RSLS_SAMPLE_U16 ? 2
                                                                              : 4;
        }

    } // namespace

    bool validateImageInfo(const OrRslsImageInfo &info, const char *name, uint64_t &bytes, std::string &why) {
        (void)name;
        if (info.width == 0 || info.height == 0) {
            why = "its width or height is 0";
            return false;
        }
        if (info.width > (uint32_t)INT_MAX || info.height > (uint32_t)INT_MAX) {
            why = "its width or height does not fit the texture system's int";
            return false;
        }
        if (info.channels < 1 || info.channels > 4) {
            why = "its channel count is " + std::to_string(info.channels) + " (1 to 4)";
            return false;
        }
        if (info.sampleType != OR_RSLS_SAMPLE_U8 && info.sampleType != OR_RSLS_SAMPLE_U16 && info.sampleType != OR_RSLS_SAMPLE_F32) {
            why = "its sample type is unknown";
            return false;
        }
        // 64-bit arithmetic cannot overflow here: each factor is at most 2^32 and the product of the first two is checked before the rest
        const uint64_t pixels = (uint64_t)info.width * (uint64_t)info.height;
        if (pixels > kMaxHostImageBytes) {
            why = "it has more pixels than the library accepts";
            return false;
        }
        bytes = pixels * info.channels * sampleBytes(info.sampleType);
        if (bytes > kMaxHostImageBytes) {
            why = "its level 0 would need " + std::to_string(bytes) + " bytes (the limit is " + std::to_string(kMaxHostImageBytes) + ")";
            return false;
        }
        return true;
    }

    bool CHostTextureResolver::provideImage(const char *name, CProvidedImage &out) const {
        if (host_.describeImage == nullptr || host_.readImage == nullptr || name == nullptr)
            return false;
        OrRslsImageInfo info;
        std::memset(&info, 0, sizeof(info));
        info.structSize = sizeof(info);
        int32_t held = 0;
        try {
            CHostCallbackGuard guard;
            held = host_.describeImage(host_.user, name, &info);
        }
        catch (...) {
            CCallScope::recordOnCurrent(OR_RSLS_WARNING, OR_RSLS_CAT_SERVICE, std::string("the host's describeImage threw an exception for \"") + name + "\"; the image is treated as not held");
            return false;
        }
        if (held != 1)
            return false;
        {
            std::lock_guard<std::mutex> lock(lock_);
            offered_.insert(name);
        }
        uint64_t bytes = 0;
        std::string why;
        if (!validateImageInfo(info, name, bytes, why)) {
            CCallScope::recordOnCurrent(OR_RSLS_ERROR, OR_RSLS_CAT_TEXTURE, std::string("the image \"") + name + "\" is refused: " + why + "; readImage was not called");
            return false;
        }
        try {
            if (t_pixels.capacity() > (64u << 20)) {
                std::vector<unsigned char> none;
                t_pixels.swap(none);
            }
            t_pixels.assign((size_t)bytes, 0);
        }
        catch (const std::bad_alloc &) {
            CCallScope::recordOnCurrent(OR_RSLS_ERROR, OR_RSLS_CAT_TEXTURE, std::string("the image \"") + name + "\" could not be allocated");
            return false;
        }
        const size_t rowStride = (size_t)info.width * info.channels * sampleBytes(info.sampleType);
        int32_t ok = 0;
        try {
            CHostCallbackGuard guard;
            ok = host_.readImage(host_.user, name, t_pixels.data(), rowStride);
        }
        catch (...) {
            CCallScope::recordOnCurrent(OR_RSLS_ERROR, OR_RSLS_CAT_SERVICE, std::string("the host's readImage threw an exception for \"") + name + "\"; the read failed");
            return false;
        }
        if (ok != 1) {
            CCallScope::recordOnCurrent(OR_RSLS_ERROR, OR_RSLS_CAT_TEXTURE, std::string("the host's readImage failed for \"") + name + "\"");
            return false;
        }
        out.info.width = (int)info.width;
        out.info.height = (int)info.height;
        out.info.numChannels = (int)info.channels;
        out.info.bitsPerSample = (int)(8 * sampleBytes(info.sampleType));
        out.info.isFloatFormat = info.sampleType == OR_RSLS_SAMPLE_F32;
        out.pixels = t_pixels.data();
        out.rowStride = rowStride;
        return true;
    }

    int CHostTextureResolver::locate(char *result, const char *name) const {
        if (name == nullptr || name[0] == '\0')
            return FALSE;
        // an environment or shadow map the host holds in memory: files only in 1.0 (O-3): one record, and the engine's substitute
        if (host_.describeImage != nullptr) {
            OrRslsImageInfo info;
            std::memset(&info, 0, sizeof(info));
            info.structSize = sizeof(info);
            int32_t held = 0;
            try {
                CHostCallbackGuard guard;
                held = host_.describeImage(host_.user, name, &info);
            }
            catch (...) {
                CCallScope::recordOnCurrent(OR_RSLS_WARNING, OR_RSLS_CAT_SERVICE, std::string("the host's describeImage threw an exception for \"") + name + "\"; the image is treated as not held");
            }
            if (held == 1) {
                bool announce = false;
                {
                    std::lock_guard<std::mutex> lock(lock_);
                    if (offered_.find(name) == offered_.end() && reported_.insert(name).second)
                        announce = true;
                }
                if (announce)
                    CCallScope::recordOnCurrent(OR_RSLS_WARNING, OR_RSLS_CAT_TEXTURE,
                                                std::string("\"") + name + "\" is an image the host holds in memory and a shader asked for it as an environment or shadow map: that is OR_RSLS_FEATURE_ENV_MEMORY, "
                                                                           "which this version of the library does not offer (environment and shadow maps come from files); the engine's substitute is used");
                return FALSE;
            }
        }
        if (host_.resolveTexture != nullptr) {
            char path[OS_MAX_PATH_LENGTH];
            path[0] = '\0';
            int32_t found = 0;
            try {
                CHostCallbackGuard guard;
                found = host_.resolveTexture(host_.user, name, path, sizeof(path));
            }
            catch (...) {
                CCallScope::recordOnCurrent(OR_RSLS_WARNING, OR_RSLS_CAT_SERVICE, std::string("the host's resolveTexture threw an exception for \"") + name + "\"; the name is used as a path");
                found = 0;
            }
            if (found == 1) {
                path[sizeof(path) - 1] = '\0';
                if (path[0] == '\0')
                    return FALSE;
                std::memcpy(result, path, sizeof(path));
                return TRUE;
            }
        }
        // no search path of the library's own: the name as given, when the file exists
        if (osFileExists(name)) {
            std::strncpy(result, name, OS_MAX_PATH_LENGTH - 1);
            result[OS_MAX_PATH_LENGTH - 1] = '\0';
            return TRUE;
        }
        return FALSE;
    }

    CSessionTextures::CSessionTextures(const OrRslsHostServices &host, int numThreads, uint64_t textureMemory) : resolver_(host) {
        CTextureSystemSettings settings;
        std::memset(&settings, 0, sizeof(settings));
        settings.numThreads = numThreads < 1 ? 1 : numThreads;
        settings.maxMemory = textureMemory == 0 ? kDefaultTextureMemory : (int)(textureMemory > (uint64_t)INT_MAX ? (uint64_t)INT_MAX : textureMemory);
        settings.resolver = &resolver_;
        settings.diskCacheEnabled = false; // the library creates no file (SC-003)
        settings.diskCacheDirectory = nullptr;
        settings.imageBackend = EImageBackend::Legacy;
        identitym(settings.toWorld);
        settings.loadMutex = nullptr; // the system's own: nothing the library holds around a lookup calls handle() (gotcha 25)
        system_ = createTextureSystem(settings);
    }

    CSessionTextures::~CSessionTextures() {
        delete system_;
    }

} // namespace openrender::rsls::detail
