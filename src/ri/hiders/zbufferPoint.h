/**
 * Project: openRender
 *
 * File: zbufferPoint.h
 *
 * Description:
 *   This file defines the interface for zbufferPoint.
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

// This is the portion of Pixie that draws a point into the zbuffer

int i;
const int flags = grid->flags;
[[maybe_unused]] const bool deferredGrid = (flags & RASTER_DEFERRED_LIGHTING) != 0 && (flags & RASTER_MATTE) == 0; // spec 042 (D20): see zbufferQuad.h
const int *bounds = grid->bounds;
const float *vertices = grid->vertices;
const float *sizes = grid->sizes;
const int xres = sampleWidth - 1;
const int yres = sampleHeight - 1;

// Iterate over every quad
for (i = grid->numVertices; i > 0; i--, vertices += numVertexSamples, bounds += 4, sizes += 2) {

    // Trivial rejects
    if (bounds[1] < left)
        continue;
    if (bounds[3] < top)
        continue;
    if (bounds[0] >= right)
        continue;
    if (bounds[2] >= bottom)
        continue;

    int xmin = bounds[0] - left; // Convert the bound into the current bucket
    int ymin = bounds[2] - top;
    int xmax = bounds[1] - left;
    int ymax = bounds[3] - top;

    // Clamp the bound in the current bucket
    if (0 > xmin) {
        xmin = 0;
    }
    if (0 > ymin) {
        ymin = 0;
    }
    if (xres < xmax) {
        xmax = xres;
    }
    if (yres < ymax) {
        ymax = yres;
    }

    float xcent, ycent;
    int x, y;
    for (ycent = top + ymin + 0.5f, y = ymin; y <= ymax; y++, ycent++) {
        for (xcent = left + xmin + 0.5f, x = xmin; x <= xmax; x++, xcent++) {

            const float dx = xcent - vertices[0];
            const float dy = ycent - vertices[1];

            if ((dx * dx + dy * dy) < sizes[0] * sizes[0]) {
                float *sample = &fb[y][x * SAMPLES_PER_PIXEL];
                const float z = vertices[2];

                if (z < sample[0] || (z == sample[0] && tieKeyLess(RASTER_TIE_KEY(vertices), loadTieKey(sample + 4))) || (flags & RASTER_SHADE_HIDDEN)) {
                    if (z > hiderFrameValue().clipMin) {
                        if (flags & RASTER_UNSHADED) {
                            shadeGrid(grid, FALSE);
                            rasterDrawPrimitives(grid);
                            return;
                        }

                        sample[0] = z;
                        storeTieKey(sample + 4, RASTER_TIE_KEY(vertices));
                        if (directBucket)
                            deferredRefs[(size_t)y * totalWidth + x] = deferredGrid ? newDeferredRef(grid, (int)((vertices - grid->vertices) / numVertexSamples), 0.0f, 0.0f, 0.0f) : nullptr;
                        sample[7] = (flags & RASTER_MATTE) ? 1.0f : 0.0f; // matte flag: rasterEnd writes alpha 0 (GitHub #367)
                        if (flags & RASTER_MATTE) {
                            // Matte: colour 0, keep the depth just written (GitHub #364)
                            initv(sample + 1, 0);
                        }
                        else {
                            sample[1] = vertices[3];
                            sample[2] = vertices[4];
                            sample[3] = vertices[5];
                        }

                        // Update the occlusion cache
                        COcclusionNode *cNode = getNode(x, y);

                        touchNode(cNode, z);
                    }
                }
            }
        }
    }
}
