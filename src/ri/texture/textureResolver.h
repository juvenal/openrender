/**
 * Project: openRender
 *
 * File: textureResolver.h
 *
 * Description:
 *   The way Texturing finds the files it reads (spec 027, FR-007). Texturing may not call the
 *   renderer core, so a creator supplies a resolver: the renderer core's is CSearchPathResolver
 *   (src/ri/render/searchPathResolver.h), over a search path, and a test supplies its own.
 *
 *   A nullptr resolver given to a make* function or a loader means "no search path": the name is used as
 *   given (a path, or relative to the working directory) when the file exists, and nothing else is searched.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva@v2-labs.press>
 *
 * Copyright (c) 2025 - 2026, Juvenal A. Silva Jr.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef TEXTURERESOLVER_H
#define TEXTURERESOLVER_H

#include <string.h>

#include <stddef.h>

#include "common/global.h"
#include "common/os.h"
#include "imageInput.h" // CImageInfo

// An image a resolver gives Texturing from memory, in place of a file (spec 052, T1). `pixels` is the whole level-0 image in the source's
// native sample type (8-bit, 16-bit or float, as `info` says), row-major, `rowStride` bytes from the start of one row to the start of the next
// (at least width * numChannels * bytesPerSample). The memory belongs to the resolver and stays valid until the lookup that asked for it returns
// (Texturing copies it into its own buffer before it builds the mip levels).
struct CProvidedImage {
        CImageInfo info;
        const void *pixels = nullptr;
        size_t rowStride = 0;
};

// Finds texture-related files for Texturing, which may not call the renderer core
class CTextureFileResolver {
    public:
        virtual ~CTextureFileResolver() = default;

        // Gives `name` as an image in memory instead of a file (spec 052, T1; the shading runtime library's host holds its textures). Asked
        // before locate(): a true answer fills `out` and the texture is built from it, the same pyramid a decoded file gives (the same size
        // adjustment, the same reductions); false means "not mine" and the name is located as ever. The renderer's own resolver does not
        // override it, so its lookups are byte for byte what they were. Called before any arena lock is taken, from whichever thread loads
        // the texture, so it must be callable from several threads at once.
        virtual bool provideImage(const char *name, CProvidedImage &out) const {
            (void)name;
            (void)out;
            return false;
        }

        // Writes the full path of `name` into `result` (OS_MAX_PATH_LENGTH bytes) and returns TRUE
        // when the file exists; FALSE otherwise. Must be callable from several threads at once.
        virtual int locate(char *result, const char *name) const = 0;
};

// Locates `name` through `resolver`, which may be nullptr ("no search path", see above).
// Returns TRUE and fills `result` (OS_MAX_PATH_LENGTH bytes) when the file was found.
inline int textureLocate(const CTextureFileResolver *resolver, char *result, const char *name) {
    if (resolver != nullptr)
        return resolver->locate(result, name);

    // No search path: the name is used as given (a directory separator makes it a path; a bare name is
    // relative to the working directory) when the file exists. This is what the renderer core's locateFile does
    // with an empty search path and an empty temporary directory, which is how
    // tests/preview/test_data_keys.cpp reaches makeBrickMap() (a bare name, NULL path).
    if (name != nullptr && name[0] != '\0' && osFileExists(name)) {
        strncpy(result, name, OS_MAX_PATH_LENGTH - 1);
        result[OS_MAX_PATH_LENGTH - 1] = '\0';
        return TRUE;
    }
    return FALSE;
}

#endif
