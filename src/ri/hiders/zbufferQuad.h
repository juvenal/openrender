/**
 * Project: openRender
 *
 * File: zbufferQuad.h
 *
 * Description:
 *   This file defines the interface for zbufferQuad.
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

// This is the render code portion that draws a quad into the zbuffer
int i, j;
const int *bounds = grid->bounds;
const float *vertices = grid->vertices;
const int xres = sampleWidth - 1;
const int yres = sampleHeight - 1;
const int udiv = grid->udiv;
const int vdiv = grid->vdiv;
const int flags = grid->flags;

// ShadingInterpolation "constant" (GitHub #204): a pixel takes the colour of the quad's v0 corner (grid vertex
// (i, j)); the depth keeps the true u and v. With "smooth" cu and cv are u and v, bit for bit.
const bool constantShading = (flags & RASTER_CONSTANT_SHADING) != 0;

// Spec 042 (D20): a direct bucket keeps a material reference per sample; a grid that is not lit at the bucket's end (a Surface's, a matte one) stores none, so an earlier reference never survives it
[[maybe_unused]] const bool deferredGrid = (flags & RASTER_DEFERRED_LIGHTING) != 0 && (flags & RASTER_MATTE) == 0;

// Squared sample-space distance threshold for a sub-pixel top edge.
// Scales with PixelSamples so the "shorter than 1 pixel" test stays correct
// regardless of the super-sampling rate.
const float degenerateEdgeSq = (float)(fp.sampling.nx * fp.sampling.nx + fp.sampling.ny * fp.sampling.ny);

// Iterate over every quad
for (j = 0; j < vdiv; j++) {
    for (i = 0; i < udiv; i++, bounds += 4, vertices += numVertexSamples) {

        // Trivial rejects
        if (bounds[1] < left)
            continue;
        if (bounds[3] < top)
            continue;
        if (bounds[0] >= right)
            continue;
        if (bounds[2] >= bottom)
            continue;

        // Extract the quad corners
        const float *v0 = vertices;
        const float *v1 = vertices + numVertexSamples;
        const float *v2 = v1 + udiv * numVertexSamples;
        const float *v3 = v2 + numVertexSamples;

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

        // This macro is used to check whether the sample is inside the quad or not;
        // rasterEdge() keeps it watertight, so a sample on an edge shared by two
        // quads lands in exactly one (GitHub #50). Same test as the stochastic
        // hider's checkPixel.
#define checkPixel(__op)                                                                                  \
    float aleft, atop, aright, abottom;                                                                   \
                                                                                                          \
    if (!rasterQuadCover(xcent, ycent, v0, v1, v2, v3, (0 __op 1), waived, aleft, atop, aright, abottom)) \
        continue;                                                                                         \
                                                                                                          \
    const float u = aleft / (aleft + aright);                                                             \
    const float v = atop / (atop + abottom);                                                              \
    const float z = rasterQuadDepth(v0[COMP_Z], v1[COMP_Z], v2[COMP_Z], v3[COMP_Z], u, v);

#define recordPixel()                                                                                                                         \
    float *sample = &fb[y][x * SAMPLES_PER_PIXEL];                                                                                            \
    if (z < sample[0] || (z == sample[0] && tieKeyLess(RASTER_TIE_KEY(vertices), loadTieKey(sample + 4))) || (flags & RASTER_SHADE_HIDDEN)) { \
        if (z > hiderFrameValue().clipMin) {                                                                                                  \
            if (flags & RASTER_UNSHADED) {                                                                                                    \
                shadeGrid(grid, FALSE);                                                                                                       \
                rasterDrawPrimitives(grid);                                                                                                   \
                return;                                                                                                                       \
            }                                                                                                                                 \
                                                                                                                                              \
            sample[0] = z;                                                                                                                    \
            storeTieKey(sample + 4, RASTER_TIE_KEY(vertices));                                                                                \
            if (directBucket)                                                                                                                 \
                deferredRefs[(size_t)y * totalWidth + x] = deferredGrid ? newDeferredRef(grid, (int)((vertices - grid->vertices) / numVertexSamples), \
                                                                                         constantShading ? 0.0f : u, constantShading ? 0.0f : v, 0.0f) \
                                                                        : nullptr;                                                                \
            sample[7] = (flags & RASTER_MATTE) ? 1.0f : 0.0f; /* matte flag: rasterEnd writes alpha 0 (GitHub #367) */                       \
            if (flags & RASTER_MATTE) {                                                                                                       \
                /* Matte: colour 0, keep the depth just written (GitHub #364) */                                                             \
                initv(sample + 1, 0);                                                                                                         \
            }                                                                                                                                 \
            else {                                                                                                                            \
                const float cu = constantShading ? 0.0f : u;                                                                                  \
                const float cv = constantShading ? 0.0f : v;                                                                                  \
                sample[1] = (v0[3] * (1 - cu) + v1[3] * cu) * (1 - cv) + (v2[3] * (1 - cu) + v3[3] * cu) * cv;                                \
                sample[2] = (v0[4] * (1 - cu) + v1[4] * cu) * (1 - cv) + (v2[4] * (1 - cu) + v3[4] * cu) * cv;                                \
                sample[3] = (v0[5] * (1 - cu) + v1[5] * cu) * (1 - cv) + (v2[5] * (1 - cu) + v3[5] * cu) * cv;                                \
            }                                                                                                                                 \
                                                                                                                                              \
            COcclusionNode *cNode = getNode(x, y);                                                                                            \
                                                                                                                                              \
            touchNode(cNode, z);                                                                                                              \
        }                                                                                                                                     \
    }

        // The winding comes from the first triangle, or from the second one when the top edge is
        // shorter than a pixel in sample space or the first has no usable area or a tiny left edge
        // (see rasterQuadOrientation()); noise in a near-zero top edge makes the first one's sign
        // unreliable.
        const int tinyEdges = rasterQuadTinyEdges(v0, v1, v2, v3);
        const int waived = rasterQuadWaived(tinyEdges);
        float a = rasterQuadOrientation(v0, v1, v2, v3, tinyEdges, degenerateEdgeSq);
        if (a > 0) {

            if (flags & (RASTER_DRAW_BACK | RASTER_SHADE_BACKFACE)) {

                float xcent, ycent;
                int x, y;
                for (ycent = top + ymin + 0.5001011f, y = ymin; y <= ymax; y++, ycent++) {
                    for (xcent = left + xmin + 0.5001011f, x = xmin; x <= xmax; x++, xcent++) {

                        checkPixel(<);

                        recordPixel();
                    }
                }
            }
        }
        else {
            if (flags & (RASTER_DRAW_FRONT | RASTER_SHADE_BACKFACE)) {

                float xcent, ycent;
                int x, y;
                for (ycent = top + ymin + 0.5001011f, y = ymin; y <= ymax; y++, ycent++) {
                    for (xcent = left + xmin + 0.5001011f, x = xmin; x <= xmax; x++, xcent++) {

                        checkPixel(>);

                        recordPixel();
                    }
                }
            }
        }
    }

    vertices += numVertexSamples;
}
