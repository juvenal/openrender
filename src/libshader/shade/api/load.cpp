/**
 * Project: openRender
 *
 * File: api/load.cpp
 *
 * Description:
 *   Loading a shader from a file or from memory (spec 052, tasks T100; FR-016; research R8): format detection, the library's own refusals before
 *   the engine is called, the engine's two buffer loaders (E6, E7) under the session's services, the 64-bit content hash, adoption into one
 *   ShadingSystem per loaded shader (E8), the parameter list, and release.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <new>
#include <sstream>

#include "api/objects.h"
#include "api/parameters.h"
#include "common/rsloFormat.h"
#include "common/sampling.h"
#include "config.h"
#include "libshader/shading/shader.h"
#include "libshader/shading/shading.h"
#include "libshader/shading/sloLoader.h"
#ifdef OPENRENDER_HAVE_LLVM
#include "libshader/shading/llvmJit.h"
#endif

// The .rslo buffer loader (rslo.y, E6): not declared by any header of the engine
CShader *parseShaderBuffer(const char *logicalName, const void *bytes, size_t length);

namespace openrender::rsls::internal {

    namespace {

        // The bytes folded with the engine's mixer: eight at a time, the tail padded with zeros, the length last
        uint64_t hashBytes(const unsigned char *bytes, size_t length) {
            uint64_t h = 0x52534C53484144ull; // "RSLSHAD"
            size_t i = 0;
            for (; i + 8 <= length; i += 8) {
                uint64_t w;
                std::memcpy(&w, bytes + i, sizeof(w));
                h = openrender::sampling::detail::mix(h, w);
            }
            if (i < length) {
                uint64_t w = 0;
                std::memcpy(&w, bytes + i, length - i);
                h = openrender::sampling::detail::mix(h, w);
            }
            return openrender::sampling::detail::mix(h, (uint64_t)length);
        }

        bool startsWith(const unsigned char *bytes, size_t length, const char *text) {
            const size_t n = std::strlen(text);
            return length >= n && std::memcmp(bytes, text, n) == 0;
        }

        // 'B', 'C', 0xC0, 0xDE (raw bitcode) or the wrapper magic 0x0B17C0DE, little endian
        bool isBitcode(const unsigned char *bytes, size_t length) {
            static const unsigned char raw[4] = {'B', 'C', 0xC0, 0xDE};
            static const unsigned char wrapper[4] = {0xDE, 0xC0, 0x17, 0x0B};
            return length >= 4 && (std::memcmp(bytes, raw, 4) == 0 || std::memcmp(bytes, wrapper, 4) == 0);
        }

        const char *formatName(OrRslsFormat f) {
            return f == OR_RSLS_FORMAT_SLO ? ".slo" : ".rslo";
        }

        OrStatus fail(CCallScope &scope, OrStatus status, OrRslsCategory category, const std::string &message) {
            scope.record(OR_RSLS_ERROR, category, message);
            return status;
        }

        // The shared body of the two loads
        OrStatus loadBytes(OrRslsSession *s, const std::string &logicalName, const unsigned char *bytes, size_t length, OrRslsFormat requested, OrRslsShader **out, OrRslsResult **result, const char *entry) {
            CCallScope scope(s, result, logicalName.c_str());
            if (logicalName.empty())
                return fail(scope, OR_STATUS_BAD_ARGUMENT, OR_RSLS_CAT_USAGE, std::string(entry) + ": the logical name is empty");
            if (bytes == nullptr || length == 0)
                return fail(scope, OR_STATUS_BAD_ARGUMENT, OR_RSLS_CAT_LOAD, std::string(entry) + ": " + logicalName + " has no bytes");
            if (requested != OR_RSLS_FORMAT_AUTO && requested != OR_RSLS_FORMAT_RSLO && requested != OR_RSLS_FORMAT_SLO)
                return fail(scope, OR_STATUS_BAD_ARGUMENT, OR_RSLS_CAT_USAGE, std::string(entry) + ": format " + std::to_string((int)requested) + " is not a format");

            // the format: stated by the caller or read from the bytes, and the bytes must agree with what is stated
            const bool rslo = startsWith(bytes, length, "#!version");
            const bool slo = isBitcode(bytes, length);
            OrRslsFormat format = requested;
            if (format == OR_RSLS_FORMAT_AUTO) {
                if (rslo)
                    format = OR_RSLS_FORMAT_RSLO;
                else if (slo)
                    format = OR_RSLS_FORMAT_SLO;
                else
                    return fail(scope, OR_STATUS_BAD_ARGUMENT, OR_RSLS_CAT_LOAD, logicalName + ": the bytes are neither an .rslo (no #!version line) nor an .slo (no bitcode magic)");
            }
            else if (format == OR_RSLS_FORMAT_RSLO && !rslo) {
                return fail(scope, OR_STATUS_BAD_ARGUMENT, OR_RSLS_CAT_LOAD, logicalName + ": stated as .rslo, but the bytes have no #!version line");
            }
            else if (format == OR_RSLS_FORMAT_SLO && !slo) {
                return fail(scope, OR_STATUS_BAD_ARGUMENT, OR_RSLS_CAT_LOAD, logicalName + ": stated as .slo, but the bytes do not start with the bitcode magic");
            }
#ifndef OPENRENDER_HAVE_LLVM
            if (format == OR_RSLS_FORMAT_SLO)
                return fail(scope, OR_STATUS_UNSUPPORTED, OR_RSLS_CAT_LOAD, logicalName + ": .slo shaders need the LLVM JIT, which this build of the library does not have");
#endif
            // the .rslo stamp: read and checked here, so that a refusal names the file and the formats and the engine's loader is not asked
            if (format == OR_RSLS_FORMAT_RSLO) {
                int major = 0, minor = 0, patch = 0;
                const std::string head((const char *)bytes, length < 64 ? length : 64);
                if (std::sscanf(head.c_str(), "#!version %d.%d.%d", &major, &minor, &patch) != 3)
                    return fail(scope, OR_STATUS_BAD_ARGUMENT, OR_RSLS_CAT_LOAD, logicalName + ": the #!version line of the .rslo is not major.minor.patch");
                if (formatVersionVerdict(major, minor, RSLO_FORMAT_MAJOR, RSLO_FORMAT_MINOR) == EFormatVerdict::Unreadable) {
                    char text[256];
                    rsloFormatMismatchText(text, sizeof(text), major, minor, patch);
                    return fail(scope, OR_STATUS_UNSUPPORTED, OR_RSLS_CAT_LOAD, logicalName + ": " + text);
                }
            }

            std::unique_ptr<OrRslsShader> sh(new OrRslsShader());
            sh->system.reset(new openrender::shading::ShadingSystem());
            sh->name = logicalName;
            sh->format = format;
            sh->contentHash = hashBytes(bytes, length);

            CShader *description = nullptr;
            {
                CServicesGuard services(s);
                if (format == OR_RSLS_FORMAT_RSLO) {
                    description = parseShaderBuffer(logicalName.c_str(), bytes, length);
                }
#ifdef OPENRENDER_HAVE_LLVM
                else {
                    description = parseSloShaderBuffer(logicalName.c_str(), bytes, length, &sh->module);
                    if (description == nullptr && sh->module != nullptr) {
                        CLLVMJitEngine::getInstance().releaseModule(sh->module);
                        sh->module = nullptr;
                    }
                }
#endif
                if (description == nullptr)
                    return fail(scope, OR_STATUS_ERROR, OR_RSLS_CAT_LOAD, logicalName + ": the engine could not load the " + formatName(format) + " (see the records of the engine)");
                if (!sh->system->adopt(description)) {
                    delete description;
                    return fail(scope, OR_STATUS_ERROR, OR_RSLS_CAT_INTERNAL, logicalName + ": the description could not be adopted");
                }
            }
            sh->description = description;

            switch (description->type) {
                case SL_SURFACE:
                    sh->type = OR_RSLS_TYPE_SURFACE;
                    break;
                case SL_DISPLACEMENT:
                    sh->type = OR_RSLS_TYPE_DISPLACEMENT;
                    break;
                case SL_LIGHTSOURCE:
                    sh->type = OR_RSLS_TYPE_LIGHT;
                    break;
                default:
                    return fail(scope, OR_STATUS_UNSUPPORTED, OR_RSLS_CAT_LOAD,
                                logicalName + ": the shader's type is not surface, displacement or light: those are the types this version of the library evaluates");
            }
            buildParameters(*description, sh->parameters);

            // the shader keeps the session alive
            s->references.fetch_add(1);
            sh->session = s;
            OrRslsShader *handle = makeHandle(sh.get());
            if (handle == nullptr) {
                // the table could not grow: the shader gives back its session reference with its destructor path (releaseShaderReference)
                releaseShaderReference(sh.release());
                return OR_STATUS_OUT_OF_MEMORY;
            }
            sh.release();
            *out = handle;
            return OR_STATUS_OK;
        }

        std::string stem(const std::string &path) {
            size_t slash = path.find_last_of("/\\");
            std::string base = slash == std::string::npos ? path : path.substr(slash + 1);
            const size_t dot = base.find_last_of('.');
            if (dot != std::string::npos && dot != 0)
                base.erase(dot);
            return base;
        }

    } // namespace

} // namespace openrender::rsls::internal

extern "C" {

OR_RSLS_API OrStatus orRslsShaderLoadFile(OrRslsSession *sessionHandle, const char *path, OrRslsFormat format, OrRslsShader **out, OrRslsResult **result) {
    using namespace openrender::rsls::internal;
    if (result != nullptr)
        *result = nullptr;
    if (out == nullptr)
        return OR_STATUS_BAD_ARGUMENT;
    *out = nullptr;
    try {
        if (CCallScope::refuseReentry("orRslsShaderLoadFile"))
            return OR_STATUS_ERROR;
        OrRslsSession *s = resolve(sessionHandle);
        if (s == nullptr)
            return refuseHandle(result, "orRslsShaderLoadFile", "the session is not a live session handle (destroyed, or never one)");
        if (s->closed.load())
            return refuseHandle(result, "orRslsShaderLoadFile", "the session is destroyed");
        if (path == nullptr || *path == '\0') {
            CCallScope scope(s, result, "");
            return fail(scope, OR_STATUS_BAD_ARGUMENT, OR_RSLS_CAT_USAGE, "orRslsShaderLoadFile: the path is empty");
        }
        std::ifstream in(path, std::ios::binary);
        if (!in) {
            CCallScope scope(s, result, path);
            return fail(scope, OR_STATUS_ERROR, OR_RSLS_CAT_LOAD, std::string("cannot open ") + path);
        }
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        return loadBytes(s, stem(path), bytes.data(), bytes.size(), format, out, result, "orRslsShaderLoadFile");
    }
    catch (const std::bad_alloc &) {
        return OR_STATUS_OUT_OF_MEMORY;
    }
    catch (...) {
        return OR_STATUS_ERROR;
    }
}

OR_RSLS_API OrStatus orRslsShaderLoadMemory(OrRslsSession *sessionHandle, const char *logicalName, const void *bytes, size_t length, OrRslsFormat format, OrRslsShader **out, OrRslsResult **result) {
    using namespace openrender::rsls::internal;
    if (result != nullptr)
        *result = nullptr;
    if (out == nullptr)
        return OR_STATUS_BAD_ARGUMENT;
    *out = nullptr;
    try {
        if (CCallScope::refuseReentry("orRslsShaderLoadMemory"))
            return OR_STATUS_ERROR;
        OrRslsSession *s = resolve(sessionHandle);
        if (s == nullptr)
            return refuseHandle(result, "orRslsShaderLoadMemory", "the session is not a live session handle (destroyed, or never one)");
        if (s->closed.load())
            return refuseHandle(result, "orRslsShaderLoadMemory", "the session is destroyed");
        // the bytes are copied before the engine sees them: the caller's buffer is never held, and the engine's reader gets a block it may
        // read to its end
        std::vector<unsigned char> copy;
        if (bytes != nullptr && length != 0)
            copy.assign(static_cast<const unsigned char *>(bytes), static_cast<const unsigned char *>(bytes) + length);
        return loadBytes(s, logicalName != nullptr ? logicalName : "", copy.data(), copy.size(), format, out, result, "orRslsShaderLoadMemory");
    }
    catch (const std::bad_alloc &) {
        return OR_STATUS_OUT_OF_MEMORY;
    }
    catch (...) {
        return OR_STATUS_ERROR;
    }
}

OR_RSLS_API void orRslsShaderRelease(OrRslsShader *shaderHandle) {
    using namespace openrender::rsls::internal;
    OrRslsShader *sh = resolve(shaderHandle);
    if (sh == nullptr)
        return;
    try {
        if (CCallScope::refuseReentry("orRslsShaderRelease"))
            return;
        if (!dropHandle(shaderHandle))
            return; // another thread released it first
        releaseShaderReference(sh);
    }
    catch (...) {
    }
}

OR_RSLS_API const char *orRslsShaderName(const OrRslsShader *sh) {
    const OrRslsShader *o = openrender::rsls::internal::resolve(sh);
    return o != nullptr ? o->name.c_str() : "";
}

OR_RSLS_API OrRslsShaderType orRslsShaderType(const OrRslsShader *sh) {
    const OrRslsShader *o = openrender::rsls::internal::resolve(sh);
    return o != nullptr ? o->type : (OrRslsShaderType)0;
}

OR_RSLS_API OrRslsFormat orRslsShaderFormat(const OrRslsShader *sh) {
    const OrRslsShader *o = openrender::rsls::internal::resolve(sh);
    return o != nullptr ? o->format : OR_RSLS_FORMAT_AUTO;
}

OR_RSLS_API uint64_t orRslsShaderContentHash(const OrRslsShader *sh) {
    const OrRslsShader *o = openrender::rsls::internal::resolve(sh);
    return o != nullptr ? o->contentHash : 0;
}

} // extern "C"
