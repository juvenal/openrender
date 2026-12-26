/**
 * Project: openRender
 *
 * File: stats.cpp
 *
 * Description:
 *   This file implements the functionality for stats.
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
//  File				:	stats.h
//  Classes				:	CStats
//  Description			:	Holds statistics about the renderer
//
////////////////////////////////////////////////////////////////////////
#include <stdio.h>

#ifndef _WINDOWS
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
#endif

#include "os.h"
#include "diagnostics.h"
#include "stats.h"

CStats stats;

// The statistics signal (SIGHUP, SIGINFO). The handler only wakes a thread: formatting text inside a handler is not safe (a signal that lands in
// the interrupted thread's own snprintf meets a lock the C library already holds, and macOS aborts the process on it), so the handler writes one
// byte to a pipe, which is async-signal-safe, and a thread of its own reads the pipe and prints the report in an ordinary context. Requests
// that pile up while a report is printing are answered by one report (it is current when it is printed).
#ifndef _WINDOWS
namespace {
    int statsPipe[2] = {-1, -1};
    pthread_t statsThread;
    bool statsThreadRunning = false;
    pid_t statsOwner = 0; // the process that started the thread: a forked child shares the pipe and has no thread

    void *statsThreadMain(void *) {
        for (;;) {
            char bytes[256];
            const ssize_t n = read(statsPipe[0], bytes, sizeof(bytes));
            if (n > 0) {
                // every request that arrived meanwhile is answered by one report
                for (ssize_t i = 0; i < n; i++)
                    if (bytes[i] == 'q')
                        return nullptr;
                stats.printStats(3);
            }
            else if (n == 0 || errno != EINTR) {
                return nullptr;
            }
        }
    }

    // At exit: the thread is told to stop and joined, so it is never inside a report while the process tears down. A child made by fork()
    // (the -P servers, before the exec) has the flag but not the thread: it must neither join nor write to the parent's pipe.
    void stopStatsSignalThread() {
        if (!statsThreadRunning || getpid() != statsOwner)
            return;
        statsThreadRunning = false;
        const char byte = 'q';
        (void)!write(statsPipe[1], &byte, 1);
        pthread_join(statsThread, nullptr);
    }
} // namespace

void startStatsSignalThread() {
    if (statsThreadRunning || pipe(statsPipe) != 0)
        return;
    for (int i = 0; i < 2; i++)
        fcntl(statsPipe[i], F_SETFD, fcntl(statsPipe[i], F_GETFD) | FD_CLOEXEC);
    fcntl(statsPipe[1], F_SETFL, fcntl(statsPipe[1], F_GETFL) | O_NONBLOCK);
    // The thread blocks every signal: SIGINT and SIGTERM stay with the thread that reads the scene (the cancel request interrupts that read),
    // and the stats signals are taken by whichever thread the system picks, which only writes a byte
    sigset_t all, previous;
    sigfillset(&all);
    pthread_sigmask(SIG_SETMASK, &all, &previous);
    statsThreadRunning = pthread_create(&statsThread, nullptr, statsThreadMain, nullptr) == 0;
    pthread_sigmask(SIG_SETMASK, &previous, nullptr);
    if (statsThreadRunning) {
        statsOwner = getpid();
        atexit(stopStatsSignalThread);
    }
}
#else
void startStatsSignalThread() {}
#endif

// Signal handler: async-signal-safe (getpid, a write and the saved errno)
extern "C" {
void printStatsHandler(int) {
#ifndef _WINDOWS
    const int saved = errno;
    if (statsPipe[1] >= 0 && getpid() == statsOwner) {
        const char byte = 's';
        (void)!write(statsPipe[1], &byte, 1);
    }
    errno = saved;
#endif
}
}

///////////////////////////////////////////////////////////////////////
// Class				:	CStats
// Method				:	reset
// Description			:	Reset the renderer statistics
// Return Value			:
// Comments				:
void CStats::reset() {
    zoneMemory = 0;
    peakZoneMemory = 0;
    rendererStartTime = osTime();
    rendererStartOverhead = 0;
    numAttributes = 0;
    numXforms = 0;
    numOptions = 0;
    numShaders = 0;
    numShaderInstances = 0;
    numVertexDatas = 0;
    numParameters = 0;
    numPls = 0;
    numObjects = 0;
    numGprims = 0;
    numSurfaces = 0;
    numPeakSurfaces = 0;
    numDelayeds = 0;
    numTextures = 0;
    numEnvironments = 0;
    textureMemory = 0;
    sequenceNumber = 0;
    runningSequenceNumber = 0;
    totalNetRecv = 0;
    totalNetSend = 0;
    frameStartTime = 0;
    frameTime = 0;
    progress = 0;
    numShade = 0;
    numSampled = 0;
    numShaded = 0;
    numTracedRays = 0;
    numReflectionRays = 0;
    numTransmissionRays = 0;
    numGatherRays = 0;
    numPhotonRays = 0;
    numRasterGrids = 0;
    numRasterObjects = 0;
    numRasterGridsCreated = 0;
    numRasterVerticesCreated = 0;
    numRasterGridsShaded = 0;
    numRasterGridsRendered = 0;
    numRasterQuadsRendered = 0;
    numCellGridsShaded = 0;
    numCellGridsReshaded = 0;
    numCellFallbackHits = 0;
    numCellLayouts = 0;
    numSplits = 0;
    numVsplits = 0;
    numUsplits = 0;
    numUVsplits = 0;
    numBlobbies = 0;
    numBlobbyLeaves = 0;
    numBlobbyFieldEvals = 0;
    numBlobbyWeightedEvals = 0;
    numBlobbyCellsVisited = 0;
    numBlobbySurfaceCells = 0;
    numBlobbyLatticeCells = 0;
    numBlobbyTriangles = 0;
    csgFrame = 0;
    resetCsg();
    numTextureMisses = 0;
    transferredTextureData = 0;
    textureSize = 0;
    numPeakTextures = 0;
    numPeakEnvironments = 0;
    peakTextureSize = 0;
    numIndirectDiffuseSamples = 0;
    numOcclusionSamples = 0;
    numIndirectDiffuseRays = 0;
    numOcclusionRays = 0;
    numIndirectDiffusePhotonmapLookups = 0;
    numBrickmapLookups = 0;
    numBrickmapCacheHits = 0;
    numBrickmapCachePageouts = 0;
    numBrickmapCachePageins = 0;
    brickmapPeakMem = 0;
    tesselationPeakMemory = 0;
    tesselationMemory = 0;
    tesselationCacheHits = 0;
    tesselationCacheMisses = 0;
    tesselationOverhead = 0;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CStats
// Method				:	printStats
// Description			:	Prints the statistics
// Return Value			:
// Comments				:
void CStats::printStats(int level) {
    info(CODE_STATS, "---> Renderer current:\n");

    info(CODE_STATS, "       Zone memory: %d/%d (Current/Peak bytes)\n", zoneMemory, peakZoneMemory);
    info(CODE_STATS, "              Time: %.2f seconds\n", osTime() - rendererStartTime);
    info(CODE_STATS, "           Network: %d KB received, %d KB sent\n", totalNetRecv >> 10, totalNetSend >> 10);

    info(CODE_STATS, "---> End of frame stats:\n");
    info(CODE_STATS, "              Time:  %.2f seconds\n", frameTime);

    info(CODE_STATS, "->Memory\n");
    info(CODE_STATS, "             Xform: %d (instances)\n", numXforms.load());
    info(CODE_STATS, "        Attributes: %d (instances)\n", numAttributes.load());
    info(CODE_STATS, "             Gprim: %d (instances)\n", numGprims.load());
    info(CODE_STATS, "           Options: %d (instances)\n", numOptions.load());
    info(CODE_STATS, "          Textures: %d(%d) (bytes(instances))\n", textureMemory, numTextures.load());
    info(CODE_STATS, "         Zone Peak: %d (bytes)\n", peakZoneMemory);

    if (level >= 2) {
        info(CODE_STATS, "->Rasterizer\n");

        if (numRasterGridsCreated > 0) {
            info(CODE_STATS, "      Grid Culling: %.2f (percent)\n", 100 * (numRasterGridsCreated - numRasterGridsShaded) / (float)numRasterGridsCreated);
            info(CODE_STATS, "       Vertex/Grid: %.2f (%d/%d)\n", numRasterVerticesCreated / (float)numRasterGridsCreated, numRasterVerticesCreated, numRasterGridsCreated);
            info(CODE_STATS, "          Overdraw: %.2f (times)\n", numRasterGridsRendered / (float)numRasterGridsCreated);
        }

        if (numCellLayouts.load() > 0 || numCellFallbackHits.load() > 0) {
            info(CODE_STATS, "        Cell grids: %d (shaded)  %d (layouts)  %d (fallback hits)  %d (reshaded)\n", numCellGridsShaded.load(), numCellLayouts.load(), numCellFallbackHits.load(), numCellGridsReshaded.load());
        }

        info(CODE_STATS, "          Surfaces: %d       (peak)\n", numPeakSurfaces);

        if (numSplits > 0) {
            info(CODE_STATS, "          U splits: %4.2f %%\n", 100 * numUsplits / (float)numSplits);
            info(CODE_STATS, "          V splits: %4.2f %%\n", 100 * numVsplits / (float)numSplits);
            info(CODE_STATS, "         UV splits: %4.2f %%\n", 100 * numUVsplits / (float)numSplits);
        }

        if (numBlobbies > 0) {
            info(CODE_STATS, "->Blobby\n");
            info(CODE_STATS, "        Primitives: %d\n", numBlobbies.load());
            info(CODE_STATS, "   Primitive fields: %d\n", numBlobbyLeaves.load());
            info(CODE_STATS, "       Field evals: %d\n", numBlobbyFieldEvals.load());
            info(CODE_STATS, "     Weighted evals: %d\n", numBlobbyWeightedEvals.load());
            info(CODE_STATS, "     Cells visited: %d\n", numBlobbyCellsVisited.load());
            info(CODE_STATS, "     Surface cells: %d\n", numBlobbySurfaceCells.load());
            info(CODE_STATS, "         Triangles: %d\n", numBlobbyTriangles.load());

            // Two ratios, because they catch different failures.
            //
            // Surface cells against cells visited is near 100% for a
            // healthy walk, since the frontier only crosses faces the
            // surface passes through. It falls if the propagation rule is
            // ever loosened -- pushing all six neighbours unconditionally
            // is the plausible "safer" change -- so it is a guard on the
            // traversal rule rather than a measure of scale.
            //
            // Cells visited against the cells a dense grid over the same
            // extent would have had is the figure SC-012 is actually
            // about: it says directly whether extraction cost tracked the
            // surface or the volume. A continuation walk that had
            // degenerated into sweeping shows up here as a percentage
            // climbing towards 100, which no wall-clock reading would
            // attribute correctly.
            if (numBlobbyCellsVisited > 0) {
                info(CODE_STATS, "     Surface cells: %4.2f %% (of visited)\n", 100 * numBlobbySurfaceCells / (float)numBlobbyCellsVisited);
            }

            if (numBlobbyLatticeCells > 0) {
                info(CODE_STATS, "     Cells visited: %4.2f %% (of a dense grid over the extent)\n", 100 * numBlobbyCellsVisited / (float)numBlobbyLatticeCells);
            }
        }

        // Spec 021: printed whenever the frame contains a solid, zeros included
        if (csgFrameHasSolid) {
            info(CODE_STATS, "->CSG\n");
            info(CODE_STATS, "     CSG classifications: %d\n", numCsgClassifications.load());
            info(CODE_STATS, "          CSG seam splits: %d\n", numCsgSeamSplits.load());
            info(CODE_STATS, "  CSG instances resolved: %d\n", numCsgInstancesResolved.load());
            info(CODE_STATS, "CSG procedural expansions: %d\n", numCsgProceduralExpansions.load());
        }

        info(CODE_STATS, "->Raytracer\n");
        info(CODE_STATS, "      Total Traced: %d\n", numTracedRays);
        info(CODE_STATS, "        Reflection: %d\n", numReflectionRays);
        info(CODE_STATS, "      Transmission: %d\n", numTransmissionRays);
        info(CODE_STATS, "            Gather: %d\n", numGatherRays);
        info(CODE_STATS, "  Indirect Diffuse: %d\n", numIndirectDiffuseRays);
        info(CODE_STATS, "         Occlusion: %d\n", numOcclusionRays);
        info(CODE_STATS, "           Photons: %d\n", numPhotonRays);
    }

    if (level >= 3) {
        info(CODE_STATS, "->Textures\n");
        info(CODE_STATS, "              Peak: %d (texture instances) %d (environment instances)\n", numPeakTextures, numPeakEnvironments);
        info(CODE_STATS, "       Peak memory: %d (bytes)\n", peakTextureSize);
        info(CODE_STATS, "      Cache Misses: %d (times)\n", numTextureMisses);

        if (numTextureMisses > 0) {
            info(CODE_STATS, "     Avg. Transfer: %.2f (bytes per miss %d bytes total)\n", transferredTextureData / (float)numTextureMisses, transferredTextureData);
        }

        info(CODE_STATS, "->Shader\n");
        if (numSampled > 0) {
            info(CODE_STATS, "     Avg. Sampling: %.2f (points)\n", numSampled / (float)numShade);
            info(CODE_STATS, "      Avg. Shading: %.2f (points)\n", numShaded / (float)numShade);
        }

        info(CODE_STATS, "->Global Illumination\n");
        info(CODE_STATS, "       Num Samples: %d (indirectdiffuse), %d (occlusion)\n", numIndirectDiffuseSamples, numOcclusionSamples);
        info(CODE_STATS, "          Num Rays: %d (indirectdiffuse), %d (occlusion)\n", numIndirectDiffuseRays, numOcclusionRays);
        info(CODE_STATS, " Photonmap Lookups: %d\n", numIndirectDiffusePhotonmapLookups);

        info(CODE_STATS, "->3D Textures\n");
        info(CODE_STATS, "       Peak memory: %d (bytes)\n", brickmapPeakMem);
        info(CODE_STATS, "           lookups: %d (times)\n", numBrickmapLookups.load());
        info(CODE_STATS, "        Cache Hits: %d (times)\n", numBrickmapCacheHits.load());
        info(CODE_STATS, "   Bricks paged in: %d (bricks)\n", numBrickmapCachePageins.load());
        info(CODE_STATS, "  Bricks paged out: %d (bricks)\n", numBrickmapCachePageouts);

        info(CODE_STATS, "->Tessellation Cache\n");
        info(CODE_STATS, "       Peak memory: %d (bytes)\n", tesselationPeakMemory);
        info(CODE_STATS, "            memory: %d (bytes)\n", tesselationMemory);
        info(CODE_STATS, "        Cache hits: %d (times)\n", tesselationCacheHits.load());
        info(CODE_STATS, "      Cache misses: %d (times)\n", tesselationCacheMisses.load());
        info(CODE_STATS, "    Tess. Overhead: %d (bytes)\n", tesselationOverhead);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CStats
// Method				:	forEachQuantity
// Description			:	The quantities of the end-of-frame report as numbers (spec 067, contracts/events.md `stats`)
// Return Value			:	-
// Comments				:	The names and the order are the table of the contract; `frame` marks the quantities that start again with each frame. A
//							ratio whose divisor is 0 is not given, so the event never carries inf or NaN. printStats() is not changed: its text rounds
//							what is given here
void CStats::forEachQuantity(void (*visit)(void *state, const SStatsQuantity &quantity), void *state) const {
    auto whole = [&](const char *name, long long value, bool perFrame = false) {
        const SStatsQuantity quantity = {name, true, value, (double)value, perFrame};
        visit(state, quantity);
    };
    auto real = [&](const char *name, double value, bool perFrame = false) {
        const SStatsQuantity quantity = {name, false, 0, value, perFrame};
        visit(state, quantity);
    };

    real("frameCpuTime", frameTime, true);
    real("elapsedTime", osTime() - rendererStartTime);

    whole("zoneMemory", zoneMemory);
    whole("peakZoneMemory", peakZoneMemory);
    whole("netBytesReceived", totalNetRecv);
    whole("netBytesSent", totalNetSend);

    whole("numXforms", numXforms.load());
    whole("numAttributes", numAttributes.load());
    whole("numGprims", numGprims.load());
    whole("numOptions", numOptions.load());
    whole("textureMemory", textureMemory);
    whole("numTextures", numTextures.load());

    whole("numRasterGridsCreated", numRasterGridsCreated);
    whole("numRasterGridsShaded", numRasterGridsShaded);
    whole("numRasterVerticesCreated", numRasterVerticesCreated);
    whole("numRasterGridsRendered", numRasterGridsRendered);
    whole("numPeakSurfaces", numPeakSurfaces);
    whole("numSplits", numSplits);
    whole("numUsplits", numUsplits);
    whole("numVsplits", numVsplits);
    whole("numUVsplits", numUVsplits);

    whole("numCellGridsShaded", numCellGridsShaded.load());
    whole("numCellLayouts", numCellLayouts.load());
    whole("numCellFallbackHits", numCellFallbackHits.load());
    whole("numCellGridsReshaded", numCellGridsReshaded.load());

    whole("numBlobbies", numBlobbies.load());
    whole("numBlobbyLeaves", numBlobbyLeaves.load());
    whole("numBlobbyFieldEvals", numBlobbyFieldEvals.load());
    whole("numBlobbyWeightedEvals", numBlobbyWeightedEvals.load());
    whole("numBlobbyCellsVisited", numBlobbyCellsVisited.load());
    whole("numBlobbySurfaceCells", numBlobbySurfaceCells.load());
    whole("numBlobbyTriangles", numBlobbyTriangles.load());
    whole("numBlobbyLatticeCells", numBlobbyLatticeCells);

    whole("numCsgClassifications", numCsgClassifications.load(), true);
    whole("numCsgSeamSplits", numCsgSeamSplits.load(), true);
    whole("numCsgInstancesResolved", numCsgInstancesResolved.load(), true);
    whole("numCsgProceduralExpansions", numCsgProceduralExpansions.load(), true);

    whole("numTracedRays", numTracedRays);
    whole("numReflectionRays", numReflectionRays);
    whole("numTransmissionRays", numTransmissionRays);
    whole("numGatherRays", numGatherRays);
    whole("numIndirectDiffuseRays", numIndirectDiffuseRays);
    whole("numOcclusionRays", numOcclusionRays);
    whole("numPhotonRays", numPhotonRays);

    whole("numPeakTextures", numPeakTextures);
    whole("numPeakEnvironments", numPeakEnvironments);
    whole("peakTextureSize", peakTextureSize);
    whole("numTextureMisses", numTextureMisses);
    whole("transferredTextureData", transferredTextureData);

    whole("numSampled", numSampled);
    whole("numShaded", numShaded);
    whole("numShade", numShade);

    whole("numIndirectDiffuseSamples", numIndirectDiffuseSamples);
    whole("numOcclusionSamples", numOcclusionSamples);
    whole("numIndirectDiffusePhotonmapLookups", numIndirectDiffusePhotonmapLookups);

    whole("brickmapPeakMem", brickmapPeakMem);
    whole("numBrickmapLookups", numBrickmapLookups.load());
    whole("numBrickmapCacheHits", numBrickmapCacheHits.load());
    whole("numBrickmapCachePageins", numBrickmapCachePageins.load());
    whole("numBrickmapCachePageouts", numBrickmapCachePageouts);

    whole("tesselationPeakMemory", tesselationPeakMemory);
    whole("tesselationMemory", tesselationMemory);
    whole("tesselationCacheHits", tesselationCacheHits.load());
    whole("tesselationCacheMisses", tesselationCacheMisses.load());
    whole("tesselationOverhead", tesselationOverhead, true);

    // The ratios, each from the quantities above and absent when its divisor is 0
    if (numRasterGridsCreated > 0) {
        const double grids = numRasterGridsCreated;
        real("gridCullingPercent", 100.0 * (numRasterGridsCreated - numRasterGridsShaded) / grids);
        real("verticesPerGrid", numRasterVerticesCreated / grids);
        real("overdraw", numRasterGridsRendered / grids);
    }
    if (numSplits > 0) {
        real("uSplitPercent", 100.0 * numUsplits / numSplits);
        real("vSplitPercent", 100.0 * numVsplits / numSplits);
        real("uvSplitPercent", 100.0 * numUVsplits / numSplits);
    }
    if (numBlobbyCellsVisited.load() > 0)
        real("surfaceCellPercent", 100.0 * numBlobbySurfaceCells.load() / numBlobbyCellsVisited.load());
    if (numBlobbyLatticeCells > 0)
        real("visitedCellPercent", 100.0 * numBlobbyCellsVisited.load() / numBlobbyLatticeCells);
    if (numTextureMisses > 0)
        real("bytesPerTextureMiss", transferredTextureData / (double)numTextureMisses);
    if (numShade > 0) {
        real("averageSampling", numSampled / (double)numShade);
        real("averageShading", numShaded / (double)numShade);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CStats
// Method				:	check
// Description			:	Make sure everything is deallocated
// Return Value			:
// Comments				:
void CStats::check() {

    // Sanity check
    // Make sure we deallocated everything that we allocated
    assert(numAttributes == 0);
    assert(numXforms == 0);
    assert(numOptions == 0);
    assert(numShaders == 0);
    assert(numShaderInstances == 0);
    assert(numObjects == 0);
    assert(numGprims == 0);
    assert(numSurfaces == 0);
    assert(numParameters == 0);
    assert(numVertexDatas == 0);
    assert(numPls == 0);
    assert(numDelayeds == 0);
    assert(numTextures == 0);
    assert(numEnvironments == 0);

    assert(textureMemory == 0);
    assert(zoneMemory == 0);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CStats
// Method				:	resetCsg
// Description			:	Zero the per-frame CSG counters (spec 021)
// Return Value			:
// Comments				:	Called by reset() and at every RiWorldBegin, since
//							reset() runs only once per RiBegin
void CStats::resetCsg() {
    numCsgClassifications = 0;
    numCsgSeamSplits = 0;
    numCsgInstancesResolved = 0;
    numCsgProceduralExpansions = 0;
    csgFrameHasSolid = FALSE;
    csgFrame++;
}
