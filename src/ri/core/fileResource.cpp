/**
 * Project: openRender
 *
 * File: fileResource.cpp
 *
 * Description:
 *   This file implements the functionality for fileResource.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	fileResource.cpp
//  Classes				:	CFileResource
//  Description			:	Implementation
//
////////////////////////////////////////////////////////////////////////
#include <string.h>

#include "common/global.h"
#include "common/os.h"
#include "error.h"
#include "fileResource.h"
#include "common/formatVersion.h"

const char *filePhotonMap = "PhotonMap";
const char *fileIrradianceCache = "IrradianceCache";
const char *fileGatherCache = "GatherCache";
const char *fileTransparencyShadow = "TransparencyShadow";
const char *filePointCloud = "PointCloud";
const char *fileBrickMap = "BrickMap";

///////////////////////////////////////////////////////////////////////
// Class				:	CFileResource
// Method				:	CFileResource
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CFileResource::CFileResource(const char *n) {
    name = strdup(n);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CFileResource
// Method				:	~CFileResource
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CFileResource::~CFileResource() {
    free((void *)name);
}

///////////////////////////////////////////////////////////////////////
// Function				:	acceptSavedFileVersion
// Description			:	The version rule of a file being read (GitHub #427)
// Return Value			:	TRUE when the file is read
// Comments				:	version holds the header's MAJOR, MINOR and PATCH. A newer minor
//							of the same major is read with one warning per open; another
//							major is refused with an error naming both versions.
static int acceptSavedFileVersion(const char *name, const int *version) {
    switch (formatVersionVerdict(version[0], version[1], kSavedFileFormatMajor, kSavedFileFormatMinor)) {
        case EFormatVerdict::Readable:
            return TRUE;
        case EFormatVerdict::NewerMinor:
            warning(CODE_VERSION, "File \"%s\" was written in format %d.%d.%d, newer than the %d.%d this openRender reads: data it does not know is ignored\n", name, version[0], version[1], version[2], kSavedFileFormatMajor, kSavedFileFormatMinor);
            return TRUE;
        case EFormatVerdict::Unreadable:
        default:
            error(CODE_BADFILE, "File \"%s\" is of incompatible version (format %d.%d.%d; this openRender reads format %d.x)\n", name, version[0], version[1], version[2], kSavedFileFormatMajor);
            return FALSE;
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	ropen
// Description			:	Open a binary file
// Return Value			:	File handle is successful
// Comments				:	-
FILE *ropen(const char *name, const char *mode, const char *type, int probe) {
    FILE *f = fopen(name, mode);
    int i;

    if (f == NULL) {
        if (probe == FALSE)
            error(CODE_BADFILE, "Failed to open %s\n", name);
        return NULL;
    }

    if ((mode[0] == 'w') || (mode[1] == 'w')) {
        unsigned int magic = magicNumber;
        int version[4];

        fwrite(&magic, sizeof(int), 1, f);

        version[0] = kSavedFileFormatMajor;
        version[1] = kSavedFileFormatMinor;
        version[2] = kSavedFileFormatPatch;
        version[3] = sizeof(int *);

        fwrite(version, sizeof(int), 4, f);

        i = (int)strlen(type);
        fwrite(&i, sizeof(int), 1, f);
        fwrite(type, sizeof(char), i + 1, f);
    }
    else {
        unsigned int magic = 0;
        int version[4];
        char *t;

        if (fread(&magic, 1, sizeof(int), f) != 1) { /* read error */
        }

        if (magic != magicNumber) {
            if (magic == magicNumberReversed) {
                // This is a pixie file, but wrong endian
                // Always report file wordsize errors
                error(CODE_BADFILE, "File \"%s\" is binary incompatible (generated on a different endian machine)\n", name);
            }
            else if (probe == FALSE) {
                error(CODE_BADFILE, "File \"%s\" is binary incompatible\n", name);
            }
            fclose(f);
            return NULL;
        }

        if (fread(version, 3, sizeof(int), f) != 3) { /* read error */
        }

        // Always report file version errors
        if (!acceptSavedFileVersion(name, version)) {
            fclose(f);
            return NULL;
        }

        // intentionally read separately for backward compatibility
        if (fread(version + 3, 1, sizeof(int), f) != 1) { /* read error */
        }

        if (version[3] != sizeof(int *)) {
            // Always report file wordsize errors
            error(CODE_BADFILE, "File \"%s\" is binary incompatible (generated on a machine with different word size)\n", name);
            fclose(f);
            return NULL;
        }

        if (fread(&i, 1, sizeof(int), f) != 1) { /* read error */
        }
        t = (char *)alloca((i + 1) * sizeof(char));
        if (fread(t, i + 1, sizeof(char), f) != (size_t)(i + 1)) { /* read error */
        }

        if (strcmp(t, type) != 0) {
            if (probe == FALSE)
                error(CODE_BADFILE, "File \"%s\" is of unexpected type\n", name);
            fclose(f);
            return NULL;
        }
    }

    return f;
}

///////////////////////////////////////////////////////////////////////
// Function				:	ropen
// Description			:	Open a binary file
// Return Value			:	File handle is successful
// Comments				:	-
FILE *ropen(const char *name, char *type) {
    FILE *f = fopen(name, "rb");
    int i;
    unsigned int magic = 0;
    int version[4];

    if (f == NULL) {
        error(CODE_BADFILE, "Failed to open %s\n", name);
        return NULL;
    }

    if (fread(&magic, 1, sizeof(int), f) != 1) { /* read error */
    }

    if (magic != magicNumber) {
        if (magic == magicNumberReversed) {
            error(CODE_BADFILE, "File \"%s\" is binary incompatible (generated on a different endian machine)\n", name);
        }
        else {
            error(CODE_BADFILE, "File \"%s\" is binary incompatible\n", name);
        }
        fclose(f);
        return NULL;
    }

    if (fread(version, 3, sizeof(int), f) != 3) { /* read error */
    }

    if (!acceptSavedFileVersion(name, version)) {
        fclose(f);
        return NULL;
    }

    // intentionally read separately for backward compatibility
    if (fread(version + 3, 1, sizeof(int), f) != 1) { /* read error */
    }

    if (version[3] != sizeof(int *)) {
        error(CODE_BADFILE, "File \"%s\" is binary incompatible (generated on a machine with different word size)\n", name);
        fclose(f);
        return NULL;
    }

    if (fread(&i, 1, sizeof(int), f) != 1) { /* read error */
    }
    if (fread(type, i + 1, sizeof(char), f) != (size_t)(i + 1)) { /* read error */
    }

    return f;
}
