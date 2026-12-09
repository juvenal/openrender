/**
 * Project: openRender
 *
 * File: imageInput.cpp
 *
 * Description:
 *   This file implements the functionality for imageInput.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	imageInput.cpp
//  Classes				:	-
//  Description			:	createImageInput() format-dispatch factory
//
////////////////////////////////////////////////////////////////////////
#include "imageInput.h"
#include "common/diagnostics.h"
#include "imageInputPng.h"
#include "imageInputRgbe.h"
#include "imageInputTiff.h"
#ifdef HAVE_OPENEXR
#include "imageInputExr.h"
#endif
#ifdef HAVE_OIIO
#include "imageInputOiio.h"
#endif

#include <stdio.h>
#include <string.h>

///////////////////////////////////////////////////////////////////////
// function				:	hasSuffix
// Description			:	Case-sensitive filename suffix match
// Return Value			:	TRUE if filename ends with suffix
// Comments				:
static bool hasSuffix(const char *filename, const char *suffix) {
    size_t flen = strlen(filename);
    size_t slen = strlen(suffix);

    if (slen > flen)
        return false;

    return strcmp(filename + (flen - slen), suffix) == 0;
}

///////////////////////////////////////////////////////////////////////
// Enum					:	ESourceFormat
// Description			:	What a filename's suffix says the source is. One table for both backends
//							(spec 048, FR-023): any other suffix, JPEG, TGA, BMP and WebP included, is
//							ESourceNone on both.
enum ESourceFormat { ESourceNone, ESourceTiff, ESourcePng, ESourceRgbe, ESourceExr };

///////////////////////////////////////////////////////////////////////
// function				:	hasTiffMagic
// Description			:	Whether the first bytes of filename are a TIFF header: II*\0 or MM\0* (classic) and II+\0 or MM\0+ (BigTIFF)
// Return Value			:	TRUE if the file is readable and starts that way
// Comments				:	Spec 060 (GitHub #265): a depth file the "shadow" and "zfile" displays write is a TIFF whatever its name
static bool hasTiffMagic(const char *filename) {
    FILE *file = fopen(filename, "rb");
    if (file == NULL)
        return false;

    unsigned char magic[4];
    const size_t numRead = fread(magic, 1, sizeof(magic), file);
    fclose(file);

    if (numRead != sizeof(magic))
        return false;

    const bool little = (magic[0] == 'I') && (magic[1] == 'I') && (magic[3] == 0x00) && (magic[2] == 0x2A || magic[2] == 0x2B);
    const bool big = (magic[0] == 'M') && (magic[1] == 'M') && (magic[2] == 0x00) && (magic[3] == 0x2A || magic[3] == 0x2B);

    return little || big;
}

///////////////////////////////////////////////////////////////////////
// function				:	sourceFormat
// Description			:	The suffix table (see data-model.md's Format Registration Table), and for a suffix it does not know only, the file's own first
//							bytes: a TIFF header gives ESourceTiff. A suffix the table knows is never second-guessed (a PNG named .tif is an ordinary TIFF read
//							error), and any other file keeps the refusal.
// Return Value			:	The format of filename
// Comments				:
static ESourceFormat sourceFormat(const char *filename) {
    if (hasSuffix(filename, ".tif") || hasSuffix(filename, ".tiff"))
        return ESourceTiff;

    if (hasSuffix(filename, ".png"))
        return ESourcePng;

    if (hasSuffix(filename, ".hdr") || hasSuffix(filename, ".pic"))
        return ESourceRgbe;

    if (hasSuffix(filename, ".exr"))
        return ESourceExr;

    if (hasTiffMagic(filename))
        return ESourceTiff;

    return ESourceNone;
}

///////////////////////////////////////////////////////////////////////
// function				:	createImageInput
// Description			:	Dispatch to the CImageInput subclass matching filename's
//							suffix (see data-model.md's Format Registration Table).
//							An unrecognized suffix returns NULL, unless the file
//							starts with a TIFF header (sourceFormat()).
// Return Value			:	A new CImageInput, or NULL. Ownership transfers to caller.
// Comments				:
CImageInput *createImageInput(const char *filename) {
    switch (sourceFormat(filename)) {
    case ESourceTiff:
        return new CTiffImageInput();

    case ESourcePng:
        return new CPngImageInput();

    case ESourceRgbe:
        return new CRgbeImageInput();

    case ESourceExr:
#ifdef HAVE_OPENEXR
        return new COpenExrImageInput();
#else
        error(CODE_BADTOKEN, "OpenEXR support not built into this binary: \"%s\"\n", filename);
        return NULL;
#endif

    case ESourceNone:
        break;
    }

    return NULL;
}

///////////////////////////////////////////////////////////////////////
// function				:	createImageInput
// Description			:	The backend-selecting overload (spec 048). Legacy is the function above.
//							OIIO uses the same suffix table; in a translation unit built without
//							HAVE_OIIO it reports that and returns NULL (the shape of the EXR message).
// Return Value			:	A new CImageInput, or NULL. Ownership transfers to caller.
// Comments				:
CImageInput *createImageInput(const char *filename, EImageBackend backend) {
    if (backend == EImageBackend::Legacy)
        return createImageInput(filename);

#ifdef HAVE_OIIO
    switch (sourceFormat(filename)) {
    case ESourceTiff:
        return new COiioImageInput(orimageio::Format::Tiff);

    case ESourcePng:
        return new COiioImageInput(orimageio::Format::Png);

    case ESourceRgbe:
        return new COiioImageInput(orimageio::Format::Rgbe);

    case ESourceExr:
#ifdef HAVE_OPENEXR
        return new COiioImageInput(orimageio::Format::OpenExr);
#else
        error(CODE_BADTOKEN, "OpenEXR support not built into this binary: \"%s\"\n", filename);
        return NULL;
#endif

    case ESourceNone:
        break;
    }

    return NULL;
#else
    error(CODE_BADTOKEN, OR_OIIO_NOT_BUILT_TEXT ": \"%s\"\n", filename);
    return NULL;
#endif
}

///////////////////////////////////////////////////////////////////////
// function				:	imageBackendAvailable
// Description			:	Whether this build can use the backend
// Return Value			:	TRUE for Legacy, and for OIIO only when built with HAVE_OIIO
// Comments				:
bool imageBackendAvailable(EImageBackend backend) {
    if (backend == EImageBackend::Legacy)
        return true;

#ifdef HAVE_OIIO
    return true;
#else
    return false;
#endif
}
