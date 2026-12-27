/**
 * Project: openRender
 *
 * File: ri.cpp
 *
 * Description:
 *   This file implements the functionality for ri.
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
//  File				:	ri.cpp
//  Classes				:	-
//  Description			:	RenderMan Interface Implementation
//
////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////
// The RI implementation
#ifdef __clang__
#pragma clang diagnostic ignored "-Wvarargs"
#endif
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "common/containers.h"
#include "common/global.h"
#include "common/memory.h"
#include "common/os.h"
#include "delayedData.h"
#include "procDynamicLoadHook.h"
#include "common/diagnostics.h"
#include "logging.hpp"
#include "ri.h"
#include "riDiagnostics.h"
#include "riHooks.h"
#include "riInterface.h"
#include "riServices.h"
#include "ri_config.h"
#include "rib.h"

//////////////////////////////////////////////////////////////////
// The RI_* tokens are defined in common/riTokens.cpp (libRIBCommon)

// Error handling
RtInt RiLastError = RIE_NOERROR;

////////////////////////////////////////////////////////////////////////
// The cubic spline basis matrices — moved to src/common/rslConstants.cpp
// Declared extern in ri.h, defined in rslConstants.cpp (linked via openrendercommon).

////////////////////////////////////////////////////////////////////////
//
// Action begins here
//
////////////////////////////////////////////////////////////////////////
const unsigned int RENDERMAN_BLOCK = 1;
const unsigned int RENDERMAN_XFORM_BLOCK = RENDERMAN_BLOCK << 1;
const unsigned int RENDERMAN_ATTRIBUTE_BLOCK = RENDERMAN_XFORM_BLOCK << 1;
const unsigned int RENDERMAN_WORLD_BLOCK = RENDERMAN_ATTRIBUTE_BLOCK << 1;
const unsigned int RENDERMAN_FRAME_BLOCK = RENDERMAN_WORLD_BLOCK << 1;
const unsigned int RENDERMAN_OBJECT_BLOCK = RENDERMAN_FRAME_BLOCK << 1;
const unsigned int RENDERMAN_MOTION_BLOCK = RENDERMAN_OBJECT_BLOCK << 1;
const unsigned int RENDERMAN_SOLID_PRIMITIVE_BLOCK = RENDERMAN_MOTION_BLOCK << 1;
const unsigned int RENDERMAN_SOLID_INTERSECTION_BLOCK = RENDERMAN_SOLID_PRIMITIVE_BLOCK << 1;
const unsigned int RENDERMAN_SOLID_DIFFERENCE_BLOCK = RENDERMAN_SOLID_INTERSECTION_BLOCK << 1;
const unsigned int RENDERMAN_SOLID_UNION_BLOCK = RENDERMAN_SOLID_DIFFERENCE_BLOCK << 1;
const unsigned int RENDERMAN_RESOURCE_BLOCK = RENDERMAN_SOLID_UNION_BLOCK << 1;
const unsigned int RENDERMAN_ARCHIVE_BLOCK = RENDERMAN_RESOURCE_BLOCK << 1;

const unsigned int RENDERMAN_ALL_BLOCKS = RENDERMAN_BLOCK | RENDERMAN_XFORM_BLOCK | RENDERMAN_ATTRIBUTE_BLOCK | RENDERMAN_WORLD_BLOCK | RENDERMAN_FRAME_BLOCK | RENDERMAN_OBJECT_BLOCK | RENDERMAN_MOTION_BLOCK | RENDERMAN_SOLID_PRIMITIVE_BLOCK | RENDERMAN_SOLID_INTERSECTION_BLOCK | RENDERMAN_SOLID_DIFFERENCE_BLOCK | RENDERMAN_SOLID_UNION_BLOCK | RENDERMAN_RESOURCE_BLOCK | RENDERMAN_ARCHIVE_BLOCK;

// This is the blocks that options can be changed
const unsigned int VALID_OPTION_BLOCKS = RENDERMAN_BLOCK | RENDERMAN_FRAME_BLOCK | RENDERMAN_ARCHIVE_BLOCK;

// This is the blocks that attributes can be changed
const unsigned int VALID_ATTRIBUTE_BLOCKS = RENDERMAN_BLOCK | RENDERMAN_FRAME_BLOCK | RENDERMAN_WORLD_BLOCK | RENDERMAN_ARCHIVE_BLOCK | RENDERMAN_ATTRIBUTE_BLOCK | RENDERMAN_XFORM_BLOCK | RENDERMAN_SOLID_PRIMITIVE_BLOCK | RENDERMAN_OBJECT_BLOCK | RENDERMAN_MOTION_BLOCK | RENDERMAN_RESOURCE_BLOCK;
// Spec 035: the Bxdf statement is checked with its own mask, the attribute blocks without ObjectBegin (Q-R4): RISpec 3.2 section 5.10 allows no
// shader or attribute assignment inside an object definition, so check() refuses it there as any out-of-block request. Every other attribute
// call is refused there too since GitHub #207, through checkAttribute() and the object depth, which also covers a block nested in the object.
const unsigned int VALID_BXDF_BLOCKS = VALID_ATTRIBUTE_BLOCKS & ~RENDERMAN_OBJECT_BLOCK;

// This is the blocks that xforms can be changed
const unsigned int VALID_XFORM_BLOCKS = RENDERMAN_BLOCK | RENDERMAN_FRAME_BLOCK | RENDERMAN_WORLD_BLOCK | RENDERMAN_ARCHIVE_BLOCK | RENDERMAN_ATTRIBUTE_BLOCK | RENDERMAN_XFORM_BLOCK | RENDERMAN_SOLID_PRIMITIVE_BLOCK | RENDERMAN_OBJECT_BLOCK | RENDERMAN_MOTION_BLOCK | RENDERMAN_RESOURCE_BLOCK;

// This is the blocks that primitives can be issued
const unsigned int VALID_PRIMITIVE_BLOCKS = RENDERMAN_WORLD_BLOCK | RENDERMAN_ARCHIVE_BLOCK | RENDERMAN_ATTRIBUTE_BLOCK | RENDERMAN_XFORM_BLOCK | RENDERMAN_SOLID_PRIMITIVE_BLOCK | RENDERMAN_OBJECT_BLOCK | RENDERMAN_MOTION_BLOCK | RENDERMAN_RESOURCE_BLOCK;

// Global variables to convert calls to the vector form
static int initialized = FALSE;
static int nTokens, mTokens; // Parameter list info
static RtToken *tokens = NULL;
static RtPointer *values = NULL;
static CArray<int> blocks; // The block stack
static int addFramebuffer = FALSE;
static int frameRangeActive = FALSE;
static int frameBegin = 0;
static int frameEnd = 0;
static int frameStep = 0;
static int ignoreFrame = FALSE;
static long long skippedWorldBlocks = 0; // the world blocks the frame range left out (spec 067)
static int colorSamples = 3;      // The ColorSamples count of the frame being read: the floats of a Color or Opacity
static int savedColorSamples = 3; // The count FrameBegin found, which FrameEnd restores
static int currentBlock = 0;
static int allowedCommands = RENDERMAN_ALL_BLOCKS;
static int archiveNesting = 0;
static int objectDepth = 0; // > 0 between RiObjectBegin and RiObjectEnd, whatever blocks the object contains (GitHub #207)

CRiInterface *renderMan = NULL;      // This variable is exported for error reporting

// Test-facing override (see riHooks.h) -- ignores the rib-file/net-string args,
// matching existing behaviour for capture-only contexts.
static CRiInterface *(*s_contextFactory)() = nullptr;
// Registered once by rendererContext.cpp's static initializer; unset only in a
// build that never links the render domain at all.
static CRiInterface *(*s_defaultContextFactory)(const char *ribFile, const char *netString) = nullptr;
// Registered once by ribOut.cpp's static initializer; unset only in a build
// that never links the output domain.
static CRiInterface *(*s_ribOutFactory)(const char *name, FILE *stream) = nullptr;
// Registered by static initializers in each back-end's own translation unit (RiRegisterBackEnd); a handful at
// most, so a short list searched linearly. ri.cpp never names a back-end.
struct SRiBackEnd {
        const char *key;
        TRiBackEndFactory factory;
};
static std::vector<SRiBackEnd> &riBackEnds() {
    static std::vector<SRiBackEnd> backEnds; // function-local: usable from other translation units' static initializers
    return backEnds;
}
// The one light session (RiBeginBackEnd .. RiEndBackEnd): the standard services it began with and its context.
static CRiStandardSession *s_lightSession = nullptr;
static CRiInterface *s_lightContext = nullptr;

void RiSetContextFactory(CRiInterface *(*factory)()) {
    s_contextFactory = factory;
}

void RiRegisterDefaultContextFactory(CRiInterface *(*factory)(const char *ribFile, const char *netString)) {
    s_defaultContextFactory = factory;
}

void RiRegisterRibOutFactory(CRiInterface *(*factory)(const char *name, FILE *stream)) {
    s_ribOutFactory = factory;
}

void RiRegisterBackEnd(const char *key, TRiBackEndFactory factory) {
    for (SRiBackEnd &b : riBackEnds())
        if (strcmp(b.key, key) == 0) {
            b.factory = factory; // re-registration replaces
            return;
        }
    riBackEnds().push_back({key, factory});
}
int ignoreCommand = FALSE;    // This variable can be set to force ignore ri commands (used for conditional execution)
int insideRunProgram = FALSE; // Are we running inside a runprogram context

///////////////////////////////////////////////////////////////////////
// Function				:	check
// Description			:	Make sure the command is good for a given nesting
// Return Value			:	TRUE if the command should be ignored
// Comments				:
static inline int check(const char *fun, int scope) {
    if (ignoreFrame | ignoreCommand)
        return TRUE;

    if (scope & currentBlock & allowedCommands)
        return FALSE;

    if (allowedCommands != RENDERMAN_FRAME_BLOCK) {
        if (renderMan != NULL) {
            error(CODE_NESTING, "Bad scope for \"%s\"\n", fun);
        }
    }

    return TRUE;
}

///////////////////////////////////////////////////////////////////////
// Function				:	checkAttribute
// Description			:	check() for an attribute call: RISpec 3.2 section 5.10 allows none inside an Object block (RiBasis and
//							RiTrimCurve, which use check(), are the exceptions). Inside one it is refused as an out-of-scope request,
//							however deep in blocks the object contains it sits
// Return Value			:	TRUE if the command should be ignored
// Comments				:
static inline int checkAttribute(const char *fun, int scope) {
    return check(fun, objectDepth > 0 ? 0 : scope);
}

///////////////////////////////////////////////////////////////////////
// Function				:	extract
// Description			:	Extract a parameter from the command string
// Return Value			:
// Comments				:
static inline int extract(char *dest, const char *tag, const char *src) {
    const char *tmp, *tmpEnd;
    int length;

    if ((tmp = strstr(src, tag)) != NULL) {
        if ((tmpEnd = strchr(tmp + 1, ' ')) == NULL)
            tmpEnd = tmp + strlen(tmp);

        length = (int)(tmpEnd - tmp - strlen(tag));

        strncpy(dest, tmp + strlen(tag), length);
        dest[length] = '\0';
        return TRUE;
    }
    else {
        return FALSE;
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	getArgs
// Description			:	Read the parameter list and set nTokens,tokens,values
// Return Value			:
// Comments				:
static inline void getArgs(va_list args) {
    RtToken tmp;
    tmp = va_arg(args, RtToken);
    nTokens = 0;
    while (tmp != RI_NULL) {
        tokens[nTokens] = tmp;
        values[nTokens] = va_arg(args, RtPointer);
        nTokens++;
        if (nTokens == mTokens) {
            RtToken *ttokens = new RtToken[mTokens + 50];
            RtPointer *tvalues = new RtPointer[mTokens + 50];
            int i;

            for (i = 0; i < nTokens; i++) {
                ttokens[i] = tokens[i];
                tvalues[i] = values[i];
            }

            delete[] tokens;
            delete[] values;

            tokens = ttokens;
            values = tvalues;

            mTokens += 50;
        }
        tmp = va_arg(args, RtToken);
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	RiInit
// Description			:	Init the static variables
// Return Value			:
// Comments				:
static void RiInit() {
    if (initialized)
        return;

    nTokens = 0;
    mTokens = 0;
    tokens = NULL;
    values = NULL;
    currentBlock = 0;

    nTokens = 0;
    mTokens = 50;
    tokens = new RtToken[mTokens];
    values = new RtPointer[mTokens];
    currentBlock = RENDERMAN_BLOCK;
    objectDepth = 0;
    initialized = TRUE;
}

///////////////////////////////////////////////////////////////////////
// Function				:	RiTini
// Description			:	Ditch the allocated static variables
// Return Value			:
// Comments				:
static void RiTini() {
    if (tokens != NULL)
        delete[] tokens;
    if (values != NULL)
        delete[] values;
    initialized = FALSE;
}

// The light session: a named back-end's context without the full RiBegin() overhead (no .orenderrc, no display
// plugins, no network). The session slot is released again on every failure path.
CRiInterface *RiBeginBackEnd(const char *key, void *argument) {
    if (renderMan != NULL || s_lightSession != nullptr) {
        error(CODE_NESTING, "Already started\n");
        return nullptr;
    }
    TRiBackEndFactory factory = nullptr;
    for (const SRiBackEnd &b : riBackEnds())
        if (strcmp(b.key, key) == 0)
            factory = b.factory;
    if (factory == nullptr) {
        error(CODE_INCAPABLE, "Back-end \"%s\" is not available in this build (none registered)\n", key);
        return nullptr;
    }

    s_lightSession = new CRiStandardSession();
    RiInit();
    s_lightContext = factory(argument);
    riInstallContext(s_lightContext);
    return s_lightContext;
}

void RiEndBackEnd(CRiInterface *context) {
    if (context == nullptr || context != s_lightContext)
        return;
    delete context; // uninstalls it
    s_lightContext = nullptr;
    delete s_lightSession;
    s_lightSession = nullptr;
}

///////////////////////////////////////////////////////////////////////
//
// RenderMan Interface begins here
//
///////////////////////////////////////////////////////////////////////
EXTERN(RtToken)
RiDeclare(const char *name, const char *declaration) {
    if (check("RiDeclare", RENDERMAN_ALL_BLOCKS))
        return RI_NULL;

    renderMan->RiDeclare(name, declaration);

    return (RtToken)name;
}

EXTERN(RtContextHandle)
RiGetContext(void) {
    if (check("RiGetContext", RENDERMAN_BLOCK))
        return RI_NULL;

    return (RtContextHandle)renderMan;
}

EXTERN(RtVoid)
RiContext(RtContextHandle handle) {
    if (check("RiContext", RENDERMAN_BLOCK))
        return;

    renderMan = (CRiInterface *)handle;
    if (renderMan != NULL)
        riDiagnosticsAttach();
}

EXTERN(RtVoid)
RiBegin(RtToken name) {
    orender_log_init();
    if (renderMan != NULL) {
        error(CODE_NESTING, "Already started\n");
        return;
    }

    colorSamples = 3;
    savedColorSamples = 3;
    skippedWorldBlocks = 0;

    // Set for the CRibOut branches below; used to bootstrap
    // globalArena/declarations around the .orenderrc ribParse()
    // call further down, since CRibOut never goes through beginRenderer().
    bool ribOutMode = FALSE;

    // Resolve which registered implementation to construct -- see riHooks.h.
    // Neither lambda names CRendererContext or CRibOut; whichever domains a
    // given build actually links are what make s_defaultContextFactory /
    // s_ribOutFactory non-null in the first place.
    auto resolveContext = [&](const char *ribFile, const char *netString) -> bool {
        if (s_contextFactory)
            riInstallContext(s_contextFactory());
        else if (s_defaultContextFactory)
            riInstallContext(s_defaultContextFactory(ribFile, netString));
        else {
            error(CODE_INCAPABLE, "Full-render mode is not available in this build (no renderer context registered)\n");
            return false;
        }
        return true;
    };
    auto resolveRibOut = [&](const char *ribOutName, FILE *ribOutStream) -> bool {
        if (s_ribOutFactory)
            riInstallContext(s_ribOutFactory(ribOutName, ribOutStream));
        else {
            error(CODE_INCAPABLE, "RIB-output mode is not available in this build (no RIB writer registered)\n");
            return false;
        }
        return true;
    };

    // Parse the net string
    if (name != NULL) {
        if (name[0] == '#') {
            char riRibFile[OS_MAX_PATH_LENGTH];
            char riNetString[OS_MAX_PATH_LENGTH];
            int riRib, riNet;

            if (extract(riRibFile, "fbonly:", name))
                addFramebuffer = TRUE;

            if (extract(riRibFile, "frames:", name)) {
                if (sscanf(riRibFile, "%d:%d:%d", &frameBegin, &frameStep, &frameEnd) == 3) {
                    frameRangeActive = TRUE;
                }
                else if (sscanf(riRibFile, "%d:%d", &frameBegin, &frameEnd) == 2) {
                    frameStep = 0;
                    frameRangeActive = TRUE;
                }
                else if (sscanf(riRibFile, "%d", &frameBegin) == 1) {
                    frameEnd = frameBegin;
                    frameStep = 0;
                    frameRangeActive = TRUE;
                }
            }

            riRib = extract(riRibFile, "rib:", name);
            riNet = extract(riNetString, "net:", name);

            if (riRib & riNet) {
                if (!resolveContext(riRibFile, riNetString))
                    return;
            }
            else {
                if (!resolveContext(nullptr, nullptr))
                    return;
            }
        }
        else {
            if (!resolveRibOut(name, nullptr))
                return;
            ribOutMode = TRUE;
        }
    }
    else {
        char *runProgEnv = osEnvironment("OPENRENDER_RUNPROGRAM");
        if (runProgEnv != NULL) {
            // If we're a runprogram, we should be writing out to stdout
            if (!resolveRibOut(nullptr, stdout))
                return;
            ribOutMode = TRUE;
            insideRunProgram = TRUE;
        }
        else {
            if (!resolveContext(nullptr, nullptr))
                return;
        }
    }

    // Init the renderer
    RiInit();

    // Load renderer defaults from a .orenderrc RIB, if present, before any user RIBs.
    // This file is treated as pure RIB and is parsed into the same state as the main RIBs.
    const char *renderHome = osEnvironment("ORENDERHOME");
    if (renderHome != NULL) {
        char rcPath[OS_MAX_PATH_LENGTH];
        snprintf(rcPath, sizeof(rcPath), "%s/.orenderrc", renderHome);

        if (osFileExists(rcPath) == TRUE) {
            log_debug("Loading .orenderrc from '{}'", rcPath);

            // CRibOut never goes through CRenderer::beginRenderer(), so
            // globalArena/declarations are never initialized on
            // that path. ribParse() unconditionally touches both (via
            // arenaSave() and the parameter-list machinery in pl.cpp), so
            // bootstrap them here for CRibOut only: a standard Scene
            // Interface session (Graphics State's declarations and the
            // standard file search, riServices.h) and the arena. In the
            // renderer path beginRenderer() has done both already.
            if (ribOutMode) {
                CRiStandardSession session;
                globalArena.init();
                ribParse(rcPath, NULL);
                globalArena.tini();
            }
            else {
                ribParse(rcPath, NULL);
            }

            log_info("Loaded .orenderrc defaults from '{}'", rcPath);
        }
        else {
            log_debug("No .orenderrc found at '{}'", rcPath);
        }
    }
    else {
        log_debug("ORENDERHOME not set; skipping .orenderrc defaults");
    }

    // Alter the state if we're inside a runprogram
    if (insideRunProgram) {
        // We're also inside the world block already
        currentBlock = RENDERMAN_WORLD_BLOCK;
    }
}

EXTERN(RtVoid)
RiEnd(void) {

    // Alter the state if we're inside a runprogram
    if (insideRunProgram) {
        RiArchiveRecord(RI_VERBATIM, "\n\377");
        fflush(stdout);
        // We're also inside the world block already
        currentBlock = RENDERMAN_BLOCK;
    }

    if (check("RiEnd", RENDERMAN_BLOCK))
        return;

    if (currentBlock != RENDERMAN_BLOCK) {
        error(CODE_NESTING, "Matching RiBegin not found\n");
    }

    currentBlock = blocks.pop();

    colorSamples = 3;
    savedColorSamples = 3;

    // Ditch the statics
    RiTini();

    delete renderMan;
    renderMan = NULL;
}

// FrameBegin - End stuff
EXTERN(RtVoid)
RiFrameBegin(RtInt number) {
    if (check("RiFrameBegin", RENDERMAN_BLOCK | RENDERMAN_ARCHIVE_BLOCK))
        return;

    // ColorSamples is an option: a frame restores it (frames do not nest)
    savedColorSamples = colorSamples;

    if (frameRangeActive) {
        if ((number < frameBegin) || (number > frameEnd))
            ignoreFrame = TRUE;
        else if (frameStep > 1) {
            if (((number - frameBegin) % frameStep) != 0)
                ignoreFrame = TRUE;
        }
    }

    renderMan->RiFrameBegin(number);

    blocks.push(currentBlock);
    currentBlock = RENDERMAN_FRAME_BLOCK;
}

EXTERN(RtVoid)
RiFrameEnd(void) {

    ignoreFrame = FALSE;

    if (check("RiFrameEnd", RENDERMAN_FRAME_BLOCK))
        return;

    if (currentBlock != RENDERMAN_FRAME_BLOCK) {
        error(CODE_NESTING, "Matching RiFrameBegin not found\n");
        return;
    }

    renderMan->RiFrameEnd();

    colorSamples = savedColorSamples;

    currentBlock = blocks.pop();

    if (allowedCommands == RENDERMAN_FRAME_BLOCK)
        allowedCommands = RENDERMAN_ALL_BLOCKS;
}

// WorldBegin - End stuff
long long RiSkippedWorldBlocks() {
    return skippedWorldBlocks;
}

EXTERN(RtVoid)
RiWorldBegin(void) {
    // A world block a frame range leaves out still takes its place in the count of world blocks (spec 067, events.md)
    if (ignoreFrame && !ignoreCommand && (RENDERMAN_BLOCK | RENDERMAN_FRAME_BLOCK | RENDERMAN_ARCHIVE_BLOCK) & currentBlock & allowedCommands)
        skippedWorldBlocks++;

    if (check("RiWorldBegin", RENDERMAN_BLOCK | RENDERMAN_FRAME_BLOCK | RENDERMAN_ARCHIVE_BLOCK))
        return;

    renderMan->RiWorldBegin();

    blocks.push(currentBlock);
    currentBlock = RENDERMAN_WORLD_BLOCK;
}

EXTERN(RtVoid)
RiWorldEnd(void) {

    if (check("RiWorldEnd", RENDERMAN_WORLD_BLOCK))
        return;

    if (currentBlock != RENDERMAN_WORLD_BLOCK) {
        error(CODE_NESTING, "Matching RiWorldBegin not found\n");
        return;
    }

    renderMan->RiWorldEnd();

    currentBlock = blocks.pop();
}

EXTERN(RtVoid)
RiFormat(RtInt xres, RtInt yres, RtFloat aspect) {
    if (check("RiFormat", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiFormat(xres, yres, aspect);
}

EXTERN(RtVoid)
RiFrameAspectRatio(RtFloat aspect) {
    if (check("RiFrameAspectRatio", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiFrameAspectRatio(aspect);
}

EXTERN(RtVoid)
RiScreenWindow(RtFloat left, RtFloat right, RtFloat bot, RtFloat top) {
    if (check("RiScreenWindow", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiScreenWindow(left, right, bot, top);
}

EXTERN(RtVoid)
RiCropWindow(RtFloat xmin, RtFloat xmax, RtFloat ymin, RtFloat ymax) {
    if (check("RiCropWindow", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiCropWindow(xmin, xmax, ymin, ymax);
}

EXTERN(RtVoid)
RiProjection(const char *name, ...) {
    va_list args;
    va_start(args, name);
    getArgs(args);
    RiProjectionV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiProjectionV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiProjection", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiProjectionV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiClipping(RtFloat hither, RtFloat yon) {
    if (check("RiClipping", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiClipping(hither, yon);
}

EXTERN(RtVoid)
RiClippingPlane(RtFloat x, RtFloat y, RtFloat z, RtFloat nx, RtFloat ny, RtFloat nz) {
    if (check("RiClippingPlane", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiClippingPlane(x, y, z, nx, ny, nz);
}

EXTERN(RtVoid)
RiDepthOfField(RtFloat fstop, RtFloat focallength, RtFloat focaldistance) {
    if (check("RiDepthOfField", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiDepthOfField(fstop, focallength, focaldistance);
}

EXTERN(RtVoid)
RiShutter(RtFloat smin, RtFloat smax) {
    if (check("RiShutter", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiShutter(smin, smax);
}

EXTERN(RtVoid)
RiPixelVariance(RtFloat variation) {
    if (check("RiPixelVariance", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiPixelVariance(variation);
}

EXTERN(RtVoid)
RiPixelSamples(RtFloat xsamples, RtFloat ysamples) {
    if (check("RiPixelSamples", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiPixelSamples(xsamples, ysamples);
}

EXTERN(RtVoid)
RiPixelFilter(RtFilterFunc function, RtFloat xwidth, RtFloat ywidth) {
    if (check("RiPixelFilter", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiPixelFilter(function, xwidth, ywidth);
}

EXTERN(RtVoid)
RiExposure(RtFloat gain, RtFloat gamma) {
    if (check("RiExposure", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiExposure(gain, gamma);
}

EXTERN(RtVoid)
RiImager(const char *name, ...) {
    va_list args;

    va_start(args, name);
    getArgs(args);
    RiImagerV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiImagerV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiImager", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiImagerV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiQuantize(RtToken type, RtInt one, RtInt qmin, RtInt qmax, RtFloat ampl) {
    if (check("RiQuantize", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiQuantize(type, one, qmin, qmax, ampl);
}

EXTERN(RtVoid)
RiDisplay(const char *name, RtToken type, RtToken mode, ...) {
    va_list args;

    va_start(args, mode);
    getArgs(args);
    RiDisplayV(name, type, mode, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiDisplayV(const char *name, RtToken type, RtToken mode, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiDisplay", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiDisplayV(name, type, mode, n, tokens, params);
}

bool riAddFramebuffer() { return addFramebuffer != FALSE; }

EXTERN(RtVoid)
RiCustomDisplay(const char *name, RtToken mode, RtDisplayStartFunction startFunc, RtDisplayDataFunction dataFunc, RtDisplayFinishFunction endFunc, ...) {
    va_list args;

    va_start(args, endFunc);
    getArgs(args);
    RiCustomDisplayV(name, mode, startFunc, dataFunc, endFunc, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiCustomDisplayV(const char *name, RtToken mode, RtDisplayStartFunction startFunc, RtDisplayDataFunction dataFunc, RtDisplayFinishFunction endFunc, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiCustomDisplay", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiCustomDisplayV(name, mode, startFunc, dataFunc, endFunc, n, tokens, params);
}

EXTERN(RtVoid)
RiDisplayChannel(RtToken channel, ...) {
    va_list args;

    va_start(args, channel);
    getArgs(args);
    RiDisplayChannelV(channel, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiDisplayChannelV(RtToken channel, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiDisplayChannel", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiDisplayChannelV(channel, n, tokens, params);
}

// Various filters

// Filter functions moved to src/common/rslConstants.cpp:
//   RiGaussianFilter, RiBoxFilter, RiTriangleFilter, RiCatmullRomFilter,
//   RiMitchellFilter, RiBesselFilter, RiSincFilter, RiBlackmanHarrisFilter
// They are declared extern in ri.h and linked via openrendercommon.

// RiBlackmanHarrisFilter, RiMitchellFilter, RiSincFilter, RiBesselFilter
// moved to src/common/rslConstants.cpp (linked via openrendercommon)

EXTERN(RtFloat)
RiDiskFilter(RtFloat x, RtFloat y, RtFloat xwidth, RtFloat ywidth) {
    const float xc = x / xwidth;
    const float yc = y / ywidth;
    const float d = xc * xc + yc * yc;

    return (d <= 0.25f) ? 1.0f : 0.0f;
}

// Step-filter functions (RiGaussianStepFilter, RiCatmullRomStepFilter,
// RiMitchellStepFilter, RiTriangleStepFilter, RiBoxStepFilter) moved to
// src/common/rslConstants.cpp: shaderPl.cpp (libshader_shading) references
// RiCatmullRomStepFilter directly, so it must live where it links even into
// binaries (e.g. sloinfo) that don't link libri.
// They are declared extern in ri.h and linked via openrendercommon.

EXTERN(RtVoid)
RiHider(RtToken type, ...) {
    va_list args;

    va_start(args, type);
    getArgs(args);
    RiHiderV(type, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiHiderV(RtToken type, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiHider", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiHiderV(type, n, tokens, params);
}

EXTERN(RtVoid)
RiIntegrator(RtToken name, ...) {
    va_list args;

    va_start(args, name);
    getArgs(args);
    RiIntegratorV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiIntegratorV(RtToken name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiIntegrator", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiIntegratorV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiColorSamples(RtInt N, RtFloat *nRGB, RtFloat *RGBn) {
    if (check("RiColorSamples", VALID_OPTION_BLOCKS))
        return;

    if (N >= 1)
        colorSamples = N;

    renderMan->RiColorSamples(N, nRGB, RGBn);
}

// The ColorSamples count the RIB Color and Opacity statements take (rib.y), kept here and not read back from the
// renderer's options: the Scene Interface knows no renderer core.
int ribColorSamples() {
    return colorSamples;
}

EXTERN(RtVoid)
RiRelativeDetail(RtFloat relativedetail) {
    if (check("RiRelativeDetail", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiRelativeDetail(relativedetail);
}

EXTERN(RtVoid)
RiOption(const char *name, ...) {
    va_list args;

    // init if necessary (for gz options)
    if (!initialized)
        RiInit();

    va_start(args, name);
    getArgs(args);
    RiOptionV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiOptionV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {

    // This section allows us to parse RibOut options before RiBegin, to match the standard
    if (renderMan == NULL) {
        extern int preferCompressedRibOut;

        // Check the rib format options
        if (strcmp(name, RI_RIB) == 0) {
            for (int i = 0; i < n; i++) {
                if (strcmp(tokens[i], RI_COMPRESSION) == 0) {
                    char *val = ((char **)params[i])[0];
                    if (strcmp(val, "gzip") == 0) {
                        preferCompressedRibOut = TRUE;
                    }
                    else if (strcmp(val, "none") == 0) {
                        preferCompressedRibOut = FALSE;
                    }
                    else {
                        error(CODE_BADTOKEN, "Unknown compression type \"%s\"\n", val);
                    }
                }
            }
        }
        return;
    }

    if (check("RiOption", VALID_OPTION_BLOCKS))
        return;

    renderMan->RiOptionV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiAttributeBegin(void) {
    if (checkAttribute("RiAttributeBegin", RENDERMAN_BLOCK | RENDERMAN_FRAME_BLOCK | RENDERMAN_WORLD_BLOCK | RENDERMAN_ATTRIBUTE_BLOCK | RENDERMAN_XFORM_BLOCK | RENDERMAN_SOLID_PRIMITIVE_BLOCK | RENDERMAN_RESOURCE_BLOCK | RENDERMAN_ARCHIVE_BLOCK))
        return;

    renderMan->RiAttributeBegin();

    blocks.push(currentBlock);
    currentBlock = RENDERMAN_ATTRIBUTE_BLOCK;
}

EXTERN(RtVoid)
RiAttributeEnd(void) {
    if (check("RiAttributeEnd", RENDERMAN_ATTRIBUTE_BLOCK))
        return;

    if (currentBlock != RENDERMAN_ATTRIBUTE_BLOCK) {
        error(CODE_NESTING, "Matching RiAttributeBegin not found\n");
        return;
    }

    renderMan->RiAttributeEnd();

    currentBlock = blocks.pop();
}

EXTERN(RtVoid)
RiColor(RtColor Cs) {
    if (checkAttribute("RiColor", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiColor(Cs);
}

EXTERN(RtVoid)
RiOpacity(RtColor Cs) {
    if (checkAttribute("RiOpacity", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiOpacity(Cs);
}

EXTERN(RtVoid)
RiTextureCoordinates(RtFloat s1, RtFloat t1, RtFloat s2, RtFloat t2, RtFloat s3, RtFloat t3, RtFloat s4, RtFloat t4) {
    if (checkAttribute("RiTextureCoordinates", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiTextureCoordinates(s1, t1, s2, t2, s3, t3, s4, t4);
}

EXTERN(RtLightHandle)
RiLightSource(const char *name, ...) {
    RtLightHandle handle;
    va_list args;

    va_start(args, name);
    getArgs(args);
    handle = RiLightSourceV(name, nTokens, tokens, values);
    va_end(args);

    return handle;
}

EXTERN(RtLightHandle)
RiLightSourceV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (checkAttribute("RiLightSource", VALID_ATTRIBUTE_BLOCKS))
        return NULL;

    return (RtLightHandle)renderMan->RiLightSourceV(name, n, tokens, params);
}

EXTERN(RtLightHandle)
RiAreaLightSource(const char *name, ...) {
    RtLightHandle handle;
    va_list args;

    va_start(args, name);
    getArgs(args);
    handle = RiAreaLightSourceV(name, nTokens, tokens, values);
    va_end(args);

    return handle;
}

EXTERN(RtLightHandle)
RiAreaLightSourceV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (checkAttribute("RiAreaLightSource", VALID_ATTRIBUTE_BLOCKS))
        return NULL;

    return (RtLightHandle)renderMan->RiAreaLightSourceV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiIlluminate(RtLightHandle light, RtBoolean onoff) {
    if (checkAttribute("RiIlluminate", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiIlluminate(light, onoff);
}

EXTERN(RtVoid)
RiSurface(const char *name, ...) {
    va_list args;

    va_start(args, name);
    getArgs(args);
    RiSurfaceV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiSurfaceV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (checkAttribute("RiSurface", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiSurfaceV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiBxdf(RtToken name, RtToken handle, ...) {
    va_list args;

    va_start(args, handle);
    getArgs(args);
    RiBxdfV(name, handle, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiBxdfV(RtToken name, RtToken handle, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (checkAttribute("RiBxdf", VALID_BXDF_BLOCKS))
        return;

    renderMan->RiBxdfV(name, handle, n, tokens, params);
}

// Pattern "name" "handle" <parameters> (spec 034): a node of a shader network. Valid wherever Bxdf is, and refused inside ObjectBegin
// (RISpec 3.2 section 5.10, GitHub #207)
EXTERN(RtVoid)
RiPattern(RtToken name, RtToken handle, ...) {
    va_list args;

    va_start(args, handle);
    getArgs(args);
    RiPatternV(name, handle, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiPatternV(RtToken name, RtToken handle, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (checkAttribute("RiPattern", VALID_BXDF_BLOCKS))
        return;

    renderMan->RiPatternV(name, handle, n, tokens, params);
}

EXTERN(RtVoid)
RiAtmosphere(const char *name, ...) {
    va_list args;

    va_start(args, name);
    getArgs(args);
    RiAtmosphereV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiAtmosphereV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (checkAttribute("RiAtmosphere", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiAtmosphereV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiInterior(const char *name, ...) {
    va_list args;

    va_start(args, name);
    getArgs(args);
    RiInteriorV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiInteriorV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (checkAttribute("RiInterior", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiInteriorV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiExterior(const char *name, ...) {
    va_list args;

    va_start(args, name);
    getArgs(args);
    RiExteriorV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiExteriorV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (checkAttribute("RiExterior", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiExteriorV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiShadingRate(RtFloat size) {
    if (checkAttribute("RiShadingRate", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiShadingRate(size);
}

EXTERN(RtVoid)
RiShadingInterpolation(RtToken type) {
    if (checkAttribute("RiShadingInterpolation", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiShadingInterpolation(type);
}

EXTERN(RtVoid)
RiMatte(RtBoolean onoff) {
    if (checkAttribute("RiMatte", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiMatte(onoff);
}

EXTERN(RtVoid)
RiBound(RtBound bound) {
    if (checkAttribute("RiBound", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiBound(bound);
}

EXTERN(RtVoid)
RiDetail(RtBound bound) {
    if (checkAttribute("RiDetail", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiDetail(bound);
}

EXTERN(RtVoid)
RiDetailRange(RtFloat minvis, RtFloat lowtran, RtFloat uptran, RtFloat maxvis) {
    if (checkAttribute("RiDetailRange", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiDetailRange(minvis, lowtran, uptran, maxvis);
}

EXTERN(RtVoid)
RiGeometricApproximation(RtToken type, RtFloat value) {
    if (checkAttribute("RiGeometricApproximation", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiGeometricApproximation(type, value);
}

EXTERN(RtVoid)
RiGeometricRepresentation(RtToken type) {
    if (checkAttribute("RiGeometricRepresentation", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiGeometricRepresentation(type);
}

EXTERN(RtVoid)
RiOrientation(RtToken orientation) {
    if (checkAttribute("RiOrientation", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiOrientation(orientation);
}

EXTERN(RtVoid)
RiReverseOrientation(void) {
    if (checkAttribute("RiReverseOrientation", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiReverseOrientation();
}

EXTERN(RtVoid)
RiSides(RtInt nsides) {
    if (checkAttribute("RiSides", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiSides(nsides);
}

EXTERN(RtVoid)
RiIdentity(void) {
    if (check("RiIdentity", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiIdentity();
}

EXTERN(RtVoid)
RiTransform(RtMatrix transform) {
    if (check("RiTransform", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiTransform(transform);
}

EXTERN(RtVoid)
RiConcatTransform(RtMatrix transform) {
    if (check("RiConcatTransform", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiConcatTransform(transform);
}

EXTERN(RtVoid)
RiPerspective(RtFloat fov) {
    if (check("RiPerspective", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiPerspective(fov);
}

EXTERN(RtVoid)
RiTranslate(RtFloat dx, RtFloat dy, RtFloat dz) {
    if (check("RiTranslate", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiTranslate(dx, dy, dz);
}

EXTERN(RtVoid)
RiRotate(RtFloat angle, RtFloat dx, RtFloat dy, RtFloat dz) {
    if (check("RiRotate", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiRotate(angle, dx, dy, dz);
}

EXTERN(RtVoid)
RiScale(RtFloat dx, RtFloat dy, RtFloat dz) {
    if (check("RiScale", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiScale(dx, dy, dz);
}

EXTERN(RtVoid)
RiSkew(RtFloat angle, RtFloat dx1, RtFloat dy1, RtFloat dz1, RtFloat dx2, RtFloat dy2, RtFloat dz2) {
    if (check("RiSkew", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiSkew(angle, dx1, dy1, dz1, dx2, dy2, dz2);
}

EXTERN(RtVoid)
RiDeformation(const char *name, ...) {
    va_list args;

    va_start(args, name);
    getArgs(args);
    RiDeformationV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiDeformationV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiDeformation", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiDeformationV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiDisplacement(const char *name, ...) {
    va_list args;

    va_start(args, name);
    getArgs(args);
    RiDisplacementV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiDisplacementV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {

    // We treat displacement as an attribute, not an xform
    if (checkAttribute("RiDisplacement", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiDisplacementV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiCoordinateSystem(RtToken space) {
    if (check("RiCoordinateSystem", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiCoordinateSystem(space);
}

EXTERN(RtVoid)
RiCoordSysTransform(RtToken space) {
    if (check("RiCoordSysTransform", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiCoordSysTransform(space);
}

EXTERN(RtPoint *)
RiTransformPoints(RtToken fromspace, RtToken tospace, RtInt npoints, RtPoint *points) {
    if (check("RiTransformPoints", RENDERMAN_ALL_BLOCKS))
        return NULL;

    return renderMan->RiTransformPoints(fromspace, tospace, npoints, points);
}

EXTERN(RtVoid)
RiTransformBegin(void) {
    if (check("RiTransformBegin", VALID_XFORM_BLOCKS))
        return;

    renderMan->RiTransformBegin();

    blocks.push(currentBlock);
    currentBlock = RENDERMAN_XFORM_BLOCK;
}

EXTERN(RtVoid)
RiTransformEnd(void) {
    if (check("RiTransformEnd", RENDERMAN_XFORM_BLOCK))
        return;

    if (currentBlock != RENDERMAN_XFORM_BLOCK) {
        error(CODE_NESTING, "Matching RiTransformBegin not found\n");
        return;
    }

    renderMan->RiTransformEnd();

    currentBlock = blocks.pop();
}

EXTERN(RtVoid)
RiAttribute(const char *name, ...) {
    va_list args;

    va_start(args, name);
    getArgs(args);
    RiAttributeV(name, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiAttributeV(const char *name, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (checkAttribute("RiAttribute", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiAttributeV(name, n, tokens, params);
}

EXTERN(RtVoid)
RiPolygon(RtInt nvertices, ...) {
    va_list args;

    va_start(args, nvertices);
    getArgs(args);
    RiPolygonV(nvertices, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiPolygonV(RtInt nvertices, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiPolygon", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiPolygonV(nvertices, n, tokens, params);
}

EXTERN(RtVoid)
RiGeneralPolygon(RtInt nloops, RtInt *nverts, ...) {
    va_list args;

    va_start(args, nverts);
    getArgs(args);
    RiGeneralPolygonV(nloops, nverts, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiGeneralPolygonV(RtInt nloops, RtInt *nverts, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiGeneralPolygon", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiGeneralPolygonV(nloops, nverts, n, tokens, params);
}

EXTERN(RtVoid)
RiPointsPolygons(RtInt npolys, RtInt *nverts, RtInt *verts, ...) {
    va_list args;

    va_start(args, verts);
    ;
    getArgs(args);
    RiPointsPolygonsV(npolys, nverts, verts, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiPointsPolygonsV(RtInt npolys, RtInt *nverts, RtInt *verts, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiPointsPolygons", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiPointsPolygonsV(npolys, nverts, verts, n, tokens, params);
}

EXTERN(RtVoid)
RiPointsGeneralPolygons(RtInt npolys, RtInt *nloops, RtInt *nverts, RtInt *verts, ...) {
    va_list args;

    va_start(args, verts);
    getArgs(args);
    RiPointsGeneralPolygonsV(npolys, nloops, nverts, verts, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiPointsGeneralPolygonsV(RtInt npolys, RtInt *nloops, RtInt *nverts, RtInt *verts, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiPointsGeneralPolygons", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiPointsGeneralPolygonsV(npolys, nloops, nverts, verts, n, tokens, params);
}

EXTERN(RtVoid)
RiBasis(RtBasis ubasis, RtInt ustep, RtBasis vbasis, RtInt vstep) {
    if (check("RiBasis", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiBasis(ubasis, ustep, vbasis, vstep);
}

EXTERN(RtVoid)
RiPatch(RtToken type, ...) {
    va_list args;

    va_start(args, type);
    getArgs(args);
    RiPatchV(type, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiPatchV(RtToken type, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiPatch", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiPatchV(type, n, tokens, params);
}

EXTERN(RtVoid)
RiPatchMesh(RtToken type, RtInt nu, RtToken uwrap, RtInt nv, RtToken vwrap, ...) {
    va_list args;

    va_start(args, vwrap);
    getArgs(args);
    RiPatchMeshV(type, nu, uwrap, nv, vwrap, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiPatchMeshV(RtToken type, RtInt nu, RtToken uwrap, RtInt nv, RtToken vwrap, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiPatchMesh", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiPatchMeshV(type, nu, uwrap, nv, vwrap, n, tokens, params);
}

EXTERN(RtVoid)
RiNuPatch(RtInt nu, RtInt uorder, RtFloat *uknot, RtFloat umin, RtFloat umax, RtInt nv, RtInt vorder, RtFloat *vknot, RtFloat vmin, RtFloat vmax, ...) {
    va_list args;

    va_start(args, vmax);
    getArgs(args);
    RiNuPatchV(nu, uorder, uknot, umin, umax, nv, vorder, vknot, vmin, vmax, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiNuPatchV(RtInt nu, RtInt uorder, RtFloat *uknot, RtFloat umin, RtFloat umax, RtInt nv, RtInt vorder, RtFloat *vknot, RtFloat vmin, RtFloat vmax, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiNuPatch", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiNuPatchV(nu, uorder, uknot, umin, umax, nv, vorder, vknot, vmin, vmax, n, tokens, params);
}

EXTERN(RtVoid)
RiTrimCurve(RtInt nloops, RtInt *ncurves, RtInt *order, RtFloat *knot, RtFloat *amin, RtFloat *amax, RtInt *n, RtFloat *u, RtFloat *v, RtFloat *w) {

    // Trim curve is an attribute
    if (check("RiTrimCurve", VALID_ATTRIBUTE_BLOCKS))
        return;

    renderMan->RiTrimCurve(nloops, ncurves, order, knot, amin, amax, n, u, v, w);
}

EXTERN(RtVoid)
RiSphere(RtFloat radius, RtFloat zmin, RtFloat zmax, RtFloat thetamax, ...) {
    va_list args;

    va_start(args, thetamax);
    getArgs(args);
    RiSphereV(radius, zmin, zmax, thetamax, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiSphereV(RtFloat radius, RtFloat zmin, RtFloat zmax, RtFloat thetamax, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiSphere", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiSphereV(radius, zmin, zmax, thetamax, n, tokens, params);
}

EXTERN(RtVoid)
RiCone(RtFloat height, RtFloat radius, RtFloat thetamax, ...) {
    va_list args;

    va_start(args, thetamax);
    getArgs(args);
    RiConeV(height, radius, thetamax, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiConeV(RtFloat height, RtFloat radius, RtFloat thetamax, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiCone", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiConeV(height, radius, thetamax, n, tokens, params);
}

EXTERN(RtVoid)
RiCylinder(RtFloat radius, RtFloat zmin, RtFloat zmax, RtFloat thetamax, ...) {
    va_list args;

    va_start(args, thetamax);
    getArgs(args);
    RiCylinderV(radius, zmin, zmax, thetamax, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiCylinderV(RtFloat radius, RtFloat zmin, RtFloat zmax, RtFloat thetamax, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiCylinder", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiCylinderV(radius, zmin, zmax, thetamax, n, tokens, params);
}

EXTERN(RtVoid)
RiHyperboloid(RtPoint point1, RtPoint point2, RtFloat thetamax, ...) {
    va_list args;

    va_start(args, thetamax);
    getArgs(args);
    RiHyperboloidV(point1, point2, thetamax, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiHyperboloidV(RtPoint point1, RtPoint point2, RtFloat thetamax, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiHyperboloid", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiHyperboloidV(point1, point2, thetamax, n, tokens, params);
}

EXTERN(RtVoid)
RiParaboloid(RtFloat rmax, RtFloat zmin, RtFloat zmax, RtFloat thetamax, ...) {
    va_list args;

    va_start(args, thetamax);
    getArgs(args);
    RiParaboloidV(rmax, zmin, zmax, thetamax, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiParaboloidV(RtFloat radius, RtFloat zmin, RtFloat zmax, RtFloat thetamax, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiParaboloid", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiParaboloidV(radius, zmin, zmax, thetamax, n, tokens, params);
}

EXTERN(RtVoid)
RiDisk(RtFloat height, RtFloat radius, RtFloat thetamax, ...) {
    va_list args;

    va_start(args, thetamax);
    getArgs(args);
    RiDiskV(height, radius, thetamax, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiDiskV(RtFloat height, RtFloat radius, RtFloat thetamax, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiDisk", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiDiskV(height, radius, thetamax, n, tokens, params);
}

EXTERN(RtVoid)
RiTorus(RtFloat majorrad, RtFloat minorrad, RtFloat phimin, RtFloat phimax, RtFloat thetamax, ...) {
    va_list args;

    va_start(args, thetamax);
    getArgs(args);
    RiTorusV(majorrad, minorrad, phimin, phimax, thetamax, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiTorusV(RtFloat majorrad, RtFloat minorrad, RtFloat phimin, RtFloat phimax, RtFloat thetamax, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiTorus", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiTorusV(majorrad, minorrad, phimin, phimax, thetamax, n, tokens, params);
}

EXTERN(RtVoid)
RiCurves(RtToken degree, RtInt ncurves, RtInt nverts[], RtToken wrap, ...) {
    va_list args;

    va_start(args, wrap);
    getArgs(args);
    RiCurvesV(degree, ncurves, nverts, wrap, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiCurvesV(RtToken degree, RtInt ncurves, RtInt nverts[], RtToken wrap, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiCurves", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiCurvesV(degree, ncurves, nverts, wrap, n, tokens, params);
}

EXTERN(RtVoid)
RiProcedural(void *data, RtBound bound, RtVoid (*subdivfunc)(void *, RtFloat), RtVoid (*freefunc)(void *)) {
    if (check("RiProcedural", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiProcedural(data, bound, subdivfunc, freefunc);
}

EXTERN(RtVoid)
RiGeometry(RtToken type, ...) {
    va_list args;

    va_start(args, type);
    getArgs(args);
    RiGeometryV(type, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiGeometryV(RtToken type, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiGeometry", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiGeometryV(type, n, tokens, params);
}

EXTERN(RtVoid)
RiPoints(RtInt npts, ...) {
    va_list args;

    va_start(args, npts);
    getArgs(args);
    RiPointsV(npts, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiPointsV(RtInt npts, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiPoints", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiPointsV(npts, n, tokens, params);
}

EXTERN(RtVoid)
RiSubdivisionMesh(RtToken scheme, RtInt nfaces, RtInt nvertices[], RtInt vertices[], RtInt ntags, RtToken tags[], RtInt nargs[], RtInt intargs[], RtFloat floatargs[], ...) {
    va_list args;

    va_start(args, floatargs);
    getArgs(args);
    RiSubdivisionMeshV(scheme, nfaces, nvertices, vertices, ntags, tags, nargs, intargs, floatargs, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiSubdivisionMeshV(RtToken scheme, RtInt nfaces, RtInt nvertices[], RtInt vertices[], RtInt ntags, RtToken tags[], RtInt nargs[], RtInt intargs[], RtFloat floatargs[], RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiSubdivisionMesh", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiSubdivisionMeshV(scheme, nfaces, nvertices, vertices, ntags, tags, nargs, intargs, floatargs, n, tokens, params);
}

EXTERN(RtVoid)
RiHierarchicalSubdivisionMesh(RtToken scheme, RtInt nfaces, RtInt nvertices[], RtInt vertices[], RtInt ntags, RtToken tags[], RtInt nargs[], RtInt intargs[], RtFloat floatargs[], RtInt noverrides, RtInt overrideFaceIndex[], RtInt overrideLevel[], RtToken overrideTags[], RtFloat overrideValues[], ...) {
    va_list args;

    va_start(args, overrideValues);
    getArgs(args);
    RiHierarchicalSubdivisionMeshV(scheme, nfaces, nvertices, vertices, ntags, tags, nargs, intargs, floatargs, noverrides, overrideFaceIndex, overrideLevel, overrideTags, overrideValues, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiHierarchicalSubdivisionMeshV(RtToken scheme, RtInt nfaces, RtInt nvertices[], RtInt vertices[], RtInt ntags, RtToken tags[], RtInt nargs[], RtInt intargs[], RtFloat floatargs[], RtInt noverrides, RtInt overrideFaceIndex[], RtInt overrideLevel[], RtToken overrideTags[], RtFloat overrideValues[], RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiHierarchicalSubdivisionMesh", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiHierarchicalSubdivisionMeshV(scheme, nfaces, nvertices, vertices, ntags, tags, nargs, intargs, floatargs, noverrides, overrideFaceIndex, overrideLevel, overrideTags, overrideValues, n, tokens, params);
}

EXTERN(RtVoid)
RiBlobby(RtInt nleaf, RtInt ncode, RtInt code[], RtInt nflt, RtFloat flt[], RtInt nstr, RtString str[], ...) {
    va_list args;

    va_start(args, str);
    getArgs(args);
    RiBlobbyV(nleaf, ncode, code, nflt, flt, nstr, str, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiBlobbyV(RtInt nleaf, RtInt ncode, RtInt code[], RtInt nflt, RtFloat flt[], RtInt nstr, RtString str[], RtInt n, RtToken tokens[], RtPointer params[]) {

    if (check("RiBlobby", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiBlobbyV(nleaf, ncode, code, nflt, flt, nstr, str, n, tokens, params);
}

EXTERN(RtVoid)
RiProcDelayedReadArchive(void *data, RtFloat) {
    CDelayedData *delayed = (CDelayedData *)data;

    renderMan->RiReadArchiveV(delayed->generator, NULL, 0, NULL, NULL);
}

EXTERN(RtVoid)
RiProcRunProgram(void *data, RtFloat detail) {
    CDelayedData *delayed = (CDelayedData *)data;

    // GSHTODO: cache the open pipes and close on last RunProgram

#ifdef _WINDOWS
    char progString[256];
    char tmpFile[512];

    // GSHTODO: do proper redirection.  See
    // http://support.microsoft.com/default.aspx?scid=kb;en-us;190351

    tmpnam(tmpFile);
    sprintf(progString, "echo %f [%s] | %s > %s", detail, delayed->helper, delayed->generator, tmpFile);
    system(progString);
    renderMan->RiReadArchiveV(tmpFile, NULL, 0, NULL, NULL);
    osDeleteFile(tmpFile);
#else
    int fdin[2];
    int fdout[2];

    if ((pipe(fdin) != -1) && (pipe(fdout) != -1)) {
        int cpid;

        if ((cpid = fork()) >= 0) {

            if (cpid != 0) {
                char tmp[128];

                // we are the parent orender

                close(fdout[0]); // close the ends the client uses
                close(fdin[1]);

                // repoen as files, close the fd versions
                snprintf(tmp, sizeof(tmp), "|%d", fdin[0]);
                FILE *out = fdopen(fdout[1], "wb");

                if (out != NULL) {
                    // This write may SIGPIPE out - so guard against it
                    void (*oldHandler)(int) = signal(SIGPIPE, SIG_IGN);

                    fprintf(out, "%f [%s]\n", detail, delayed->helper);
                    fflush(out); // ensure the output is synchronized
                    fclose(out); // send eof (remove this when we keep pipe open)
                    out = NULL;

                    signal(SIGPIPE, oldHandler);

                    renderMan->RiReadArchiveV(tmp, NULL, 0, NULL, NULL);
                }
                else {
                    error(CODE_SYSTEM, "Failed to redirect input or output for \"%s\"\n", delayed->generator);
                }
                // close the output handle (it may already be shut)
                if (out != NULL)
                    fclose(out);
            }
            else {
                // We are the child process

                close(fdout[1]); // we'll read from fdout[0], fdout[1] belongs to parent
                close(fdin[0]);  // we'll write to fdin[1], fdin[0] belongs to parent

                dup2(fdout[0], STDIN_FILENO);
                close(fdout[0]); // remap stdin and stdout
                dup2(fdin[1], STDOUT_FILENO);
                close(fdin[1]);

                putenv((char *)"OPENRENDER_RUNPROGRAM=1");

                // launch the program (via shell to do cmdline parsing / breaking up!)
                if (system(delayed->generator) != 0) {
                    error(CODE_SYSTEM, "Failed to execute \"%s\"\n", delayed->generator);
                }

                _exit(0); // call _exit() NOT exit() to avoid flushing stdio twice
            }
        }
        else {
            error(CODE_SYSTEM, "Failed to execute \"%s\"\n", delayed->generator);
            close(fdin[0]);
            close(fdin[1]);
            close(fdout[0]);
            close(fdout[1]);
        }
    }
    else {
        error(CODE_SYSTEM, "Failed to open communication for \"%s\"\n", delayed->generator);
        close(fdin[0]);
        close(fdin[1]);
        close(fdout[0]);
        close(fdout[1]);
    }
#endif
}

// The renderer core installs the DynamicLoad expansion (procDynamicLoadHook.h); this file loads no module.
static TProcDynamicLoadHook currentProcDynamicLoadHook = nullptr;

void setProcDynamicLoadHook(TProcDynamicLoadHook hook) {
    currentProcDynamicLoadHook = hook;
}

TProcDynamicLoadHook procDynamicLoadHook() {
    return currentProcDynamicLoadHook;
}

EXTERN(RtVoid)
RiProcDynamicLoad(void *data, RtFloat detail) {
    CDelayedData *delayed = (CDelayedData *)data;
    const TProcDynamicLoadHook hook = currentProcDynamicLoadHook;

    if (hook == nullptr) {
        error(CODE_NOFILE, "The delayed module \"%s\" cannot be loaded: no renderer\n", delayed->generator);
        return;
    }
    hook(data, detail);
}

EXTERN(RtVoid)
RiProcFree(void *data) {
    CDelayedData *delayed = (CDelayedData *)data;

    delete delayed;
}

EXTERN(RtVoid)
RiSolidBegin(RtToken type) {
    if (check("RiSolidBegin", RENDERMAN_WORLD_BLOCK | RENDERMAN_ATTRIBUTE_BLOCK | RENDERMAN_XFORM_BLOCK | RENDERMAN_SOLID_PRIMITIVE_BLOCK | RENDERMAN_OBJECT_BLOCK | RENDERMAN_RESOURCE_BLOCK | RENDERMAN_ARCHIVE_BLOCK))
        return;

    blocks.push(currentBlock);
    currentBlock = RENDERMAN_SOLID_PRIMITIVE_BLOCK;

    renderMan->RiSolidBegin(type);
}

EXTERN(RtVoid)
RiSolidEnd(void) {
    if (check("RiSolidEnd", RENDERMAN_SOLID_PRIMITIVE_BLOCK))
        return;

    if (currentBlock != RENDERMAN_SOLID_PRIMITIVE_BLOCK) {
        error(CODE_NESTING, "Matching RiSolidBegin not found\n");
        return;
    }

    renderMan->RiSolidEnd();

    currentBlock = blocks.pop();
}

EXTERN(RtObjectHandle)
RiObjectBegin(void) {
    if (check("RiObjectBegin", RENDERMAN_BLOCK | RENDERMAN_FRAME_BLOCK | RENDERMAN_WORLD_BLOCK | RENDERMAN_ATTRIBUTE_BLOCK | RENDERMAN_XFORM_BLOCK | RENDERMAN_SOLID_PRIMITIVE_BLOCK | RENDERMAN_RESOURCE_BLOCK | RENDERMAN_ARCHIVE_BLOCK))
        return NULL;

    blocks.push(currentBlock);
    currentBlock = RENDERMAN_OBJECT_BLOCK;
    objectDepth++;

    return (RtObjectHandle)renderMan->RiObjectBegin();
}

EXTERN(RtVoid)
RiObjectEnd(void) {
    if (check("RiObjectBegin", RENDERMAN_OBJECT_BLOCK))
        return;

    if (currentBlock != RENDERMAN_OBJECT_BLOCK) {
        error(CODE_NESTING, "Matching RiObjectBegin not found\n");
        return;
    }

    renderMan->RiObjectEnd();

    objectDepth--;
    currentBlock = blocks.pop();
}

EXTERN(RtVoid)
RiObjectInstance(RtObjectHandle handle) {
    if (check("RiObjectInstance", VALID_PRIMITIVE_BLOCKS))
        return;

    renderMan->RiObjectInstance(handle);
}

EXTERN(RtVoid)
RiMotionBegin(RtInt N, ...) {
    va_list args;
    float *keys;
    int i;

    keys = (float *)alloca(sizeof(float) * N);
    va_start(args, N);

    for (i = 0; i < N; i++) {
        keys[i] = (float)(va_arg(args, double));
    }

    va_end(args);

    RiMotionBeginV(N, keys);
}

EXTERN(RtVoid)
RiMotionBeginV(RtInt N, RtFloat times[]) {
    if (check("RiMotionBegin", RENDERMAN_BLOCK | RENDERMAN_FRAME_BLOCK | RENDERMAN_WORLD_BLOCK | RENDERMAN_ATTRIBUTE_BLOCK | RENDERMAN_XFORM_BLOCK | RENDERMAN_SOLID_PRIMITIVE_BLOCK | RENDERMAN_OBJECT_BLOCK | RENDERMAN_RESOURCE_BLOCK | RENDERMAN_ARCHIVE_BLOCK))
        return;

    renderMan->RiMotionBeginV(N, times);

    blocks.push(currentBlock);
    currentBlock = RENDERMAN_MOTION_BLOCK;
}

EXTERN(RtVoid)
RiMotionEnd(void) {
    if (check("RiMotionEnd", RENDERMAN_MOTION_BLOCK))
        return;

    if (currentBlock != RENDERMAN_MOTION_BLOCK) {
        error(CODE_NESTING, "Expecting a motion block\n");
        return;
    }

    renderMan->RiMotionEnd();

    currentBlock = blocks.pop();
}

EXTERN(RtVoid)
RiMakeTexture(const char *pic, const char *tex, RtToken swrap, RtToken twrap, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, ...) {

    va_list args;

    va_start(args, twidth);
    getArgs(args);
    RiMakeTextureV(pic, tex, swrap, twrap, filterfunc, swidth, twidth, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiMakeTextureV(const char *pic, const char *tex, RtToken swrap, RtToken twrap, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiMakeTexture", RENDERMAN_ALL_BLOCKS))
        return;

    renderMan->RiMakeTextureV(pic, tex, swrap, twrap, filterfunc, swidth, twidth, n, tokens, params);
}

EXTERN(RtVoid)
RiMakeBump(const char *pic, const char *tex, RtToken swrap, RtToken twrap, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, ...) {
    va_list args;

    va_start(args, twidth);
    getArgs(args);
    RiMakeBumpV(pic, tex, swrap, twrap, filterfunc, swidth, twidth, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiMakeBumpV(const char *pic, const char *tex, RtToken swrap, RtToken twrap, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiMakeBump", RENDERMAN_ALL_BLOCKS))
        return;

    renderMan->RiMakeBumpV(pic, tex, swrap, twrap, filterfunc, swidth, twidth, n, tokens, params);
}

EXTERN(RtVoid)
RiMakeLatLongEnvironment(const char *pic, const char *tex, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, ...) {
    va_list args;

    va_start(args, twidth);
    getArgs(args);
    RiMakeLatLongEnvironmentV(pic, tex, filterfunc, swidth, twidth, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiMakeLatLongEnvironmentV(const char *pic, const char *tex, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, RtInt n, RtToken tokens[], RtPointer params[]) {
    if (check("RiMakeLatLongEnvironment", RENDERMAN_ALL_BLOCKS))
        return;

    renderMan->RiMakeLatLongEnvironmentV(pic, tex, filterfunc, swidth, twidth, n, tokens, params);
}

EXTERN(RtVoid)
RiMakeCubeFaceEnvironment(const char *px, const char *nx, const char *py, const char *ny, const char *pz, const char *nz, const char *tex, RtFloat fov, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, ...) {
    va_list args;

    va_start(args, twidth);
    getArgs(args);
    RiMakeCubeFaceEnvironmentV(px, nx, py, ny, pz, nz, tex, fov, filterfunc, swidth, twidth, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiMakeCubeFaceEnvironmentV(const char *px, const char *nx, const char *py, const char *ny, const char *pz, const char *nz, const char *tex, RtFloat fov, RtFilterFunc filterfunc, RtFloat swidth, RtFloat twidth, RtInt n, RtToken tokens[], RtPointer params[]) {

    if (check("RiMakeCubeFaceEnvironmentV", RENDERMAN_ALL_BLOCKS))
        return;

    renderMan->RiMakeCubeFaceEnvironmentV(px, nx, py, ny, pz, nz, tex, fov, filterfunc, swidth, twidth, n, tokens, params);
}

EXTERN(RtVoid)
RiMakeShadow(const char *pic, const char *tex, ...) {
    va_list args;

    va_start(args, tex);
    getArgs(args);
    RiMakeShadowV(pic, tex, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiMakeShadowV(const char *pic, const char *tex, RtInt n, RtToken tokens[], RtPointer params[]) {

    if (check("RiMakeShadow", RENDERMAN_ALL_BLOCKS))
        return;

    renderMan->RiMakeShadowV(pic, tex, n, tokens, params);
}

EXTERN(RtVoid)
RiMakeBrickMap(int n, const char **src, const char *dest, ...) {
    va_list args;

    va_start(args, dest);
    getArgs(args);
    RiMakeBrickMapV(n, src, dest, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiMakeBrickMapV(int nb, const char **src, const char *dest, RtInt n, RtToken tokens[], RtPointer params[]) {

    if (check("RiMakeBrickMap", RENDERMAN_ALL_BLOCKS))
        return;

    renderMan->RiMakeBrickMapV(nb, src, dest, n, tokens, params);
}

EXTERN(RtVoid)
RiErrorHandler(const RtErrorHandler handler) {
    renderMan->RiErrorHandler(handler);
}

EXTERN(RtVoid)
RiErrorIgnore(RtInt code, RtInt severity, const char *) {
    if ((severity == RIE_ERROR) || (severity == RIE_SEVERE)) {
        RiLastError = code;
    }
}

EXTERN(RtVoid)
RiErrorPrint(RtInt code, RtInt severity, const char *message) {
    // The stream rules live once, in common's diagnosticsPrintDefault(), which
    // is also what reports with no RI context use (spec 023).
    if (severity == RIE_SEVERE || severity == RIE_ERROR)
        RiLastError = code;

    if (severity == RIE_SEVERE)
        diagnosticsPrintDefault(DIAGNOSTIC_SEVERE, message);
    else if (severity == RIE_ERROR)
        diagnosticsPrintDefault(DIAGNOSTIC_ERROR, message);
    else if (severity == RIE_WARNING)
        diagnosticsPrintDefault(DIAGNOSTIC_WARNING, message);
    else
        diagnosticsPrintDefault(DIAGNOSTIC_INFO, message);
}

EXTERN(RtVoid)
RiErrorAbort(RtInt code, RtInt severity, const char *) {
    if ((severity == RIE_ERROR) || (severity == RIE_SEVERE)) {
        RiLastError = code;

        exit(-1);
    }
}

///////////////////////////////////////////////////////////////////////////////////////
//
//  Resource related functions
//
EXTERN(RtVoid)
RiResource(RtToken handle, RtToken type, ...) {
    va_list args;

    va_start(args, type);
    getArgs(args);
    RiResourceV(handle, type, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiResourceV(RtToken handle, RtToken type, RtInt n, RtToken tokens[], RtPointer parms[]) {
    if (check("RiResource", VALID_ATTRIBUTE_BLOCKS | VALID_XFORM_BLOCKS))
        return;

    renderMan->RiResourceV(handle, type, n, tokens, parms);
}

EXTERN(RtVoid)
RiResourceBegin(void) {
    if (check("RiResourceBegin", VALID_ATTRIBUTE_BLOCKS | VALID_XFORM_BLOCKS))
        return;

    blocks.push(currentBlock);
    currentBlock = RENDERMAN_RESOURCE_BLOCK;

    renderMan->RiResourceBegin();
}

EXTERN(RtVoid)
RiResourceEnd(void) {
    if (check("RiResourceEnd", RENDERMAN_RESOURCE_BLOCK))
        return;

    if (currentBlock != RENDERMAN_RESOURCE_BLOCK) {
        error(CODE_NESTING, "Matching RiResourceBegin not found\n");
        return;
    }

    renderMan->RiResourceEnd();

    currentBlock = blocks.pop();
}

///////////////////////////////////////////////////////////////////////////////////////
//
//  Archieving functions
//
EXTERN(RtArchiveHandle)
RiArchiveBegin(RtToken name, ...) {
    RtArchiveHandle handle;
    va_list args;

    va_start(args, name);
    getArgs(args);
    handle = RiArchiveBeginV(name, nTokens, tokens, values);
    va_end(args);

    return handle;
}

EXTERN(RtArchiveHandle)
RiArchiveBeginV(RtToken name, RtInt n, RtToken tokens[], RtPointer parms[]) {

    // if (check("RiArchiveBegin",RENDERMAN_FRAME_BLOCK | RENDERMAN_WORLD_BLOCK | RENDERMAN_ATTRIBUTE_BLOCK | RENDERMAN_XFORM_BLOCK | RENDERMAN_SOLID_PRIMITIVE_BLOCK | RENDERMAN_RESOURCE_BLOCK | RENDERMAN_ARCHIVE_BLOCK)) return NULL;
    //  Archives should be allowed anywhere
    if (check("RiArchiveBegin", RENDERMAN_ALL_BLOCKS))
        return NULL;

    blocks.push(currentBlock);
    currentBlock = RENDERMAN_ARCHIVE_BLOCK;

    // Keep track of the nesting count
    archiveNesting++;

    // Always call the current renderMan
    return (RtArchiveHandle)renderMan->RiArchiveBeginV(name, n, tokens, parms);
}

EXTERN(RtVoid)
RiArchiveEnd(void) {

    if (check("RiArchiveEnd", RENDERMAN_ARCHIVE_BLOCK))
        return;

    if (currentBlock != RENDERMAN_ARCHIVE_BLOCK) {
        error(CODE_NESTING, "Matching RiResourceBegin not found\n");
        return;
    }

    // Decrease the nesting and recover the original context
    archiveNesting--;
    if (archiveNesting == 0) {
        // The archive writer a renderer installed over itself (RiArchiveBeginV) is deleted; deleting
        // it uninstalls it, which makes the renderer active again and routes diagnostics back to it
        if (riPreviousContext(renderMan) != nullptr)
            delete renderMan;
    }

    renderMan->RiArchiveEnd();

    currentBlock = blocks.pop();
}

///////////////////////////////////////////////////////////////////////////////////////
//
//  Conditional evaluation functions
//
EXTERN(RtVoid)
RiIfBegin(const char *expr, ...) {
    va_list args;

    va_start(args, expr);
    getArgs(args);
    RiIfBeginV(expr, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiIfBeginV(const char *expr, RtInt n, RtToken tokens[], RtPointer parms[]) {

    // Do not check for scope
    renderMan->RiIfBeginV(expr, n, tokens, parms);
}

EXTERN(RtVoid)
RiElseIf(const char *expr, ...) {
    va_list args;

    va_start(args, expr);
    getArgs(args);
    RiElseIfV(expr, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiElseIfV(const char *expr, RtInt n, RtToken tokens[], RtPointer parms[]) {

    // Do not check for scope
    renderMan->RiElseIfV(expr, n, tokens, parms);
}

EXTERN(RtVoid)
RiElse(void) {

    // Do not check for scope
    renderMan->RiElse();
}

EXTERN(RtVoid)
RiIfEnd(void) {

    // Do not check for scope
    renderMan->RiIfEnd();
}

///////////////////////////////////////////////////////////////////////////////////////
//
//  Archieve reading functions
//
EXTERN(RtVoid)
RiArchiveRecord(RtToken type, const char *format, ...) {
    va_list args;

    va_start(args, format);

    renderMan->RiArchiveRecord(type, format, args);

    va_end(args);
}

EXTERN(RtVoid)
RiReadArchive(RtString filename, RtArchiveCallback callback, ...) {
    va_list args;

    va_start(args, callback);
    getArgs(args);
    RiReadArchiveV(filename, callback, nTokens, tokens, values);
    va_end(args);
}

EXTERN(RtVoid)
RiReadArchiveV(RtString filename, RtArchiveCallback callback, int n, RtToken tokens[], RtPointer params[]) {

    if (check("RiReadArchive", RENDERMAN_ALL_BLOCKS))
        return;

    renderMan->RiReadArchiveV(filename, callback, n, tokens, params);
}

///////////////////////////////////////////////////////////////////////
// Function				:	riEndOpenBlocks
// Description			:	Close the blocks a cut-short scene left open (rib.h)
// Return Value			:	-
// Comments				:	Each call is the public Ri...End of the block that is current, so every check and every effect of a normal end applies
//							(a world block's end finishes the frame's displays). Stops when an end is refused, so it cannot loop.
void riEndOpenBlocks() {
    while (renderMan != NULL && currentBlock != 0 && currentBlock != RENDERMAN_BLOCK) {
        const int depthBefore = blocks.numItems; // the block kind alone can repeat (an attribute inside an attribute)
        switch (currentBlock) {
        case RENDERMAN_FRAME_BLOCK:
            RiFrameEnd();
            break;
        case RENDERMAN_WORLD_BLOCK:
            RiWorldEnd();
            break;
        case RENDERMAN_ATTRIBUTE_BLOCK:
            RiAttributeEnd();
            break;
        case RENDERMAN_XFORM_BLOCK:
            RiTransformEnd();
            break;
        case RENDERMAN_MOTION_BLOCK:
            RiMotionEnd();
            break;
        case RENDERMAN_SOLID_PRIMITIVE_BLOCK:
            RiSolidEnd();
            break;
        case RENDERMAN_OBJECT_BLOCK:
            RiObjectEnd();
            break;
        case RENDERMAN_RESOURCE_BLOCK:
            RiResourceEnd();
            break;
        case RENDERMAN_ARCHIVE_BLOCK:
            RiArchiveEnd();
            break;
        default:
            return;
        }
        if (blocks.numItems == depthBefore)
            return;
    }
}
