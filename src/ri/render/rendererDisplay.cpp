/**
 * Project: openRender
 *
 * File: rendererDisplay.cpp
 *
 * Description:
 *   This file implements the functionality for rendererDisplay.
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
//  File				:	rendererDisplay.cpp
//  Classes				:	CRenderer
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#include <math.h>
#include <ctype.h>
#include <string.h>

#include <vector>

#include "common/cancel.h"
#include "channelRegistry.h"
#include "displayChannel.h"
#include "common/diagnostics.h"
#include "declarations.h"
#include "imager.h"
#include "include/logging.hpp"
#include "common/memory.h"
#include "options.h"
#include "remoteChannel.h"
#include "renderer.h"
#include "rendererContext.h"
#include "rendererTransport.h"
#include "stateConversions.h"
#include "common/stats.h"
#include "displayHost.h"
#include "frameObserver.h"

namespace {

    // The value type a channel's descriptor reports: the variable's type for an AOV, float for the standard channels
    OrDisplayValueType valueTypeOf(const CVariable *variable) {
        if (variable == NULL)
            return OR_DISPLAY_VALUE_FLOAT;
        switch (variable->type) {
            case TYPE_COLOR:
                return OR_DISPLAY_VALUE_COLOR;
            case TYPE_POINT:
                return OR_DISPLAY_VALUE_POINT;
            case TYPE_VECTOR:
                return OR_DISPLAY_VALUE_VECTOR;
            case TYPE_NORMAL:
                return OR_DISPLAY_VALUE_NORMAL;
            case TYPE_MATRIX:
                return OR_DISPLAY_VALUE_MATRIX;
            default:
                return OR_DISPLAY_VALUE_FLOAT;
        }
    }

    // What the display host is told about one display (displayHost.h): a copy of everything a driver can ask for,
    // taken now, so the driver never sees renderer state.
    void fillDisplaySpec(SDisplaySpec &spec, const COptions::CDisplay *cDisplay, const char *displayName, int xres, int yres, int numChannels,
                         const CDisplayChannel *channels, const std::vector<OrDisplayValueType> &valueTypes) {
        spec.name = displayName;
        spec.type = cDisplay->outDevice;
        spec.mode = cDisplay->outSamples;
        spec.width = xres;
        spec.height = yres;

        for (int j = 0; j < numChannels; j++) {
            SDisplayChannelSpec c;
            c.name = channels[j].name;
            c.numSamples = channels[j].numSamples;
            c.valueType = valueTypes[(size_t)j];
            c.hasQuantize = true;
            memcpy(c.quantize, channels[j].quantizer, 5 * sizeof(float));
            spec.channels.push_back(c);
        }

        for (int j = 0; j < cDisplay->numParameters; j++) {
            const COptions::CDisplay::TDisplayParameter &p = cDisplay->parameters[j];
            SDisplayParameterSpec out;
            out.name = p.name;
            out.type = static_cast<int>(toPluginType(p.type));
            out.numItems = p.numItems;
            switch (p.type) {
                case EDisplayParameterType::Float:
                    out.floats.assign((const float *)p.data, (const float *)p.data + p.numItems);
                    break;
                case EDisplayParameterType::Vector:
                    out.floats.assign((const float *)p.data, (const float *)p.data + 3 * p.numItems);
                    break;
                case EDisplayParameterType::Matrix:
                    out.floats.assign((const float *)p.data, (const float *)p.data + 16 * p.numItems);
                    break;
                case EDisplayParameterType::Integer:
                    out.integers.assign((const int *)p.data, (const int *)p.data + p.numItems);
                    break;
                case EDisplayParameterType::String:
                    out.strings.push_back((const char *)p.data);
                    break;
            }
            spec.parameters.push_back(out);
        }

        memcpy(spec.quantizer, cDisplay->quantizer, 5 * sizeof(float));
        memcpy(spec.colorQuantizer, CRenderer::colorQuantizer, 5 * sizeof(float));
        memcpy(spec.depthQuantizer, CRenderer::depthQuantizer, 5 * sizeof(float));
        spec.clipMin = CRenderer::clipMin;
        spec.clipMax = CRenderer::clipMax;
        memcpy(spec.fromWorld, CRenderer::fromWorld, 16 * sizeof(float));
        memcpy(spec.worldToNDC, CRenderer::worldToNDC, 16 * sizeof(float));
        memcpy(spec.toScreen, CRenderer::toScreen, 16 * sizeof(float));
        spec.gamma = CRenderer::gamma;
        spec.gain = CRenderer::gain;
        spec.software = OPENRENDER_PROJECT_NAME;
    }

} // namespace

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	getAOVFilter
// Description			:	Return the name matching the filter
// Return Value			:
// Comments				:
int CRenderer::getAOVFilter(const char *name) {
    if (strcmp(name, RI_ZMIN) == 0) {
        return AOV_FILTER_ZMIN;
    }
    else if (strcmp(name, RI_ZMAX) == 0) {
        return AOV_FILTER_ZMAX;
    }
    else if (strcmp(name, RI_MIN) == 0) {
        return AOV_FILTER_MIN;
    }
    else if (strcmp(name, RI_MAX) == 0) {
        return AOV_FILTER_MAX;
    }
    else if (strcmp(name, RI_AVERAGE) == 0) {
        return AOV_FILTER_AVERAGE;
    }
    else if (strcmp(name, RI_GAUSSIANFILTER) == 0) {
        return AOV_FILTER_GAUSSIAN;
    }
    else if (strcmp(name, RI_BOXFILTER) == 0) {
        return AOV_FILTER_BOX;
    }
    else if (strcmp(name, RI_TRIANGLEFILTER) == 0) {
        return AOV_FILTER_TRIANGLE;
    }
    else if (strcmp(name, RI_SINCFILTER) == 0) {
        return AOV_FILTER_SINC;
    }
    else if (strcmp(name, RI_CATMULLROMFILTER) == 0) {
        return AOV_FILTER_CATMULLROM;
    }
    else if (strcmp(name, RI_BLACKMANHARRISFILTER) == 0) {
        return AOV_FILTER_BLACKMANHARRIS;
    }
    else if (strcmp(name, RI_MITCHELLFILTER) == 0) {
        return AOV_FILTER_MITCHELL;
    }

    error(CODE_BADTOKEN, "Unknown AOV filter type: \"%s\"\n", name);
    return AOV_FILTER_DEFAULT;
}

///////////////////////////////////////////////////////////////////////
// Function				:	reportAllDisplaysFailed
// Description			:	The one error of a frame whose displays have all failed (spec 067, the fifth exception of FR-001)
// Return Value			:	-
// Comments				:	A scene that numbers its frames gets "Frame <n>: <what>"; one that does not (the frame number is -1) gets <what> with its
//							first letter in capitals, and no number.
static void reportAllDisplaysFailed(int frameNumber, const char *what) {
    if (frameNumber >= 0) {
        error(CODE_SYSTEM, "Frame %d: %s\n", frameNumber, what);
    }
    else {
        char text[OS_MAX_PATH_LENGTH];
        snprintf(text, sizeof(text), "%s", what);
        text[0] = (char)toupper((unsigned char)text[0]);
        error(CODE_SYSTEM, "%s\n", text);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	beginDisplays
// Description			:	Initiate the displays
// Return Value			:	-
// Comments				:
void CRenderer::beginDisplays() {

    // Clear the data first
    numDisplays = 0;
    numActiveDisplays = 0;
    datas = NULL;

    deepShadowFile = NULL;
    deepShadowIndex = NULL;
    deepShadowIndexStart = 0;

    sampleOrder = NULL;
    sampleDefaults = NULL;
    compChannelOrder = NULL;
    nonCompChannelOrder = NULL;

    // Initiate the displays
    if (frameTransport().traits.displayOutput)
        computeDisplayData();
    else {
        numSamples = 0;
        numExtraSamples = 0;
    }

    // If we have a client, do not create a display
    if (netClient != INVALID_SOCKET) {
        numActiveDisplays = 1;
    }

    // Start a TSM channel if needed
    if ((netClient != INVALID_SOCKET) && (flags & OPTIONS_FLAGS_DEEP_SHADOW_RENDERING)) {
        requestRemoteChannel(new CRemoteTSMChannel(deepShadowFileName, deepShadowFile, deepShadowIndex, xBuckets, yBuckets));
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	endDisplays
// Description			:	Terminate the displays
// Return Value			:	-
// Comments				:
void CRenderer::endDisplays() {
    int i;

    // Finish the out images. Every render thread has been joined by now (endFrame), so no dispatch is in flight:
    // finish is called once for every display that started, and only then are the driver modules released
    // (FR-018, FR-035). A shadow map is made from the file of a display that was still enabled at the end.
    std::vector<bool> madeFile((size_t)numDisplays, false);
    for (i = 0; i < numDisplays; i++)
        madeFile[(size_t)i] = datas[i].hostIndex >= 0 && displayHost->enabled(datas[i].hostIndex);

    // The displays that are still working now are the outputs of the frame (spec 067, M5): the display's name and type, and its path once the files are
    // final. A deep shadow map has no host index: its file is open when it started
    finishedOutputs.clear();
    const bool wantOutputs = frameObserver() != NULL;
    std::vector<bool> working((size_t)numDisplays, false);
    for (i = 0; i < numDisplays; i++)
        working[(size_t)i] = datas[i].started && (datas[i].hostIndex >= 0 ? madeFile[(size_t)i] : deepShadowFile != NULL);
    if (displayHost != NULL) {
        displayHost->finishAll();
        delete displayHost;
        displayHost = NULL;
    }

    for (i = 0; i < numDisplays; i++) {
        // A cancelled frame bakes no shadow map (spec 067, M1): the file holds part of the depths
        if (madeFile[(size_t)i] && !discardFrameData() && strcmp(datas[i].display->outDevice, RI_SHADOW) == 0) {
            CRenderer::context->RiMakeShadowV(datas[i].displayName, datas[i].displayName, 0, NULL, NULL);
        }
        if (wantOutputs && working[(size_t)i] && datas[i].displayName != NULL && strcmp(datas[i].display->outDevice, RI_FRAMEBUFFER) != 0)
            finishedOutputs.push_back({datas[i].displayName, datas[i].display->outDevice, false});
        if (datas[i].displayName != NULL)
            free(datas[i].displayName);

        // Delete the fill array if set
        int j;
        for (j = 0; j < datas[i].numChannels; j++) {
            if (datas[i].channels[j].fill != NULL)
                delete[] datas[i].channels[j].fill;
        }

        // Delete the channels
        delete[] datas[i].channels;
    }

    if (datas != NULL)
        delete[] datas;
    if (sampleOrder != NULL)
        delete[] sampleOrder;
    if (sampleDefaults != NULL)
        delete[] sampleDefaults;
    if (compChannelOrder != NULL)
        delete[] compChannelOrder;
    if (nonCompChannelOrder != NULL)
        delete[] nonCompChannelOrder;

    if (deepShadowFile != NULL) {
        fseek(deepShadowFile, deepShadowIndexStart, SEEK_SET);
        fwrite(deepShadowIndex, sizeof(int), xBuckets * yBuckets * 2, deepShadowFile); // Override the deep shadow map index
        fclose(deepShadowFile);

        // A cancelled frame leaves no deep shadow map (spec 067, M1): the file is closed (its index is defined) and deleted, as no
        // reader can tell that the tiles that were not reached are missing
        if (discardFrameData() && deepShadowFileName != NULL)
            remove(deepShadowFileName);
    }

    // The path of an output is its name when a file of that name exists now: after the drivers finished, the shadow maps were made and a cancelled frame's
    // deep shadow map was removed
    for (SFinishedOutput &output : finishedOutputs)
        output.hasPath = osFileExists(output.name.c_str());

    if (deepShadowIndex != NULL) {
        delete[] deepShadowIndex;
        free(deepShadowFileName);
    }
}

// The maximum memory we should try to allocate on the stack in dispatch / clear
#define MAX_DISPATCH_SIZE 100000

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	dispatch
// Description			:	Dispatch a rendered window to the out devices
// Return Value			:	-
// Comments				:	Thread safe
void CRenderer::dispatch(int left, int top, int width, int height, float *pixels) {
    float *dest;
    int i, j, k, l;
    int srcStep, dstStep, disp;

    // Per RenderMan spec: apply exposure (gain/gamma) to color (Ci) and coverage (Oi)
    // before the imager shader.  Depth and AOV channels (index >= 4) are not affected.
    if ((CRenderer::gain != 1.0f) || (CRenderer::gamma != 1.0f)) {
        const float inv = 1.0f / CRenderer::gamma;
        const int npix = width * height;
        for (int p = 0; p < npix; p++) {
            float *px = pixels + p * numSamples;
            px[0] = powf(CRenderer::gain * px[0], inv); // Ci.r
            px[1] = powf(CRenderer::gain * px[1], inv); // Ci.g
            px[2] = powf(CRenderer::gain * px[2], inv); // Ci.b
            px[3] = powf(CRenderer::gain * px[3], inv); // Oi/coverage
        }
    }

    // Execute imager shader (post-exposure, pre-quantization)
    if (imagerShader != nullptr) {
        log_debug("dispatch: running imager for tile ({},{}) {}x{}", left, top, width, height);
        CImagerExecutor executor;
        executor.execute(*imagerShader, left, top, width, height, pixels, numSamples);
    }

    // Send the pixels to the output servers
    for (i = 0; i < numDisplays; i++) {
        if (datas[i].hostIndex >= 0 && displayHost->enabled(datas[i].hostIndex)) {
            float *dispatchData;
            int imageSamples = datas[i].numSamples;
            int size = width * height * imageSamples * sizeof(float);

            if (size < MAX_DISPATCH_SIZE)
                dispatchData = (float *)alloca(size);
            else
                dispatchData = new float[width * height * imageSamples];

            for (j = 0, disp = 0; j < datas[i].numChannels; j++) {
                const float *tmp = &pixels[datas[i].channels[j].sampleStart];
                const int channelSamples = datas[i].channels[j].numSamples;

                dest = dispatchData + disp;
                srcStep = numSamples - channelSamples;
                dstStep = imageSamples - channelSamples;
                disp += channelSamples;

                for (k = width * height; k > 0; k--) {
                    for (l = channelSamples; l > 0; l--) {
                        *dest++ = *tmp++;
                    }
                    tmp += srcStep;
                    dest += dstStep;
                }
            }

            // A driver that fails disables its display; the module stays loaded until the display host finishes
            // (the unload that used to be here raced with the other threads inside the driver)
            bool newlyDisabled = false;
            displayHost->dispatch(datas[i].hostIndex, left, top, width, height, dispatchData, &newlyDisabled);
            if (newlyDisabled) {
                // Lock this piece of code
                osLock(displayKillMutex);
                numActiveDisplays--;
                if (numActiveDisplays == 0) {
                    reportAllDisplaysFailed(frame, "every display failed, the image is not complete");
                    hiderFlags |= HIDER_BREAK;
                }
                osUnlock(displayKillMutex);
            }

            if (size >= MAX_DISPATCH_SIZE)
                delete[] dispatchData;
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	clear
// Description			:	Send a clear window to the out devices
// Return Value			:	-
// Comments				:	Thread safe
void CRenderer::clear(int left, int top, int width, int height) {
    float *pixels;
    int size = width * height * numSamples * sizeof(float);
    if (size < MAX_DISPATCH_SIZE)
        pixels = (float *)alloca(size);
    else
        pixels = new float[width * height * numSamples];

    for (int i = 0; i < width * height * numSamples; i++)
        pixels[i] = 0;

    dispatch(left, top, width, height, pixels);

    if (size >= MAX_DISPATCH_SIZE)
        delete[] pixels;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	commit
// Description			:	Send a window of samples
// Return Value			:	-
// Comments				:	Thread safe
void CRenderer::commit(int left, int top, int xpixels, int ypixels, float *pixels) {
    // Progress: every committed bucket is counted (spec 067, R8: the count was kept only under -p), by the thread that commits it
    const int doneBuckets = ++numRenderedBuckets;
    if (flags & OPTIONS_FLAGS_PROGRESS) {
        stats.progress = (doneBuckets * 100) / (float)numBuckets();
        if (doneBuckets == numBuckets())
            info(CODE_PROGRESS, "Done                    \r\n");
        else
            info(CODE_PROGRESS, "Done %%%3.2f\r", stats.progress);
    }

    // The frame observer is told of every bucket and decides which ones it reports (spec 067, R9)
    if (IFrameObserver *observer = frameObserver())
        observer->progress(frameIndex, frame, doneBuckets, numBuckets());

    if (netClient != INVALID_SOCKET) {
        // We are rendering for a client, so just send the result to the waiting client
        T32 header[5];
        T32 a;

        // Lock network
        osLock(networkMutex);

        header[0].integer = NET_READY;
        rcSend(netClient, header, 1 * sizeof(T32));

        header[0].integer = left;
        header[1].integer = top;
        header[2].integer = xpixels;
        header[3].integer = ypixels;
        header[4].integer = xpixels * ypixels * numSamples;

        rcSend(netClient, header, 5 * sizeof(T32));
        rcRecv(netClient, &a, 1 * sizeof(T32));
        rcSend(netClient, pixels, xpixels * ypixels * numSamples * sizeof(T32));

        // Unlock network
        osUnlock(networkMutex);

        return;
    }

    if ((top == 0) && (left == 0)) {
        if (renderTop > 0)
            clear(0, 0, xres, renderTop);
    }

    if (left == 0) {
        if (renderLeft > 0)
            clear(0, top + renderTop, renderLeft, ypixels);
    }

    if ((left + xpixels) == xPixels) {
        if (renderRight < xres)
            clear(renderRight, top + renderTop, xres - renderRight, ypixels);
    }

    if (((top + ypixels) == yPixels) && ((left + xpixels) == xPixels)) {
        if (renderBottom < yres)
            clear(0, renderBottom, xres, yres - renderBottom);
    }

    dispatch(left + renderLeft, top + renderTop, xpixels, ypixels, pixels);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	getDisplayName
// Description			:	Create the display name
// Return Value			:
// Comments				:
void CRenderer::getDisplayName(char *out, const char *in, const char *displayType) {
    char *cOut = out;
    const char *cIn = in;

    while (*cIn != '\0') {
        if (*cIn == '#') {
            int width = 0;
            char widthString[256];

            cIn++;

            while ((*cIn >= '0') && (*cIn <= '9')) {
                widthString[width++] = *cIn++;
            }

            if (width > 0) {
                widthString[width] = '\0';
                sscanf(widthString, "%d", &width);
                snprintf(widthString, sizeof(widthString), "%%0%dd", width);
            }
            else {
                snprintf(widthString, sizeof(widthString), "%%d");
            }

            char numBuf[32];
            switch (*cIn++) {
                case 'f':
                    snprintf(numBuf, sizeof(numBuf), widthString, (int)frame);
                    strcpy(cOut, numBuf);
                    while (*cOut != '\0')
                        cOut++;
                    break;
                case 's':
                    snprintf(numBuf, sizeof(numBuf), widthString, stats.sequenceNumber);
                    strcpy(cOut, numBuf);
                    while (*cOut != '\0')
                        cOut++;
                    break;
                case 'n':
                    snprintf(numBuf, sizeof(numBuf), widthString, stats.runningSequenceNumber);
                    strcpy(cOut, numBuf);
                    while (*cOut != '\0')
                        cOut++;
                    break;
                case 'h':
                    char hostName[1024];
                    gethostname(hostName, 1024);
                    strcpy(cOut, hostName);
                    while (*cOut != '\0')
                        cOut++;
                    break;
                case 'd':
                    strcpy(cOut, displayType);
                    while (*cOut != '\0')
                        cOut++;
                    break;
                case 'p':
                    strcpy(cOut, "0");
                    while (*cOut != '\0')
                        cOut++;
                    break;
                case 'P':
                    strcpy(cOut, "0");
                    while (*cOut != '\0')
                        cOut++;
                    break;
                case '#':
                    strcpy(cOut, "#");
                    while (*cOut != '\0')
                        cOut++;
                    break;
                default:
                    error(CODE_BADTOKEN, "Unknown display stub %c\n", *cIn);
                    break;
            }
        }
        else {
            *cOut++ = *cIn++;
        }
    }

    *cOut = '\0';
}

///////////////////////////////////////////////////////////////////////
// Class				:	CRenderer
// Method				:	computeDisplayData
// Description			:	Compute the display data
// Return Value			:
// Comments				:
void CRenderer::computeDisplayData() {
    int numStartFailures = 0; // displays whose driver did not start, which reported nothing itself
    COptions::CDisplay *cDisplay;
    CDisplayChannel *oChannel;
    char displayName[OS_MAX_PATH_LENGTH];
    char deviceFile[OS_MAX_PATH_LENGTH];
    char *sampleDefinition, *sampleName, *nextComma, *tmp;
    int i, j, k, s, isNewChannel;
    int hasZOutput = FALSE;

    // mark all channels as unallocated
    channelRegistry()->resetUsage();

    for (i = 0, cDisplay = displays; cDisplay != NULL; i++, cDisplay = cDisplay->next)
        ;

    datas = new CDisplayData[i];
    displayHost = new CDisplayHost;
    j = 0;
    numSamples = 5; // rgbaz
    numExtraSamples = 0;
    numDisplays = 0;
    numExtraChannels = 0;
    additionalParameters = 0;
    numActiveDisplays = 0;
    deepShadowFile = NULL;
    deepShadowIndex = NULL;

    for (cDisplay = displays; cDisplay != NULL; cDisplay = cDisplay->next) {
        datas[numDisplays].display = cDisplay;
        datas[numDisplays].hostIndex = -1;
        datas[numDisplays].displayName = NULL;
        datas[numDisplays].numChannels = 0;
        datas[numDisplays].channels = NULL;
        datas[numDisplays].numSamples = 0;
        datas[numDisplays].started = false;

        int dspError = FALSE;
        int dspNumExtraChannels = 0;
        int dspNumSamples = 0;
        int dspNumExtraSamples = 0;

        // work out how many channels to expect (at least one)
        int dspNumChannels = 1;
        sampleDefinition = cDisplay->outSamples;
        while ((sampleDefinition = strchr(sampleDefinition, ',')) != NULL) {
            sampleDefinition++;
            dspNumChannels++;
        }
        datas[numDisplays].channels = new CDisplayChannel[dspNumChannels];
        std::vector<OrDisplayValueType> valueTypes; // per channel, for the descriptors

        // parse the channels / sample types
        sampleDefinition = strdup(cDisplay->outSamples); // duplicate to tokenize
        nextComma = sampleName = sampleDefinition;
        dspNumChannels = 0;
        do {
            // parse to next comma, remove spaces
            nextComma = strchr(sampleName, ',');
            if (nextComma != NULL) {
                for (tmp = nextComma - 1; isspace(*tmp) && (tmp > sampleName); tmp--)
                    *tmp = '\0';
                *nextComma++ = '\0';
                while (isspace(*nextComma))
                    nextComma++;
            }
            while (isspace(*sampleName))
                sampleName++;

            // is the sample name a channel we know about?
            oChannel = channelRegistry()->retrieve(sampleName);
            if (oChannel != NULL) {
                // it's a predefined / already seen channel

                if (oChannel->variable != NULL) {
                    // variable is NULL only for RGBAZ channels
                    if (!frameTransport().traits.displayChannels) {
                        error(CODE_BADTOKEN, "Hider \"%s\" cannot handle display channels\n", hider);
                        dspError = TRUE;
                        break;
                    }

                    // Make sure the variable is global
                    if (oChannel->outType == -1) {
                        CDeclarations::makeGlobal(oChannel->variable);
                        oChannel->outType = oChannel->variable->entry;
                    }
                }
            }
            else {
                // it's an old-style AOV

                if (!frameTransport().traits.displayChannels) {
                    error(CODE_BADTOKEN, "Hider \"%s\" cannot handle arbitrary output variables\n", hider);
                    dspError = TRUE;
                    break;
                }
                else {
                    CVariable *cVar = retrieveVariable(sampleName);

                    // if it's an inline declaration but it's not defined yet, declare it
                    if (cVar == NULL) {
                        cVar = declareVariable(NULL, sampleName);
                    }

                    if (cVar != NULL) {
                        // Make sure the variable is global
                        if (cVar->storage != STORAGE_GLOBAL) {
                            CDeclarations::makeGlobal(cVar);
                        }
                        else if (cVar->storage == STORAGE_PARAMETER || cVar->storage == STORAGE_MUTABLEPARAMETER) {
                            error(CODE_BADTOKEN, "Failed to find output variable or display channel \"%s\"\n", sampleName);
                            dspError = TRUE;
                            break;
                        }
                    }
                    else {
                        error(CODE_BADTOKEN, "Failed to find output variable or display channel \"%s\"\n", sampleName);
                        dspError = TRUE;
                        break;
                    }

                    // now create a channel for the variable
                    oChannel = channelRegistry()->declare(cVar);

                    if (oChannel == NULL) {
                        error(CODE_BADTOKEN, "Variable \"%s\" clashes with a display channel\n", cVar->name);
                        dspError = TRUE;
                        break;
                    }
                }
            }

            // record channel if it's new
            isNewChannel = FALSE;
            if (oChannel->sampleStart == -1) {
                // sampleStart is -1 only for channels not yet allocated
                oChannel->sampleStart = numSamples + dspNumSamples;
                dspNumSamples += oChannel->numSamples;
                dspNumExtraSamples += oChannel->numSamples;
                additionalParameters |= oChannel->variable->usageMarker;
                dspNumExtraChannels++;
                isNewChannel = TRUE;
            }
            valueTypes.push_back(valueTypeOf(oChannel->variable));
            memcpy((void *)(datas[numDisplays].channels + dspNumChannels), oChannel, sizeof(CDisplayChannel));
            if (oChannel->fill) {
                // ensure a deep copy
                datas[numDisplays].channels[dspNumChannels].fill = new float[oChannel->numSamples];
                for (s = 0; s < datas[numDisplays].channels[dspNumChannels].numSamples; s++)
                    datas[numDisplays].channels[dspNumChannels].fill[s] = oChannel->fill[s];
            }
            if (isNewChannel == FALSE) {
                // mark this channel as a duplicate
                datas[numDisplays].channels[dspNumChannels].variable = NULL;
            }

            datas[numDisplays].numSamples += oChannel->numSamples;
            dspNumChannels++;

            // do we cover z?
            if (oChannel->sampleStart < 5 && (oChannel->sampleStart + oChannel->numSamples >= 5)) {
                hasZOutput = TRUE;
            }

            // advance the channel definition
            sampleName = nextComma;
        } while ((sampleName != NULL) && (*sampleName != '\0'));

        free(sampleDefinition);

        if (dspError) {
            error(CODE_BADTOKEN, "Display \"%s\" disabled\n", cDisplay->outName);
            delete[] datas[numDisplays].channels;
            continue;
        }

        // Sum up if we successfully allocated display
        datas[numDisplays].numChannels = dspNumChannels;
        numSamples += dspNumSamples;
        numExtraSamples += dspNumExtraSamples;
        numExtraChannels += dspNumExtraChannels;

        // finally deal with the display initialization
        getDisplayName(displayName, cDisplay->outName, cDisplay->outSamples);

        // save the computed display name
        datas[numDisplays].displayName = strdup(displayName);

        const char *outDevice = cDisplay->outDevice;
        if (strcmp(outDevice, "shadow") == 0 || strcmp(outDevice, "zfile") == 0 || strcmp(outDevice, "tiff") == 0 || strcmp(outDevice, "png") == 0)
            outDevice = RI_FILE;

        if (strcmp(outDevice, "tsm") == 0) {
            int j;
            CDeepShadowHeader header;

            // The TSM is hardcoded (no display driver)

            // Set up the file header
            header.xres = xres;
            header.yres = yres;
            header.xTiles = xBuckets;
            header.yTiles = yBuckets;
            header.tileSize = bucketWidth;
            for (header.tileShift = 1; (1 << header.tileShift) < bucketWidth; header.tileShift++)
                ;
            movmm(header.toNDC, worldToNDC);
            movmm(header.toCamera, fromWorld);

            // The sanity check
            if ((1 << header.tileShift) != bucketWidth) {
                error(CODE_LIMIT, "Bucket width must be a power of 2 for TSM: %d\n", bucketWidth);
            }
            else {
                if (bucketWidth != bucketHeight) {
                    error(CODE_LIMIT, "Bucket width and height must be same for TSM: (%d,%d)\n", bucketWidth, bucketHeight);
                }
                else {
                    if (!frameTransport().traits.deepShadowOutput) {
                        error(CODE_LIMIT, "Hider must be reyes (or hidden, or the deprecated stochastic alias) for TSM\n");
                    }
                    else {
                        if (deepShadowFile != NULL) {
                            error(CODE_LIMIT, "There can only be one TSM output\n");
                        }
                        else {
                            if (netClient != INVALID_SOCKET) {
                                char tempTsmName[OS_MAX_PATH_LENGTH];

                                if (!osFileExists(temporaryPath)) {
                                    osCreateDir(temporaryPath);
                                }

                                // need read and write
                                osTempname(temporaryPath, "orender", tempTsmName);
                                deepShadowFile = ropen(tempTsmName, "w+b", fileTransparencyShadow);

                                // register temporary for deletion
                                registerFrameTemporary(tempTsmName, TRUE);
                            }
                            else {
                                deepShadowFile = ropen(displayName, "wb", fileTransparencyShadow);
                            }

                            if (deepShadowFile != NULL) {
                                numActiveDisplays++;
                                datas[numDisplays].started = true;
                                flags |= OPTIONS_FLAGS_DEEP_SHADOW_RENDERING;

                                deepShadowIndex = new int[xBuckets * yBuckets * 2](); // value-initialised (spec 067, R11): a cancelled frame leaves places no bucket wrote, and the index is written whole
                                deepShadowFileName = strdup(displayName);

                                // Write the header
                                fwrite(&header, sizeof(CDeepShadowHeader), 1, deepShadowFile);

                                // Save the index start
                                deepShadowIndexStart = ftell(deepShadowFile);

                                // Write the dummy index
                                fwrite(deepShadowIndex, sizeof(int), xBuckets * yBuckets * 2, deepShadowFile);

                                // Parse the tsm parameters
                                for (j = 0; j < cDisplay->numParameters; j++) {
                                    if (strcmp(cDisplay->parameters[j].name, "threshold") == 0) {
                                        float *val = (float *)cDisplay->parameters[j].data;

                                        tsmThreshold = val[0];
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        else if (netClient == INVALID_SOCKET) {

            // A display driver, or the callbacks of RiCustomDisplay: the display host loads, checks, binds and starts it
            SDisplaySpec spec;
            bool haveDriver = true;
            if (strcmp(outDevice, "custom") == 0) {
                spec.customStart = cDisplay->startFunction;
                spec.customData = cDisplay->dataFunction;
                spec.customFinish = cDisplay->finishFunction;
            }
            else if (locateFileEx(deviceFile, outDevice, osModuleExtension, displayPath)) {
                spec.module = deviceFile;
            }
            else {
                error(CODE_SYSTEM, "Failed to open out device \"%s\" (error: %s)\n", cDisplay->outDevice, osModuleError());
                haveDriver = false;
            }

            if (haveDriver) {
                fillDisplaySpec(spec, cDisplay, displayName, xres, yres, dspNumChannels, datas[numDisplays].channels, valueTypes);
                datas[numDisplays].hostIndex = displayHost->add(spec);
                // GSHTODO: the sample names the driver is given are now quite incorrect
                if (displayHost->startDisplay(datas[numDisplays].hostIndex)) {
                    numActiveDisplays++;
                    datas[numDisplays].started = true;
                }
                else
                    numStartFailures++;
            }
        }

        numDisplays++;
    }

    // copy the sample and sampled defaults order for fast access

    // Note: sampleOrder is used to unpack variables from the varying state into
    // the extraSamples buffer for each fragment

    // Note: compChannelOrder and nonCompChannelOrder are used during the composite
    // loops to alter the way we composite AOV channels

    sampleOrder = new int[numExtraChannels * 2]; // variableEntry,numSamples
    sampleDefaults = new float[numExtraSamples];
    compChannelOrder = new int[numExtraChannels * 4]; // offset,numSamples,matteMode,variableEntry
    nonCompChannelOrder = new int[numExtraChannels * 4];
    numExtraCompChannels = 0;
    numExtraNonCompChannels = 0;

    int sampleOffset = 0; // rgbaz
    for (i = 0, k = 0; i < numDisplays; i++) {
        for (j = 0; j < datas[i].numChannels; j++) {
            // skip standard channels
            if (datas[i].channels[j].outType == -1)
                continue;
            // skip duplicate channels
            if (datas[i].channels[j].variable == NULL)
                continue;

            if (datas[i].channels[j].fill) {
                for (s = 0; s < datas[i].channels[j].numSamples; s++)
                    sampleDefaults[sampleOffset + s] = datas[i].channels[j].fill[s];
            }
            else {
                for (s = 0; s < datas[i].channels[j].numSamples; s++)
                    sampleDefaults[sampleOffset + s] = 0;
            }

            sampleOrder[k++] = datas[i].channels[j].outType;
            sampleOrder[k++] = datas[i].channels[j].numSamples;

            if (datas[i].channels[j].filterType > AOV_FILTER_SPECIALFILTERS) {
                // verify it matches the main pixel filter
            }

            // _only_ color can be composited
            if ((datas[i].channels[j].variable->type == TYPE_COLOR) && (datas[i].channels[j].filterType == AOV_FILTER_DEFAULT)) {
                // FIXME: this logic should cope with user filter choice
                compChannelOrder[numExtraCompChannels * 4 + 0] = sampleOffset;
                compChannelOrder[numExtraCompChannels * 4 + 1] = datas[i].channels[j].numSamples;
                compChannelOrder[numExtraCompChannels * 4 + 2] = datas[i].channels[j].matteMode;
                compChannelOrder[numExtraCompChannels * 4 + 3] = datas[i].channels[j].outType;
                numExtraCompChannels++;
            }
            else {
                nonCompChannelOrder[numExtraNonCompChannels * 4 + 0] = sampleOffset;
                nonCompChannelOrder[numExtraNonCompChannels * 4 + 1] = datas[i].channels[j].numSamples;
                nonCompChannelOrder[numExtraNonCompChannels * 4 + 2] = datas[i].channels[j].matteMode;
                nonCompChannelOrder[numExtraNonCompChannels * 4 + 3] = datas[i].channels[j].outType;
                numExtraNonCompChannels++;
            }

            sampleOffset += datas[i].channels[j].numSamples;
        }
    }
    assert(numExtraCompChannels + numExtraNonCompChannels == numExtraChannels);
    assert(k == 2 * numExtraChannels);

    // If we are not outputting Z, do not perform midpoint calculations
    // it is slower and we're not outputting the data
    if (!hasZOutput && (depthFilter == DEPTH_MID)) {
        depthFilter = DEPTH_MIN;
    }

    // No active displays? Abort rendering. When every display of the frame failed to start, say so once and name the frame: the exit
    // status is then 255, where a script would take a frame with no image for a success (spec 067, the fifth exception of FR-001)
    if (numActiveDisplays == 0) {
        if (numStartFailures > 0)
            reportAllDisplaysFailed(frame, "every display failed to start, no image is written");
        hiderFlags |= HIDER_BREAK;
    }
}
