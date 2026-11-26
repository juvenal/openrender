/**
 * Project: openRender
 *
 * File: tests/cellshading/test_cell_shading.cpp
 *
 * Description:
 *   Spec 054, Phase 2 (tasks.md T051, T053, T054; contracts/tests.md). One in-process program, one mode per ctest. It renders the generated scenes
 *   (examples/rib/tests/cell-*.rib, specs/054-shading-rate-all-hiders/tools/gen_scenes.py) with RiReadArchive inside its own session and reads the
 *   frame through the grid-shade observer of CHider::shadeGridVertices (every FULL grid shading: the grid's surface and range, the vertex outputs
 *   Ci and Oi), the statistics counters and the images the file display wrote.
 *
 *   set <kind>      CellSet_<kind>, CellSet_Displaced, CellSet_DefaultSurface (FR-011, SC-002): on a frame-filling static opaque scene the set of
 *                   grids the raytrace hider shades for its camera hits with Option "shadingrate" "camerahits" "cells" equals REYES's set, and the
 *                   vertex outputs of every grid are bit-identical and no grid vertex has a differing point key (Shading's point-key observer;
 *                   the reyes frame must be full: alpha 1 everywhere)
 *   layout          CellMap_LayoutEqualsReyes (FR-011, research R12): the leaves (surface, range and divisions, time ignored) the raytrace cell shader's
 *                   layouts hold equal the leaves REYES dices, under a non-dyadic ShadingRate, binary dicing, minsplits and depth of field
 *   foot-width      CellFoot_Width (FR-020): the filter width is sqrt(ShadingRate) pixels on reyes, on the raytrace cell path and on the per-hit fallback
 *   foot-deriv      CellFoot_Deriv (FR-021): Du, Dv, Deriv, area and calculatenormal on cell hits are REYES's grid finite differences
 *   foot-secondary  CellFoot_SecondaryUnchanged (FR-015): a secondary hit's footprint is byte-identical with cells and with hits
 *   aov             CellShade_AovChannels: a cell-shaded scene with extra channels (AOVs): per-channel vertex values bit-identical to REYES's, and the write-back
 *                   of a constant colour channel byte for byte equal to the per-hit image
 *   silhouette      CellSet_Silhouette (Q6): the two sets of a sphere with a silhouette; the differences are recorded and not asserted equal
 *   transparency    CellShade_Transparency (FR-010): the continuation hit behind a transparent surface is cell-shaded as well (both surfaces report
 *                   grids), and the frame's opacity is the one per-hit shading produces
 *   rate            CellRate_CountsIndependentOfSamples (FR-001, FR-002, SC-001): on reyes, zbuffer and raytrace (cells) the number of shaded
 *                   vertices does not depend on PixelSamples and the number of micropolygons scales as 1 / ShadingRate within one division per grid edge
 *   once            CellShade_OncePerGrid (FR-012): at -t:4 on a frame of many buckets each (grid, time) is shaded exactly once and the image
 *                   equals the one of -t:1 byte for byte
 *   fallback        CellShade_Fallback (FR-014): an implicit surface, a DSO object and a depth-of-field frame fall back to per-hit shading and
 *                   are counted; the others still shade cells
 *   sparse          CellShade_SparseLargeObject (FR-013, SC-007): a one-pixel strip of a huge plane shades no more grids than REYES dices
 *   tilted          CellInterp_TiltedPlaneResidual (characterisation, no threshold): the residual of the parametric interpolation of the cells
 *                   against REYES's screen-space interpolation on a tilted plane
 *   constant        CellMap_ConstantInterpolation (RQ1, FR-063): under ShadingInterpolation "constant" every pixel of the raytrace cell image is
 *                   the value of one grid vertex (the v0 corner of the quad (i, j) that #204 chose)
 *   matte           CellShade_MatteDepth (FR-016, FR-004): the z display and the matte pixels with cells equal the ones with hits byte for byte,
 *                   for every opaque cell-set scene and a matte sphere
 *
 *   time-openstatic CellTime_OpenShutterStatic (FR-017, NQ1, Phase 5): an open shutter and nothing moving: the raytrace cell path shades at time 0 only
 *   strata-times   ReyesStrata_Times (FR-017, NQ3 to NQ5, Phase 5): reyes with cells shades a frame static for shading at time 0 only and any other frame at the
 *                   17 strata, for every surface, with the raytrace cell path's (grid, time) set and vertex outputs; with hits the starting tree's model
 *   strata-zbuffer ZbufferTime0_Unchanged (RQ5, Phase 5): zbuffer's image and shading times with cells equal the ones with hits in a frame that is not static
 *   strata-constant ReyesStrata_ConstantComposes (Phase 5): ShadingInterpolation "constant" over the strata on reyes and on the raytrace cell path
 *
 *   Red on the starting tree: the Option exists but a raytrace camera hit is still shaded per hit, so no raytrace run reports a grid.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 */
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <tiffio.h>
#include <unistd.h>
#include <vector>

#include "common/stats.h"
#include "cellShading.h"
#include "hider.h"
#include "object.h"
#include "patchLayout.h"
#include "ri.h"
#include "renderer.h"
#include "riHooks.h"
#include "shading.h"

namespace {

    int g_passed = 0, g_failed = 0;

#define CHECK(cond, label)                                                                  \
    do {                                                                                    \
        if (cond)                                                                           \
            ++g_passed;                                                                     \
        else {                                                                              \
            ++g_failed;                                                                     \
            fprintf(stderr, "  FAIL %s:%d: %s -- %s\n", __FILE__, __LINE__, #cond, label); \
        }                                                                                   \
    } while (0)

    std::string g_sceneDir; // examples/rib/tests
    std::string g_pluginImplicit, g_pluginDlo;

    // ---- what a run records ------------------------------------------------------------------------------------------------------

    // A TIFF the file display wrote (Quantize 0: 32-bit float samples; a quantized file is converted to [0, 1]), every channel of every pixel
    struct FloatImage {
            int width = 0, height = 0, channels = 0;
            std::vector<float> data;
    };

    bool readFloatTiff(const char *path, FloatImage &img) {
        TIFF *tif = TIFFOpen(path, "r");
        if (tif == nullptr)
            return false;
        uint32_t w = 0, h = 0;
        uint16_t spp = 1, bps = 8, fmt = SAMPLEFORMAT_UINT;
        TIFFGetField(tif, TIFFTAG_IMAGEWIDTH, &w);
        TIFFGetField(tif, TIFFTAG_IMAGELENGTH, &h);
        TIFFGetField(tif, TIFFTAG_SAMPLESPERPIXEL, &spp);
        TIFFGetField(tif, TIFFTAG_BITSPERSAMPLE, &bps);
        TIFFGetFieldDefaulted(tif, TIFFTAG_SAMPLEFORMAT, &fmt);
        img.width = (int)w;
        img.height = (int)h;
        img.channels = spp;
        img.data.assign((size_t)w * h * spp, 0.0f);
        std::vector<unsigned char> line(TIFFScanlineSize(tif));
        bool ok = true;
        for (uint32_t y = 0; ok && y < h; ++y) {
            if (TIFFReadScanline(tif, line.data(), y) < 0) {
                ok = false;
                break;
            }
            float *out = &img.data[(size_t)y * w * spp];
            for (size_t i = 0; i < (size_t)w * spp; ++i) {
                if (bps == 32 && fmt == SAMPLEFORMAT_IEEEFP)
                    std::memcpy(&out[i], &line[i * 4], 4);
                else if (bps == 16)
                    out[i] = ((const uint16_t *)line.data())[i] / 65535.0f;
                else
                    out[i] = line[i] / 255.0f;
            }
        }
        TIFFClose(tif);
        return ok;
    }

    struct GridKey {
            uint64_t id;
            uint32_t range[4];
            int udiv, vdiv;
            uint32_t time;
            bool operator<(const GridKey &o) const { return std::memcmp(this, &o, sizeof(GridKey)) < 0; }
            bool operator==(const GridKey &o) const { return std::memcmp(this, &o, sizeof(GridKey)) == 0; }
    };

    // One camera-grid vertex's sample identity, from Shading's point-key observer (spec 039): the surface, the vertex's parameters and its key
    struct KeyRec {
            uint64_t id;
            uint32_t u, v;
            uint64_t full, path;
            int32_t pixelSampleIndex;
            bool operator<(const KeyRec &o) const { return std::memcmp(this, &o, sizeof(KeyRec)) < 0; }
    };

    struct Run {
            std::map<GridKey, std::pair<uint64_t, int>> grids; // the hash of the vertex outputs, the number of reports
            std::map<GridKey, std::vector<uint64_t>> channels; // per grid, one hash per extra channel (AOV) of the frame, in the frame's channel order
            long vertices = 0, quads = 0, slack = 0;           // shaded vertices, micropolygons, and one division per grid edge
            std::map<KeyRec, int> keys;                        // the point keys of the full grid shadings at ray depth 0 (SHADING_2D_GRID): one per vertex
            std::vector<std::pair<float, float>> hitUV;        // the (u, v) of every camera hit shaded per hit (SHADING_2D, depth 0): where the rays land
            std::set<uint64_t> surfaces;                       // the stable ids that reported
            std::vector<std::pair<float, float>> vertexUV;     // every vertex's (u, v), for the constant-interpolation test
            std::map<std::pair<uint32_t, uint32_t>, std::pair<float, float>> blueRange; // per vertex (u, v): the lowest and highest Ci blue over every shading of it
            FloatImage rgba, z, aovCs, aovS;                   // the display images: colour, depth, and the extra channels of the AOV scenes
            int numChannels = 0;                               // the frame's extra channels, as seen by the grid observer
            int fallbackHits = 0, cellLayouts = 0;
            int rasterGridsCreated = 0;
            bool rendered = false;
    };

    std::mutex g_lock;
    Run *g_run = nullptr;

    uint64_t fnv(uint64_t h, const void *data, size_t n) {
        const unsigned char *p = static_cast<const unsigned char *>(data);
        for (size_t i = 0; i < n; ++i)
            h = (h ^ p[i]) * 1099511628211ull;
        return h;
    }

    uint32_t bits(float f) {
        uint32_t b;
        std::memcpy(&b, &f, sizeof(b));
        return b;
    }

    float fromBits(uint32_t b) {
        float f;
        std::memcpy(&f, &b, sizeof(f));
        return f;
    }

    void observe(const CGridShadeReport &r) {
        std::lock_guard<std::mutex> guard(g_lock);
        if (g_run == nullptr)
            return;
        GridKey key;
        std::memset(&key, 0, sizeof(key));
        key.id = r.surface->stableId;
        key.range[0] = bits(r.umin);
        key.range[1] = bits(r.umax);
        key.range[2] = bits(r.vmin);
        key.range[3] = bits(r.vmax);
        key.udiv = r.udiv;
        key.vdiv = r.vdiv;
        key.time = bits(r.time);
        const int n = (r.udiv + 1) * (r.vdiv + 1);
        uint64_t h = 1469598103934665603ull;
        h = fnv(h, r.varying[VARIABLE_CI], n * 3 * sizeof(float));
        h = fnv(h, r.varying[VARIABLE_OI], n * 3 * sizeof(float));
        auto &slot = g_run->grids[key];
        slot.first = h;
        slot.second++;
        g_run->numChannels = CRenderer::numExtraChannels;
        std::vector<uint64_t> &chan = g_run->channels[key];
        chan.clear();
        for (int c = 0; c < CRenderer::numExtraChannels; ++c) { // the frame's extra channels: sampleOrder holds (variable entry, samples) pairs
            uint64_t ch = 1469598103934665603ull;
            ch = fnv(ch, r.varying[CRenderer::sampleOrder[2 * c]], (size_t)n * CRenderer::sampleOrder[2 * c + 1] * sizeof(float));
            chan.push_back(ch);
        }
        g_run->vertices += n;
        g_run->quads += (long)r.udiv * r.vdiv;
        g_run->slack += r.udiv + r.vdiv;
        g_run->surfaces.insert(key.id);
        for (int j = 0; j <= r.vdiv; ++j)
            for (int i = 0; i <= r.udiv; ++i) {
                const int n0 = j * (r.udiv + 1) + i;
                g_run->vertexUV.push_back({r.varying[VARIABLE_U][n0], r.varying[VARIABLE_V][n0]});
                const float blue = r.varying[VARIABLE_CI][3 * n0 + 2];
                auto it = g_run->blueRange.emplace(std::make_pair(bits(r.varying[VARIABLE_U][n0]), bits(r.varying[VARIABLE_V][n0])), std::make_pair(blue, blue));
                if (!it.second) {
                    it.first->second.first = std::min(it.first->second.first, blue);
                    it.first->second.second = std::max(it.first->second.second, blue);
                }
            }
    }

    // Shading's point-key observer: every shaded grid's vertices with their keys. Per-hit shading (SHADING_2D) is not a grid and is left out; a
    // shadow or transmission hit and a ray of depth above 0 are secondary
    void observeKeys(const CPointKeyReport &r) {
        if ((r.dim != SHADING_2D_GRID && r.dim != SHADING_2D) || r.displaceOnly || r.inShadow || r.rayDepth != 0 || r.illuminationHook)
            return;
        std::lock_guard<std::mutex> guard(g_lock);
        if (g_run == nullptr)
            return;
        if (r.dim == SHADING_2D) { // a camera hit shaded on its own: its parameters say where the ray landed
            for (int i = 0; i < r.numVertices; ++i)
                g_run->hitUV.push_back({r.u[i], r.v[i]});
            return;
        }
        for (int i = 0; i < r.numVertices; ++i) {
            KeyRec k;
            std::memset(&k, 0, sizeof(k));
            k.id = r.surface->stableId;
            k.u = bits(r.u[i]);
            k.v = bits(r.v[i]);
            k.full = r.keys[i].full;
            k.path = r.keys[i].path;
            k.pixelSampleIndex = r.keys[i].pixelSampleIndex;
            g_run->keys[k]++;
        }
    }

    // ---- the scene and the session -----------------------------------------------------------------------------------------------

    struct SOptions {
            int threads = 1;
            const char *hider = nullptr;      // when set, the scene's `Hider "reyes"` statement is rewritten to this hider
            const char *camerahits = nullptr; // when set, the scene's Option line is rewritten to this value ("hits" or "cells"), or added for a scene with none
            const char *searchDir = nullptr;
            const char *preWorld = nullptr; // text inserted before WorldBegin (options, depth of field, shading rate: the later one wins)
            const char *inWorld = nullptr;  // text inserted after WorldBegin (attributes)
    };

    std::string slurp(const std::string &path) {
        std::ifstream f(path);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    // The scene text with the camerahits value forced (a copy in the working directory)
    std::string prepareScene(const std::string &scene, const SOptions &o) {
        std::string text = slurp(g_sceneDir + "/" + scene + ".rib");
        if (text.empty()) {
            fprintf(stderr, "  scene not found: %s/%s.rib\n", g_sceneDir.c_str(), scene.c_str());
            return "";
        }
        if (o.camerahits != nullptr) {
            const std::string line = std::string("Option \"shadingrate\" \"string camerahits\" [\"") + o.camerahits + "\"]\n";
            size_t at = text.find("Option \"shadingrate\"");
            if (at != std::string::npos) {
                const size_t end = text.find('\n', at);
                text.replace(at, end - at + 1, line);
            }
            else {
                const size_t v = text.find("version ");
                const size_t nl = v == std::string::npos ? 0 : text.find('\n', v) + 1;
                text.insert(nl, line);
            }
        }
        if (o.hider != nullptr) {
            const size_t at = text.find("Hider \"reyes\"");
            if (at != std::string::npos)
                text.replace(at, 13, std::string("Hider \"") + o.hider + "\"");
        }
        const size_t wb = text.find("WorldBegin\n");
        if (wb != std::string::npos) {
            if (o.inWorld != nullptr)
                text.insert(wb + 11, std::string(o.inWorld) + "\n");
            if (o.preWorld != nullptr)
                text.insert(wb, std::string(o.preWorld) + "\n");
        }
        // the archives a procedural scene reads sit in the scene directory's archives/
        mkdir("archives", 0755);
        const std::string arch = slurp(g_sceneDir + "/archives/cell-procedural-quad.rib");
        if (!arch.empty())
            std::ofstream("archives/cell-procedural-quad.rib") << arch;
        const std::string copy = scene + ".run.rib";
        std::ofstream(copy) << text;
        return copy;
    }

    void zero(Run &r) {
        r = Run();
    }

    bool render(const std::string &scene, const SOptions &o, Run &out) {
        zero(out);
        const std::string rib = prepareScene(scene, o);
        if (rib.empty())
            return false;
        remove((scene + ".tif").c_str());
        remove((scene + "-z.tif").c_str());
        remove((scene + "-cs.tif").c_str());
        remove((scene + "-s.tif").c_str());

        const int created0 = stats.numRasterGridsCreated;
        const int fb0 = stats.numCellFallbackHits.load(), lay0 = stats.numCellLayouts.load();
        {
            std::lock_guard<std::mutex> guard(g_lock);
            g_run = &out;
        }
        setGridShadeObserver(observe);
        CShadingContext::pointKeyObserver = &observeKeys;

        RiBegin(RI_NULL);
        int threads = o.threads;
        RiOption(RI_LIMITS, RI_NUMTHREADS, &threads, RI_NULL);
        const std::string dirs = std::string("&:.:") + g_sceneDir;
        const char *path = dirs.c_str();
        RiOption(RI_SEARCHPATH, RI_PROCEDURAL, &path, RI_NULL);
        RiOption(RI_SEARCHPATH, RI_ARCHIVE, &path, RI_NULL);
        RiReadArchive(const_cast<RtString>(rib.c_str()), nullptr, RI_NULL);
        RiEnd();

        setGridShadeObserver(nullptr);
        CShadingContext::pointKeyObserver = nullptr;
        {
            std::lock_guard<std::mutex> guard(g_lock);
            g_run = nullptr;
        }
        out.rasterGridsCreated = stats.numRasterGridsCreated - created0;
        out.fallbackHits = stats.numCellFallbackHits.load() - fb0;
        out.cellLayouts = stats.numCellLayouts.load() - lay0;
        out.rendered = readFloatTiff((scene + ".tif").c_str(), out.rgba);
        struct stat st;
        if (stat((scene + "-z.tif").c_str(), &st) == 0)
            readFloatTiff((scene + "-z.tif").c_str(), out.z);
        if (stat((scene + "-cs.tif").c_str(), &st) == 0)
            readFloatTiff((scene + "-cs.tif").c_str(), out.aovCs);
        if (stat((scene + "-s.tif").c_str(), &st) == 0)
            readFloatTiff((scene + "-s.tif").c_str(), out.aovS);
        return out.rendered;
    }

    // ---- comparisons --------------------------------------------------------------------------------------------------------------

    struct SetDiff {
            int onlyA = 0, onlyB = 0, hashDiffers = 0, common = 0;
            std::vector<int> channelDiffers; // per extra channel: the common grids whose vertex values of that channel differ
    };

    SetDiff compareSets(const Run &a, const Run &b) {
        SetDiff d;
        for (const auto &g : a.grids) {
            auto it = b.grids.find(g.first);
            if (it == b.grids.end())
                ++d.onlyA;
            else {
                ++d.common;
                if (it->second.first != g.second.first)
                    ++d.hashDiffers;
                const std::vector<uint64_t> &ca = a.channels.at(g.first), &cb = b.channels.at(g.first);
                if (d.channelDiffers.size() < ca.size())
                    d.channelDiffers.resize(ca.size(), 0);
                for (size_t c = 0; c < ca.size(); ++c)
                    if (c >= cb.size() || ca[c] != cb[c])
                        ++d.channelDiffers[c];
            }
        }
        for (const auto &g : b.grids)
            if (a.grids.find(g.first) == a.grids.end())
                ++d.onlyB;
        return d;
    }

    // The number of vertices whose point key (with its surface and parameters) is in one run and not in the other, counted both ways
    int differingKeys(const Run &a, const Run &b) {
        int n = 0;
        for (const auto &k : a.keys) {
            auto it = b.keys.find(k.first);
            n += (it == b.keys.end()) ? k.second : std::abs(k.second - it->second);
        }
        for (const auto &k : b.keys)
            if (a.keys.find(k.first) == a.keys.end())
                n += k.second;
        return n;
    }

    bool frameFull(const Run &r) {
        if (r.rgba.channels < 4 || r.rgba.data.empty())
            return false;
        for (size_t i = 0; i < (size_t)r.rgba.width * r.rgba.height; ++i)
            if (!(r.rgba.data[i * r.rgba.channels + 3] > 0.999f))
                return false;
        return true;
    }

    bool sameImage(const FloatImage &a, const FloatImage &b) {
        return a.width == b.width && a.height == b.height && a.channels == b.channels && a.data.size() == b.data.size() &&
               std::memcmp(a.data.data(), b.data.data(), a.data.size() * sizeof(float)) == 0;
    }

    // ---- the modes ----------------------------------------------------------------------------------------------------------------

    int modeSet(const std::string &kind) {
        SOptions o;
        Run reyes, cells;
        const std::string base = "cell-set-" + kind;
        CHECK(render(base + "-reyes", o, reyes), "the reyes scene renders");
        CHECK(render(base + "-raytrace", o, cells), "the raytrace scene renders");
        SetDiff d = compareSets(reyes, cells);
        printf("  %s: reyes %zu grids, raytrace cells %zu grids; only in reyes %d, only in raytrace %d, common %d, differing vertex outputs %d\n", kind.c_str(), reyes.grids.size(),
               cells.grids.size(), d.onlyA, d.onlyB, d.common, d.hashDiffers);

        // REYES dices conservatively: a grid whose box meets the frustum is shaded even when no camera ray lands on its surface, while the raytrace
        // hider shades the grids its rays land on. The set to equal is REYES's set of grids with a visible sample (tasks.md T051; maintainer, checkpoint 2).
        // A reyes-only grid is excused only when no camera hit of the same scene, shaded per hit (`camerahits` "hits"), has its (u, v) inside the grid's
        // range; its vertices' keys leave the key comparison with it. Every grid with a camera hit must match exactly, and a raytrace-only grid is
        // never excused.
        Run hits;
        SOptions perHit;
        perHit.camerahits = "hits";
        CHECK(render(base + "-raytrace", perHit, hits), "the raytrace scene renders per hit");
        std::vector<GridKey> excused;
        for (const auto &g : reyes.grids) {
            if (cells.grids.find(g.first) != cells.grids.end())
                continue;
            const float u0 = fromBits(g.first.range[0]), u1 = fromBits(g.first.range[1]), v0 = fromBits(g.first.range[2]), v1 = fromBits(g.first.range[3]);
            bool visible = false;
            for (const auto &uv : hits.hitUV)
                visible = visible || (uv.first >= u0 && uv.first <= u1 && uv.second >= v0 && uv.second <= v1);
            if (!visible)
                excused.push_back(g.first);
        }
        d.onlyA -= (int)excused.size();
        for (const GridKey &g : excused) {
            const float u0 = fromBits(g.range[0]), u1 = fromBits(g.range[1]), v0 = fromBits(g.range[2]), v1 = fromBits(g.range[3]);
            // the grid's own vertices, with the REYES parameter expression: a vertex shared with a neighbouring grid that has a camera hit counts once for
            // each of them in the multiset, so only the excused grid's own count is taken out
            int removed = 0;
            for (int j = 0; j <= g.vdiv; ++j)
                for (int i = 0; i <= g.udiv; ++i) {
                    const uint32_t ub = bits(gridParam(u0, u1, g.udiv, i)), vb = bits(gridParam(v0, v1, g.vdiv, j));
                    for (auto it = reyes.keys.begin(); it != reyes.keys.end(); ++it)
                        if (it->first.id == g.id && it->first.u == ub && it->first.v == vb) {
                            if (--it->second == 0)
                                reyes.keys.erase(it);
                            ++removed;
                            break;
                        }
                }
            printf("  %s: excused reyes-only grid (no camera hit inside): surface %llu u [%g %g] v [%g %g] %d x %d, %d point keys left out of the comparison\n", kind.c_str(),
                   (unsigned long long)g.id, u0, u1, v0, v1, g.udiv, g.vdiv, removed);
        }
        printf("  %s: %zu reyes-only grids excused; %zu camera hits recorded per hit\n", kind.c_str(), excused.size(), hits.hitUV.size());
        {
            int notFull = 0;
            for (size_t i = 0; reyes.rgba.channels >= 4 && i < (size_t)reyes.rgba.width * reyes.rgba.height; ++i)
                notFull += reyes.rgba.data[i * reyes.rgba.channels + 3] > 0.999f ? 0 : 1;
            printf("  %s: %d pixels of the reyes frame are not opaque\n", kind.c_str(), notFull);
            int shown = 0;
            for (const auto &g : reyes.grids)
                if (cells.grids.find(g.first) == cells.grids.end() && shown++ < 4)
                    printf("    only in reyes: surface %llu u [%g %g] v [%g %g] %d x %d\n", (unsigned long long)g.first.id, fromBits(g.first.range[0]), fromBits(g.first.range[1]),
                           fromBits(g.first.range[2]), fromBits(g.first.range[3]), g.first.udiv, g.first.vdiv);
            shown = 0;
            for (const auto &g : cells.grids)
                if (reyes.grids.find(g.first) == reyes.grids.end() && shown++ < 4)
                    printf("    only in raytrace: surface %llu u [%g %g] v [%g %g] %d x %d\n", (unsigned long long)g.first.id, fromBits(g.first.range[0]), fromBits(g.first.range[1]),
                           fromBits(g.first.range[2]), fromBits(g.first.range[3]), g.first.udiv, g.first.vdiv);
        }
        CHECK(frameFull(reyes), "the frame is full: every pixel of the reyes image has alpha 1 (no silhouette, no gap)");
        CHECK(!reyes.grids.empty(), "reyes shaded grids");
        CHECK(!cells.grids.empty(), "the raytrace hider shaded grids for its camera hits (Option cells)");
        CHECK(d.onlyA == 0 && d.onlyB == 0, "the raytrace cell set equals REYES's set of shaded grids");
        CHECK(d.hashDiffers == 0, "the vertex outputs of every common grid are bit-identical");
        const int keyDiff = differingKeys(reyes, cells);
        printf("  %s: %zu point keys on reyes, %zu on raytrace cells, %d differing\n", kind.c_str(), reyes.keys.size(), cells.keys.size(), keyDiff);
        CHECK(!reyes.keys.empty(), "Shading's point-key observer reported the reyes grids' vertices");
        CHECK(!cells.keys.empty(), "Shading's point-key observer reported the raytrace cell grids' vertices");
        CHECK(keyDiff == 0, "zero differing point keys (surface, parameters and sample key of every grid vertex), SC-002");
        int twice = 0;
        for (const auto &g : cells.grids)
            twice += g.second.second > 1 ? 1 : 0;
        CHECK(twice == 0, "each grid is shaded once");
        return 0;
    }

    // CellMap_LayoutEqualsReyes: the grids the raytrace hider shades for its camera hits are the grids REYES dices, leaf by leaf (range and divisions),
    // under the dicing controls that change a layout: a ShadingRate off the dyadic rates, binary dicing, minimum splits and depth of field
    int modeLayout() {
        struct Variant {
                const char *name, *scene;
                SOptions opts;
        };
        std::vector<Variant> variants;
        auto add = [&](const char *name, const char *scene, const char *pre, const char *in) {
            Variant v;
            v.name = name;
            v.scene = scene;
            v.opts.preWorld = pre;
            v.opts.inWorld = in;
            variants.push_back(v);
        };
        for (const char *scene : {"cell-set-quad", "cell-set-sphere", "cell-set-nurbs"}) {
            add("plain", scene, nullptr, nullptr);
            add("shadingrate 0.37", scene, "ShadingRate 0.37", nullptr);
            add("shadingrate 3", scene, "ShadingRate 3", nullptr);
            add("binary dicing", scene, nullptr, "  Attribute \"dice\" \"int binary\" [1]");
            add("minsplits 3", scene, nullptr, "  Attribute \"dice\" \"int minsplits\" [3]");
        }
        add("depth of field", "cell-set-quad", "DepthOfField 4 0.3 10\n", "  GeometricApproximation \"focusfactor\" 0.5");
        for (Variant &v : variants) {
            Run reyes, cells;
            const bool ok = render(std::string(v.scene) + "-reyes", v.opts, reyes) && render(std::string(v.scene) + "-raytrace", v.opts, cells);
            const std::string tag = std::string(v.scene) + ", " + v.name;
            CHECK(ok, (tag + ": both render").c_str());
            if (!ok)
                continue;
            // the leaves only: the keys without the vertex outputs
            std::set<GridKey> a, b;
            for (const auto &g : reyes.grids)
                a.insert(g.first);
            for (const auto &g : cells.grids)
                b.insert(g.first);
            printf("  %-34s reyes %4zu grids, raytrace cells %4zu grids\n", tag.c_str(), a.size(), b.size());
            CHECK(!a.empty() && !b.empty(), (tag + ": both shade grids").c_str());
            CHECK(a == b, (tag + ": the same leaves (surface, range and divisions)").c_str());
        }
        return 0;
    }

    // CellShade_AovChannels (checkpoint 2, the AOV gap): a cell-shaded scene whose frame has extra channels, a constant colour channel (varying color Cs)
    // and a varying float (s). Per channel: the vertex values of every grid are bit-identical to REYES's (the channel is shaded as it is on the rasterizing
    // hider), and what the cell hit writes back reaches the channel's display: the constant colour channel of the cell image equals the one of the
    // per-hit image byte for byte (a lerp of equal corner values is that value), and the varying channel is written (nonzero where the per-hit one is)
    int modeAov() {
        SOptions o, perHit;
        perHit.camerahits = "hits";
        Run reyes, cells, hits;
        CHECK(render("cell-aov-reyes", o, reyes), "the reyes scene renders");
        CHECK(render("cell-aov-raytrace", o, cells), "the raytrace scene renders with cells");
        CHECK(render("cell-aov-raytrace", perHit, hits), "and per hit");
        const SetDiff d = compareSets(reyes, cells);
        printf("  aov: %d extra channels; reyes %zu grids, cells %zu grids; only in reyes %d, only in raytrace %d; differing vertex outputs %d\n", cells.numChannels, reyes.grids.size(),
               cells.grids.size(), d.onlyA, d.onlyB, d.hashDiffers);
        CHECK(cells.numChannels == 2 && reyes.numChannels == 2, "the frame has the two extra channels the scene's displays ask for");
        CHECK(!cells.grids.empty(), "the raytrace hider shaded grids for its camera hits");
        CHECK(d.onlyA == 0 && d.onlyB == 0 && d.hashDiffers == 0, "the same grids with bit-identical Ci and Oi");
        for (int c = 0; c < 2; ++c) {
            const int differing = c < (int)d.channelDiffers.size() ? d.channelDiffers[c] : -1;
            printf("  aov: channel %d: %d of %d common grids differ from REYES's\n", c, differing, d.common);
            CHECK(differing == 0, (std::string("the vertex values of extra channel ") + std::to_string(c) + " are bit-identical to REYES's on every grid").c_str());
        }

        // the write-back: Cs is constant over the surface
        size_t nonzeroHits = 0, differingCs = 0;
        const size_t n = (size_t)hits.aovCs.width * hits.aovCs.height * hits.aovCs.channels;
        for (size_t i = 0; i < n && hits.aovCs.data.size() == cells.aovCs.data.size(); ++i) {
            nonzeroHits += hits.aovCs.data[i] != 0.0f ? 1 : 0;
            differingCs += bits(hits.aovCs.data[i]) != bits(cells.aovCs.data[i]) ? 1 : 0;
        }
        printf("  aov: constant colour channel, per-hit image %zu nonzero values of %zu, %zu differ in the cell image\n", nonzeroHits, n, differingCs);
        CHECK(n > 0 && hits.aovCs.data.size() == cells.aovCs.data.size(), "both runs wrote the constant colour channel's image");
        CHECK(nonzeroHits > 0, "the per-hit image of the constant colour channel is not empty");
        CHECK(differingCs == 0, "the cell image of the constant colour channel equals the per-hit image byte for byte");

        size_t nonzeroS = 0, nonzeroSHits = 0;
        double worst = 0;
        const size_t m = (size_t)hits.aovS.width * hits.aovS.height * hits.aovS.channels;
        for (size_t i = 0; i < m && hits.aovS.data.size() == cells.aovS.data.size(); ++i) {
            nonzeroS += cells.aovS.data[i] != 0.0f ? 1 : 0;
            nonzeroSHits += hits.aovS.data[i] != 0.0f ? 1 : 0;
            worst = std::max(worst, (double)std::fabs(cells.aovS.data[i] - hits.aovS.data[i]));
        }
        printf("  aov: varying channel s, %zu nonzero values per hit, %zu with cells; largest difference %g (interpolation rounding: not asserted)\n", nonzeroSHits, nonzeroS, worst);
        CHECK(m > 0 && nonzeroSHits > 0, "the per-hit image of the varying channel is not empty");
        CHECK(nonzeroS == nonzeroSHits, "the varying channel is written where the per-hit image has it");
        return 0;
    }

    // ---- Phase 3: the footprint (FR-015, FR-020, FR-021) ---------------------------------------------------------------------------------

    // The seam: the scales the fallback applied, per fallback shade call (CCellShader's test observer, null in production)
    std::mutex g_scaleLock;
    std::vector<std::pair<float, int>> g_scales;

    void observeScale(float scale, int numHits) {
        std::lock_guard<std::mutex> guard(g_scaleLock);
        g_scales.push_back({scale, numHits});
    }

    // One frame of the DSO object (a fallback kind: every camera hit on it is shaded per hit) under an orthographic camera with cells, at the given
    // ShadingRate. Its width is not read (its derivatives are uninitialised: GitHub #234), only the scale the fallback applies. Returns the calls' scales.
    std::vector<std::pair<float, int>> renderDsoScales(float rate) {
        {
            std::lock_guard<std::mutex> guard(g_scaleLock);
            g_scales.clear();
        }
        setCellFallbackScaleObserver(observeScale);
        const std::string file = std::string("cell-foot-dlo") + (rate > 1 ? "-r4" : "-r1") + ".tif";
        RiBegin(RI_NULL);
        int one = 1;
        RiOption(RI_LIMITS, RI_NUMTHREADS, &one, RI_NULL);
        RtString mode = const_cast<RtString>("cells");
        RiOption(RI_SHADINGRATE_OPTION, (RtToken) "string camerahits", &mode, RI_NULL);
        RiHider("raytrace", RI_NULL);
        RiFormat(48, 36, 1);
        RiPixelSamples(1, 1);
        RiPixelFilter(RiBoxFilter, 1.0f, 1.0f);
        RiDisplay(const_cast<RtToken>(file.c_str()), "file", "rgba", RI_NULL);
        RiProjection(RI_ORTHOGRAPHIC, RI_NULL);
        RiScreenWindow(-3.0f, 3.0f, -2.25f, 2.25f);
        RiWorldBegin();
        RiShadingRate(rate);
        RiSurface("cell_width_surface", RI_NULL);
        RiAttributeBegin();
        RiTranslate(0.0f, 0.0f, 6.0f);
        RtToken tokens[1] = {(RtToken) "file"};
        RtString path = const_cast<RtString>(g_pluginDlo.c_str());
        RtPointer params[1] = {(RtPointer)&path};
        RiGeometryV(const_cast<RtToken>("dlo"), 1, tokens, params);
        RiAttributeEnd();
        RiWorldEnd();
        RiEnd();
        setCellFallbackScaleObserver(nullptr);
        std::lock_guard<std::mutex> guard(g_scaleLock);
        return g_scales;
    }

    // One frame of a quad larger than the frame under a wide lens (perspective, depth of field), raytraced with the given camera-hit shading, at the given
    // ShadingRate, with a fixed number of minimum splits so that the grids do not depend on the rate; the shader is cell_width_surface (Ci = (du, dv, 0)).
    // The lens rays of the border pixels land beyond the grids the frustum keeps: those hits are shaded per hit (the fallback). Returns the rgba image and the
    // number of fallback hits the frame counted.
    bool renderDof(float rate, bool cells, FloatImage &image, int &fallbackHits) {
        const std::string file = std::string("cell-foot-dof") + (cells ? "-cells" : "-hits") + (rate > 1 ? "-r4" : "-r1") + ".tif";
        remove(file.c_str());
        const int fb0 = stats.numCellFallbackHits.load();
        RiBegin(RI_NULL);
        int one = 1;
        RiOption(RI_LIMITS, RI_NUMTHREADS, &one, RI_NULL);
        RtString mode = const_cast<RtString>(cells ? "cells" : "hits");
        RiOption(RI_SHADINGRATE_OPTION, (RtToken) "string camerahits", &mode, RI_NULL);
        RiHider("raytrace", RI_NULL);
        RiFormat(48, 36, 1);
        RiPixelSamples(1, 1);
        RiPixelFilter(RiBoxFilter, 1.0f, 1.0f); // the scenes' filter: a pixel is its own sample (the default filter mixes neighbours)
        RiQuantize("rgba", 0, 0, 0, 0);
        RiDisplay(const_cast<RtToken>(file.c_str()), "file", "rgba", RI_NULL);
        float fov = 40.0f;
        RiProjection(RI_PERSPECTIVE, "fov", &fov, RI_NULL);
        RiDepthOfField(0.1f, 1.0f, 5.0f);
        RiWorldBegin();
        RiShadingRate(rate);
        RiSurface("cell_width_surface", RI_NULL);
        RiAttributeBegin();
        int minsplits = 4;
        RiAttribute("dice", (RtToken) "int minsplits", &minsplits, RI_NULL);
        float P[12] = {-14.0f, -12.0f, 10.0f, 14.0f, -12.0f, 10.0f, 14.0f, 12.0f, 10.0f, -14.0f, 12.0f, 10.0f};
        RiPolygon(4, RI_P, P, RI_NULL);
        RiAttributeEnd();
        RiWorldEnd();
        RiEnd();
        fallbackHits = stats.numCellFallbackHits.load() - fb0;
        return readFloatTiff(file.c_str(), image);
    }

    // The mean of channel `c` over the pixels the object covers (alpha above 0.5)
    double coveredMean(const FloatImage &im, int c, size_t *count = nullptr) {
        double sum = 0;
        size_t n = 0;
        for (size_t i = 0; im.channels >= 4 && i < (size_t)im.width * im.height; ++i)
            if (im.data[i * im.channels + 3] > 0.5f) {
                sum += im.data[i * im.channels + c];
                ++n;
            }
        if (count != nullptr)
            *count = n;
        return n ? sum / n : 0.0;
    }

    // CellFoot_Width (FR-020): a camera hit's filter width is sqrt(ShadingRate) pixels on every path.
    //   cells      an orthographic frame-filling quad: the grids' vertex widths equal REYES's bit for bit and the cell image within 1e-8 at ShadingRate 1 and 4, and the width at 4 is twice the
    //              width at 1 (the ratio tolerance 1e-3 only covers the C_EPSILON the footprint adds)
    //   fallback   recorded only (open question, validation.md 13.2): a quad under a wide lens, whose border hits fall back to per-hit shading
    int modeFootWidth() {
        FloatImage reyes[2], cells[2];
        for (int k = 0; k < 2; ++k) {
            const int rate = k == 0 ? 1 : 4;
            Run a, b;
            const std::string r = std::string("cell-foot-width-reyes-r") + std::to_string(rate), t = std::string("cell-foot-width-raytrace-r") + std::to_string(rate);
            CHECK(render(r, SOptions(), a) && render(t, SOptions(), b), "the scenes render");
            reyes[k] = a.rgba;
            cells[k] = b.rgba;
            const size_t centre = ((size_t)a.rgba.height / 2 * a.rgba.width + a.rgba.width / 2) * a.rgba.channels;
            printf("  width at ShadingRate %d: reyes (du, dv) = (%g, %g), raytrace cells (%g, %g)\n", rate, a.rgba.data.empty() ? 0 : a.rgba.data[centre],
                   a.rgba.data.empty() ? 0 : a.rgba.data[centre + 1], b.rgba.data.empty() ? 0 : b.rgba.data[centre], b.rgba.data.empty() ? 0 : b.rgba.data[centre + 1]);
            CHECK(!a.rgba.data.empty() && a.rgba.data[centre] > 0.0f, "REYES reports a nonzero width");
            {
                size_t differing = 0, first = SIZE_MAX;
                double worst = 0;
                for (size_t i = 0; i < a.rgba.data.size() && a.rgba.data.size() == b.rgba.data.size(); ++i)
                    if (bits(a.rgba.data[i]) != bits(b.rgba.data[i])) {
                        ++differing;
                        first = std::min(first, i);
                        worst = std::max(worst, (double)std::fabs(a.rgba.data[i] - b.rgba.data[i]));
                    }
                printf("  width at ShadingRate %d: %zu values differ between the images (first at %lld, largest difference %g)\n", rate, differing, first == SIZE_MAX ? -1LL : (long long)first, worst);
            }
            // the grids' vertex values (Ci = (du, dv, 0)) are bit-identical to REYES's; the two images differ only by the float rounding of rasterizing
            // against interpolating the same vertex values (about one ulp: the bound below is 1e-8, the largest measured difference is 3.7e-9)
            const SetDiff d = compareSets(a, b);
            CHECK(d.onlyA == 0 && d.onlyB == 0 && d.hashDiffers == 0 && d.common > 0, (std::string("the same grids with bit-identical vertex widths at ShadingRate ") + std::to_string(rate)).c_str());
            double worstDiff = 0;
            for (size_t i = 0; i < a.rgba.data.size() && a.rgba.data.size() == b.rgba.data.size(); ++i)
                worstDiff = std::max(worstDiff, (double)std::fabs(a.rgba.data[i] - b.rgba.data[i]));
            CHECK(!a.rgba.data.empty() && a.rgba.data.size() == b.rgba.data.size() && worstDiff <= 1e-8, (std::string("the cell image equals REYES's within 1e-8 at ShadingRate ") + std::to_string(rate)).c_str());
        }
        if (!reyes[0].data.empty() && !reyes[1].data.empty() && !cells[0].data.empty() && !cells[1].data.empty()) {
            const size_t centre = ((size_t)reyes[0].height / 2 * reyes[0].width + reyes[0].width / 2) * reyes[0].channels;
            CHECK(std::fabs(reyes[1].data[centre] / reyes[0].data[centre] - 2.0) < 1e-3, "REYES's width at ShadingRate 4 is twice its width at 1");
            CHECK(std::fabs(cells[1].data[centre] / cells[0].data[centre] - 2.0) < 1e-3, "the cell width at ShadingRate 4 is twice the one at 1");
        }

        // the fallback: the lens rays of the border pixels land beyond the grids the frustum keeps and are shaded per hit. A pixel is a fallback pixel when the cell
        // image and the per-hit image agree on it bit for bit at ShadingRate 1 (a cell pixel is an interpolation of grid vertices and differs by rounding). On those
        // pixels the width at ShadingRate 4 must be twice the width at 1: the per-hit ray differential is scaled by sqrt(ShadingRate). The tolerance 1e-3 only
        // covers the C_EPSILON the footprint adds; an unscaled differential is a ratio of 1.
        FloatImage c1, c4, h1, h4;
        int f1 = 0, f4 = 0, fh = 0;
        const bool dof = renderDof(1.0f, true, c1, f1) && renderDof(4.0f, true, c4, f4) && renderDof(1.0f, false, h1, fh) && renderDof(4.0f, false, h4, fh);
        CHECK(dof, "the depth-of-field frames render");
        {
            size_t within1e9 = 0, within1e7 = 0, within1e5 = 0, covered = 0;
            for (size_t i = 0; dof && i < (size_t)c1.width * c1.height && c1.data.size() == h1.data.size(); ++i) {
                const size_t k = i * c1.channels;
                if (c1.data[k + 3] <= 0.5f)
                    continue;
                ++covered;
                const double dd = std::fabs((double)c1.data[k] - h1.data[k]);
                within1e9 += dd < 1e-9 ? 1 : 0;
                within1e7 += dd < 1e-7 ? 1 : 0;
                within1e5 += dd < 1e-5 ? 1 : 0;
            }
            printf("  depth of field at ShadingRate 1: of %zu covered pixels the cell and per-hit widths agree within 1e-9 on %zu, 1e-7 on %zu, 1e-5 on %zu\n", covered, within1e9, within1e7, within1e5);
        }
        size_t fallbackPixels = 0, scaled = 0, identical = 0;
        double worstRatio = 0;
        for (size_t i = 0; dof && i < (size_t)c1.width * c1.height && c1.data.size() == h1.data.size() && c4.data.size() == c1.data.size(); ++i) {
            const size_t k = i * c1.channels;
            identical += bits(c1.data[k]) == bits(h1.data[k]) ? 1 : 0;
            if (c1.data[k + 3] > 0.5f && bits(c1.data[k]) == bits(h1.data[k]) && c1.data[k] > 0.0f) {
                ++fallbackPixels;
                const double ratio = (double)c4.data[k] / c1.data[k];
                worstRatio = std::max(worstRatio, std::fabs(ratio - 2.0));
                scaled += std::fabs(ratio - 2.0) < 1e-3 ? 1 : 0;
            }
        }
        printf("  depth of field, cells: %d fallback hits at ShadingRate 1, %d at 4; %zu fallback pixels (cell image equals the per-hit image at rate 1; %zu pixels of any alpha are bit-identical), %zu of them have a width ratio of 2 (+-1e-3) at rate 4, largest deviation %g\n", f1, f4,
               fallbackPixels, identical, scaled, worstRatio);
        // The fallback footprint (FR-020), through the seam: every per-hit fallback shade call of a camera hit scales the rays' differentials by the surface's
        // sqrt(ShadingRate). The DSO object is a fallback kind at every rate (its width is not read: GitHub #234).
        for (const float rate : {1.0f, 4.0f}) {
            const std::vector<std::pair<float, int>> scales = renderDsoScales(rate);
            int hitsShaded = 0, wrong = 0;
            for (const auto &c : scales) {
                hitsShaded += c.second;
                wrong += std::fabs(c.first - std::sqrt(rate)) > 1e-6f ? 1 : 0;
            }
            printf("  DSO object, ShadingRate %g: %zu fallback shade calls, %d hits, %d calls with a scale other than sqrt(rate) = %g (first scale %g)\n", rate, scales.size(), hitsShaded, wrong,
                   std::sqrt(rate), scales.empty() ? 0.0 : scales[0].first);
            CHECK(hitsShaded > 0, (std::string("the DSO object's camera hits are shaded per hit at ShadingRate ") + std::to_string((int)rate)).c_str());
            CHECK(wrong == 0, (std::string("every fallback call scales the ray differentials by sqrt(ShadingRate) at ShadingRate ") + std::to_string((int)rate)).c_str());
        }
        return 0;
    }

    // CellFoot_Deriv (FR-021): Du, Dv, Deriv, area and calculatenormal on a cell-shaded camera hit are the grid finite differences REYES uses: the grids and
    // their vertex values (every channel of the shader that folds them into Ci) are bit-identical to REYES's, with the same point keys
    int modeFootDeriv() {
        Run reyes, cells;
        CHECK(render("cell-foot-deriv-reyes", SOptions(), reyes), "the reyes scene renders");
        CHECK(render("cell-foot-deriv-raytrace", SOptions(), cells), "the raytrace scene renders");
        const SetDiff d = compareSets(reyes, cells);
        printf("  deriv: reyes %zu grids, cells %zu grids; only in reyes %d, only in raytrace %d, differing vertex outputs %d, differing keys %d\n", reyes.grids.size(), cells.grids.size(),
               d.onlyA, d.onlyB, d.hashDiffers, differingKeys(reyes, cells));
        CHECK(!cells.grids.empty(), "the raytrace hider shaded grids for its camera hits");
        CHECK(d.onlyA == 0 && d.onlyB == 0 && d.hashDiffers == 0, "the same grids with bit-identical Ci (Du, Dv, Deriv, area, calculatenormal)");
        CHECK(differingKeys(reyes, cells) == 0, "zero differing point keys");
        CHECK(coveredMean(reyes.rgba, 0) != 0.0 || coveredMean(reyes.rgba, 1) != 0.0 || coveredMean(reyes.rgba, 2) != 0.0, "the derivative builtins report something (not all zero)");
        return 0;
    }

    // CellFoot_SecondaryUnchanged (FR-015): the footprint of a secondary hit is its ray differential, never scaled by the hit surface's ShadingRate, and it is
    // the same with cells and with hits. A mirror (ShadingRate 1) reflects the camera rays onto a wall that reports its width; the wall's ShadingRate is 4 in
    // one scene and 1 in the other. The reflected width must not depend on it (a footprint scaled by sqrt(ShadingRate) = 2 would double it), and must be the same
    // with cells and with hits up to float noise (the reflected rays start at a grid vertex with cells and at the hit point with hits, so the distance they
    // travel differs; the largest relative difference measured is 9.4e-6; the bound is 1e-4, four orders under a scaling's 100 percent)
    int modeFootSecondary() {
        SOptions cellsOpt, hitsOpt;
        cellsOpt.camerahits = "cells";
        hitsOpt.camerahits = "hits";
        Run c4, h4, c1, h1;
        CHECK(render("cell-foot-mirror-wall4-raytrace", cellsOpt, c4) && render("cell-foot-mirror-wall4-raytrace", hitsOpt, h4), "the mirror scene (wall ShadingRate 4) renders with cells and with hits");
        CHECK(render("cell-foot-mirror-wall1-raytrace", cellsOpt, c1) && render("cell-foot-mirror-wall1-raytrace", hitsOpt, h1), "and the one with wall ShadingRate 1");
        const size_t centre = ((size_t)c4.rgba.height / 2 * c4.rgba.width + c4.rgba.width / 2) * c4.rgba.channels;
        auto at = [&](const Run &r) { return r.rgba.data.empty() ? 0.0 : (double)r.rgba.data[centre]; };
        printf("  mirror: width of the reflected wall hit at the centre: wall 4 cells %g hits %g; wall 1 cells %g hits %g\n", at(c4), at(h4), at(c1), at(h1));
        CHECK(at(c4) > 0.0 && at(h4) > 0.0 && at(c1) > 0.0 && at(h1) > 0.0, "the reflection reaches the wall and reports a width in all four runs");
        auto relative = [&](const Run &a, const Run &b) {
            if (a.rgba.data.size() != b.rgba.data.size() || a.rgba.data.empty())
                return 1.0e9;
            double worst = 0;
            for (size_t i = 0; i < a.rgba.data.size(); ++i)
                if (b.rgba.data[i] != 0.0f)
                    worst = std::max(worst, (double)std::fabs(a.rgba.data[i] - b.rgba.data[i]) / std::fabs(b.rgba.data[i]));
            return worst;
        };
        const double cellsVsHits = relative(c4, h4), wallCells = relative(c4, c1), wallHits = relative(h4, h1);
        printf("  mirror: largest relative difference: cells against hits %g; wall 4 against wall 1: cells %g, hits %g\n", cellsVsHits, wallCells, wallHits);
        CHECK(cellsVsHits <= 1e-4, "the reflected footprint is the same with cells and with hits");
        CHECK(wallCells <= 1e-4 && wallHits <= 1e-4, "the reflected footprint does not depend on the wall's ShadingRate (not scaled by sqrt(ShadingRate)), with cells and with hits");
        return 0;
    }

    // CellShade_OneHitPerPixel (investigation of validation.md 13.4, checkpoint 3): on the opaque frame-filling quad a camera sample is shaded once per pixel
    // with the scenes' box filter (one record per pixel), and more than once with a wider filter: each bucket traces the margin its filter reaches into the
    // neighbouring buckets (CRaytracer: bucket size plus 2 * the filter's reach), so a sample on a bucket border is traced and shaded by both buckets.
    int modeOneHit() {
        SOptions h;
        h.camerahits = "hits";
        Run box, wide;
        CHECK(render("cell-set-quad-raytrace", h, box), "the opaque quad renders per hit with the box filter");
        SOptions w = h;
        w.preWorld = "PixelFilter \"catmull-rom\" 3 3";
        CHECK(render("cell-set-quad-raytrace", w, wide), "and with a catmull-rom filter 3 pixels wide");
        const size_t pixels = (size_t)box.rgba.width * box.rgba.height;
        std::set<std::pair<uint32_t, uint32_t>> distinct;
        for (const auto &uv : wide.hitUV)
            distinct.insert({bits(uv.first), bits(uv.second)});
        printf("  one hit per pixel: %zu pixels; box filter: %zu camera-hit records; catmull-rom 3 x 3: %zu records, %zu distinct (u, v), %zu repeated\n", pixels, box.hitUV.size(), wide.hitUV.size(),
               distinct.size(), wide.hitUV.size() - distinct.size());
        CHECK(pixels > 0 && box.hitUV.size() == pixels, "with the box filter every pixel's sample is shaded exactly once");
        CHECK(wide.hitUV.size() > pixels && wide.hitUV.size() - distinct.size() > 0, "with a wider filter the samples on the bucket borders are shaded more than once");
        return 0;
    }

    // ---- Phase 4: motion on the raytracer, GI and crops (FR-017, FR-032, FR-040) ---------------------------------------------------------

    // CellTime_Static / CellTime_Motion (FR-017): the shading times of the cell grids. A static frame (closed shutter) shades every grid at time 0 only; a frame
    // that samples motion (an open shutter and a moving quad) shades each (grid, time) once at the strata t_k = k / 16, k = 0..16, a hit blending the two
    // strata that bound its time (data-model.md section 6; K = 16 is kCellTimeStrata)
    int modeTime(bool motion) {
        Run r;
        CHECK(render(motion ? "cell-time-motion-raytrace" : "cell-time-static-raytrace", SOptions(), r), "the scene renders");
        std::set<uint32_t> times;
        int twice = 0, offStrata = 0;
        for (const auto &g : r.grids) {
            times.insert(g.first.time);
            twice += g.second.second != 1 ? 1 : 0;
            const float t = fromBits(g.first.time);
            offStrata += (t * 16.0f != std::floor(t * 16.0f) || t < 0.0f || t > 1.0f) ? 1 : 0;
        }
        printf("  %s: %zu grid shadings at %zu distinct shading times (first %g, last %g)\n", motion ? "motion" : "static", r.grids.size(), times.size(),
               times.empty() ? 0.0 : fromBits(*times.begin()), times.empty() ? 0.0 : fromBits(*times.rbegin()));
        CHECK(!r.grids.empty(), "the raytrace hider shaded cell grids");
        CHECK(twice == 0, "each (grid, time) is shaded once");
        CHECK(offStrata == 0, "every shading time is a stratum k / 16");
        if (motion)
            CHECK(times.size() == 17, "a frame that samples motion shades all 17 strata (k = 0 to 16)");
        else
            CHECK(times.size() == 1 && fromBits(*times.begin()) == 0.0f, "a static frame shades at time 0 only");
        return 0;
    }

    // CellGi_RecordsAgree (FR-040): the irradiance cache that occlusion() writes while the camera hits are cell-shaded is REYES's, record for record (the file,
    // written in the canonical order, equal byte for byte; the frame-filling quad has no grid REYES shades and the rays do not reach)
    int modeGi() {
        Run reyes, cells;
        CHECK(render("cell-gi-reyes", SOptions(), reyes), "the reyes scene renders");
        CHECK(render("cell-gi-raytrace", SOptions(), cells), "the raytrace scene renders with cells");
        const std::string a = slurp("cell-gi-reyes.icache"), b = slurp("cell-gi-raytrace.icache");
        printf("  gi: irradiance cache of %zu bytes with reyes, %zu bytes with raytrace cells; grids %zu and %zu\n", a.size(), b.size(), reyes.grids.size(), cells.grids.size());
        CHECK(!a.empty() && !b.empty(), "both runs wrote an irradiance cache");
        CHECK(!cells.grids.empty(), "the raytrace hider shaded cell grids");
        CHECK(a == b, "the raytrace cache file equals REYES's byte for byte");
        return 0;
    }

    // CellCrop_Equals (FR-032): a CropWindow render equals the same pixels of the full render, where the cells are the same
    int modeCrop() {
        Run full, window;
        CHECK(render("cell-crop-full-raytrace", SOptions(), full), "the full frame renders");
        CHECK(render("cell-crop-window-raytrace", SOptions(), window), "the crop window renders");
        // This renderer writes the crop window into a frame of the full size (the pixels outside the window are not rendered): compare the window's pixels,
        // [16, 48) x [12, 36) of the 64 x 48 frame (CropWindow 0.25 0.75 0.25 0.75), at the same coordinates
        const int x0 = 16, x1 = 48, y0 = 12, y1 = 36;
        size_t differing = 0, pixels = 0;
        const bool sameSize = window.rgba.width == full.rgba.width && window.rgba.height == full.rgba.height && window.rgba.channels == full.rgba.channels && !full.rgba.data.empty();
        for (int y = y0; sameSize && y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                ++pixels;
                for (int c = 0; c < window.rgba.channels; ++c) {
                    const size_t i = ((size_t)y * window.rgba.width + x) * window.rgba.channels + c;
                    differing += bits(window.rgba.data[i]) != bits(full.rgba.data[i]) ? 1 : 0;
                }
            }
        printf("  crop: the window render is %d x %d, the full render %d x %d; %zu of %zu window pixels' values differ; grids shaded: full %zu, window %zu\n", window.rgba.width, window.rgba.height,
               full.rgba.width, full.rgba.height, differing, pixels * (size_t)full.rgba.channels, full.grids.size(), window.grids.size());
        CHECK(sameSize && full.rgba.width == 64 && full.rgba.height == 48, "both renders are 64 x 48 frames");
        CHECK(pixels > 0 && differing == 0, "the crop window's pixels equal the same pixels of the full render");
        return 0;
    }

    // ---- Phase 5: REYES over the shutter ---------------------------------------------------------------------------------------------

    // the shading times of one surface (by stable id) in a run, as a sorted list of the float bit patterns
    std::map<uint64_t, std::set<uint32_t>> timesBySurface(const Run &r) {
        std::map<uint64_t, std::set<uint32_t>> out;
        for (const auto &g : r.grids)
            out[g.first.id].insert(g.first.time);
        return out;
    }

    bool isStrata(const std::set<uint32_t> &times) {
        if (times.size() != 17)
            return false;
        int k = 0;
        for (uint32_t t : times)
            if (fromBits(t) != (float)(k++) / 16.0f)
                return false;
        return true;
    }

    bool onlyZero(const std::set<uint32_t> &times) {
        return times.size() == 1 && fromBits(*times.begin()) == 0.0f;
    }

    bool eachOnce(const Run &r) {
        for (const auto &g : r.grids)
            if (g.second.second != 1)
                return false;
        return true;
    }

    // CellTime_OpenShutterStatic (FR-017, NQ1): the raytrace cell path in a frame with an open shutter and nothing moving shades at time 0 only (the
    // frame is static for shading; Phase 4's interim test, "the shutter is open", gave 17 strata)
    int modeTimeOpenStatic() {
        Run r;
        CHECK(render("cell-time-openstatic-raytrace", SOptions(), r), "the scene renders");
        std::set<uint32_t> times;
        for (const auto &g : r.grids)
            times.insert(g.first.time);
        printf("  open shutter, nothing moving: %zu grid shadings at %zu distinct shading times\n", r.grids.size(), times.size());
        CHECK(!r.grids.empty(), "the raytrace hider shaded cell grids");
        CHECK(onlyZero(times), "a frame static for shading shades at time 0 only");
        return 0;
    }

    // ReyesStrata_Times (FR-017, NQ3, NQ4, NQ5): with cells, reyes shades a frame that is static for shading at time 0 only, and a frame that is not at the
    // 17 strata k / 16, each (grid, time) once, for EVERY surface of the frame (the static plane's grids too); the raytrace cell path shades the same
    // (grid, time) set and the same vertex outputs (the same keys); with hits reyes keeps the starting tree's model (time 0 and, for a moving surface, time 1)
    int modeStrataTimes() {
        SOptions cells, hits;
        cells.camerahits = "cells";
        hits.camerahits = "hits";
        Run motion, motionHits, quadReyes, quadRt, still, closed;
        CHECK(render("cell-strata-motion-reyes", cells, motion), "the moving frame renders on reyes with cells");
        CHECK(render("cell-strata-motion-reyes", hits, motionHits), "the moving frame renders on reyes with hits");
        CHECK(render("cell-strata-constant-reyes", cells, quadReyes), "the frame-filling moving quad renders on reyes with cells");
        CHECK(render("cell-strata-constant-raytrace", SOptions(), quadRt), "the frame-filling moving quad renders on raytrace with cells");
        CHECK(render("cell-strata-static-reyes", cells, still), "the open-shutter static frame renders on reyes with cells");
        CHECK(render("cell-strata-closed-reyes", cells, closed), "the closed-shutter frame renders on reyes with cells");

        const auto bySurface = timesBySurface(motion);
        printf("  moving frame, reyes with cells: %zu grid shadings of %zu surfaces\n", motion.grids.size(), bySurface.size());
        CHECK(bySurface.size() == 2, "the frame has two surfaces (the static plane and the moving quad)");
        for (const auto &s : bySurface)
            CHECK(isStrata(s.second), "every surface of a frame that is not static for shading shades at the 17 strata k / 16 (the static plane included)");
        CHECK(eachOnce(motion), "each (grid, time) is shaded once");

        // the raytrace cell path shades the same (grid, time) set with the same vertex outputs (a frame-filling moving quad: every grid is seen by both)
        size_t same = 0, onlyReyes = 0, onlyRt = 0, differ = 0;
        for (const auto &g : quadReyes.grids) {
            auto it = quadRt.grids.find(g.first);
            if (it == quadRt.grids.end())
                ++onlyReyes;
            else if (it->second.first == g.second.first)
                ++same;
            else
                ++differ;
        }
        for (const auto &g : quadRt.grids)
            onlyRt += quadReyes.grids.find(g.first) == quadReyes.grids.end() ? 1 : 0;
        printf("  reyes strata against raytrace cells: %zu identical grid shadings, %zu differ, %zu only on reyes, %zu only on raytrace\n", same, differ, onlyReyes, onlyRt);
        CHECK(!quadReyes.grids.empty() && onlyRt == 0, "every (grid, time) the raytrace cell path shades is one reyes shades too (reyes shades a drawn grid at every stratum; the cells, only those a hit needs)");
        CHECK(!quadReyes.grids.empty() && differ == 0 && same == quadRt.grids.size(), "and the vertex outputs of every one of them are bit-identical (the same keys: NQ3)");

        // hits: the starting tree's model
        bool startingModel = !motionHits.grids.empty();
        for (const auto &s : timesBySurface(motionHits))
            for (uint32_t t : s.second)
                startingModel = startingModel && (fromBits(t) == 0.0f || fromBits(t) == 1.0f);
        CHECK(startingModel, "with hits reyes shades at time 0 and, for a moving surface, time 1 only (the starting tree's model)");

        for (const auto &s : timesBySurface(still))
            CHECK(onlyZero(s.second), "an open shutter and nothing moving: the frame shades at time 0 only");
        for (const auto &s : timesBySurface(closed))
            CHECK(onlyZero(s.second), "a closed shutter (a moving object, no motion to shade): the frame shades at time 0 only");
        CHECK(!still.grids.empty() && !closed.grids.empty(), "both static frames shaded grids");
        return 0;
    }

    // ZbufferTime0_Unchanged (RQ5): with cells and a frame that is not static for shading, zbuffer's image is byte-identical to hits and its shading times
    // are the starting tree's (time 0 and, for a moving grid, time 1): no stratum
    int modeStrataZbuffer() {
        SOptions cells, hits;
        cells.camerahits = "cells";
        hits.camerahits = "hits";
        Run a, b;
        CHECK(render("cell-strata-motion-zbuffer", hits, a), "the zbuffer frame renders with hits");
        CHECK(render("cell-strata-motion-zbuffer", cells, b), "the zbuffer frame renders with cells");
        CHECK(!a.rgba.data.empty() && sameImage(a.rgba, b.rgba), "the zbuffer image with cells equals the one with hits byte for byte");
        const auto ta = timesBySurface(a), tb = timesBySurface(b);
        CHECK(!ta.empty() && ta == tb, "the shading times of every surface are the same with cells as with hits");
        bool noStratum = !tb.empty();
        for (const auto &s : tb)
            for (uint32_t t : s.second)
                noStratum = noStratum && (fromBits(t) == 0.0f || fromBits(t) == 1.0f);
        CHECK(noStratum, "zbuffer shades at time 0 and (a moving grid) time 1 only: no stratum");
        printf("  zbuffer: %zu surfaces, %zu grid shadings with hits and %zu with cells\n", tb.size(), a.grids.size(), b.grids.size());
        return 0;
    }

    // ReyesStrata_ConstantComposes (FR-063 with the strata): under ShadingInterpolation "constant" in a frame that is not static for shading, a pixel of reyes and
    // of the raytrace cell path is the value of ONE grid vertex, the v0 corner: its (u, v), and its time-varying channel a blend of that vertex's own strata.
    // The blend of two equal values is not bit-exact in REYES's own lerp shape (a (1 - t) + a t differs from a by an ulp or two), so the (u, v) are matched to the
    // vertex within kUvTolerance (4e-7, the width of a few ulps at 1: NEW tolerance of this test, proposed with the tests) and the channel to the vertex's own strata
    // range within kBlendTolerance (1e-6); nothing larger can come from one blend
    int modeStrataConstant() {
        const float kUvTolerance = 4e-7f, kBlendTolerance = 1e-6f;
        SOptions cells, rtCells;
        cells.camerahits = "cells";
        rtCells.camerahits = "cells";
        Run reyes, rt;
        CHECK(render("cell-strata-constant-reyes", cells, reyes), "the reyes scene renders");
        CHECK(render("cell-strata-constant-raytrace", rtCells, rt), "the raytrace scene renders");
        for (const Run *r : {&reyes, &rt}) {
            const char *who = r == &reyes ? "reyes" : "raytrace";
            std::set<uint32_t> times;
            for (const auto &g : r->grids)
                times.insert(g.first.time);
            CHECK(times.size() == 17, "the frame shades at the 17 strata");
            // the vertices by (u, v) value, to find the one a pixel's (r, g) is
            std::map<std::pair<float, float>, std::pair<float, float>> byValue; // (u, v) -> that vertex's blue range
            for (const auto &b : r->blueRange)
                byValue[{fromBits(b.first.first), fromBits(b.first.second)}] = b.second;
            size_t notVertex = 0, outOfRange = 0, total = (size_t)r->rgba.width * r->rgba.height;
            for (size_t i = 0; i < total && !r->rgba.data.empty(); ++i) {
                const float *p = &r->rgba.data[i * r->rgba.channels];
                const std::pair<float, float> *range = nullptr;
                for (auto it = byValue.lower_bound({p[0] - kUvTolerance, -1e30f}); it != byValue.end() && it->first.first <= p[0] + kUvTolerance; ++it)
                    if (std::fabs(it->first.second - p[1]) <= kUvTolerance) {
                        range = &it->second;
                        break;
                    }
                if (range == nullptr) {
                    ++notVertex;
                    continue;
                }
                if (p[2] < range->first - kBlendTolerance || p[2] > range->second + kBlendTolerance)
                    ++outOfRange;
            }
            printf("  constant strata, %s: %zu of %zu pixels are not the (u, v) of a vertex, %zu have a time-varying channel outside their vertex's strata\n", who, notVertex, total, outOfRange);
            CHECK(total > 0 && notVertex == 0, "every pixel is the (u, v) of one grid vertex (the v0 corner)");
            CHECK(total > 0 && outOfRange == 0, "its time-varying channel lies between that vertex's own shadings at the strata (a blend of two of them)");
        }
        return 0;
    }

    int modeSilhouette() {
        SOptions o;
        Run reyes, cells;
        CHECK(render("cell-set-silhouette-reyes", o, reyes), "the reyes scene renders");
        CHECK(render("cell-set-silhouette-raytrace", o, cells), "the raytrace scene renders");
        const SetDiff d = compareSets(reyes, cells);
        printf("  silhouette (recorded, not asserted equal: Q6): reyes %zu grids, raytrace cells %zu grids; only in reyes %d, only in raytrace %d, common %d, differing %d\n",
               reyes.grids.size(), cells.grids.size(), d.onlyA, d.onlyB, d.common, d.hashDiffers);
        CHECK(!reyes.grids.empty() && !cells.grids.empty(), "both hiders shade grids of the sphere");
        CHECK(d.common > 0, "the two sets share grids");
        return 0;
    }

    int modeTransparency() {
        SOptions o;
        Run reyes, cells, hits;
        SOptions h;
        h.camerahits = "hits";
        CHECK(render("cell-transparency-raytrace", o, cells), "the raytrace scene renders with cells");
        CHECK(render("cell-transparency-raytrace", h, hits), "and with hits");
        printf("  transparency: %zu grids on %zu surfaces with cells, %zu with hits\n", cells.grids.size(), cells.surfaces.size(), hits.grids.size());
        CHECK(cells.surfaces.size() == 2, "the continuation hit behind the transparent surface is cell-shaded as well: both surfaces report grids");
        CHECK(hits.grids.empty(), "with hits no grid is shaded for a camera hit");
        // the opacity of the frame is the one the per-hit order produces (colour differs by the interpolation, opacity does not)
        bool sameAlpha = cells.rgba.data.size() == hits.rgba.data.size() && !cells.rgba.data.empty();
        for (size_t i = 0; sameAlpha && i < (size_t)cells.rgba.width * cells.rgba.height; ++i)
            sameAlpha = cells.rgba.data[i * cells.rgba.channels + 3] == hits.rgba.data[i * hits.rgba.channels + 3];
        {
            double worst = 0;
            int differing = 0;
            for (size_t i = 0; i < (size_t)cells.rgba.width * cells.rgba.height && cells.rgba.data.size() == hits.rgba.data.size(); ++i) {
                const double d = std::fabs((double)cells.rgba.data[i * cells.rgba.channels + 3] - hits.rgba.data[i * hits.rgba.channels + 3]);
                worst = std::max(worst, d);
                differing += d != 0 ? 1 : 0;
            }
            printf("  transparency: %d pixels differ in alpha, largest difference %g\n", differing, worst);
        }
        CHECK(sameAlpha, "the composited opacity equals the per-hit order's, pixel for pixel");
        return 0;
    }

    int modeRate() {
        for (const char *hider : {"reyes", "zbuffer", "raytrace"}) {
            long vertices[3][2] = {}, quads[3][2] = {}, slack[3][2] = {};
            const double rates[3] = {0.25, 1, 4};
            for (int r = 0; r < 3; ++r)
                for (int p = 0; p < 2; ++p) {
                    Run run;
                    char name[80];
                    snprintf(name, sizeof(name), "cell-rate-%g-%s-ps%d", rates[r], hider, p == 0 ? 1 : 8);
                    CHECK(render(name, SOptions(), run), "the rate scene renders");
                    vertices[r][p] = run.vertices;
                    quads[r][p] = run.quads;
                    slack[r][p] = run.slack;
                    printf("  %-34s %6ld vertices %6ld micropolygons (expected about %.0f)\n", name, run.vertices, run.quads, 64 * 48 / rates[r]);
                }
            for (int r = 0; r < 3; ++r) {
                CHECK(vertices[r][0] > 0, (std::string(hider) + ": shaded vertices at PixelSamples 1").c_str());
                CHECK(vertices[r][0] == vertices[r][1], (std::string(hider) + ": the shaded-vertex count is the same at PixelSamples 1 1 and 8 8").c_str());
                const double expected = 64.0 * 48.0 / rates[r];
                CHECK(std::fabs((double)quads[r][0] - expected) <= (double)slack[r][0], (std::string(hider) + ": the micropolygons are 1 / rate of the frame's pixels within one division per grid edge").c_str());
            }
        }
        return 0;
    }

    int modeOnce() {
        SOptions t1, t4;
        t4.threads = 4;
        Run one, four, four2;
        CHECK(render("cell-threads-raytrace", t1, one), "-t:1 renders");
        CHECK(render("cell-threads-raytrace", t4, four), "-t:4 renders");
        CHECK(render("cell-threads-raytrace", t4, four2), "and again");
        printf("  %zu grids at -t:1, %zu at -t:4\n", one.grids.size(), four.grids.size());
        CHECK(!four.grids.empty(), "the grids are shaded");
        int twice = 0;
        for (const auto &g : four.grids)
            twice += g.second.second != 1 ? 1 : 0;
        CHECK(twice == 0, "at -t:4 each (grid, time) is shaded exactly once");
        const SetDiff d = compareSets(one, four);
        CHECK(d.onlyA == 0 && d.onlyB == 0 && d.hashDiffers == 0, "the same grids with the same outputs as -t:1");
        CHECK(sameImage(one.rgba, four.rgba), "the image of -t:4 equals the one of -t:1 byte for byte");
        CHECK(sameImage(four.rgba, four2.rgba), "and two -t:4 runs are identical");
        return 0;
    }

    int modeFallback() {
        // a depth-of-field frame whose lens rays reach past the frustum's culled nodes (the shading rate relaxation is pinned off, as in the other
        // depth-of-field scenes, so the frame stays cheap), an implicit surface and a DSO object, each with cells
        struct Case {
                const char *name;
                int kind;
        };
        for (int kind = 0; kind < 3; ++kind) {
            Run run;
            zero(run);
            {
                std::lock_guard<std::mutex> guard(g_lock);
                g_run = &run;
            }
            setGridShadeObserver(observe);
            const int fb0 = stats.numCellFallbackHits.load(), lay0 = stats.numCellLayouts.load();
            RiBegin(RI_NULL);
            int one = 1;
            RiOption(RI_LIMITS, RI_NUMTHREADS, &one, RI_NULL);
            RtString cells = const_cast<RtString>("cells");
            RiOption(RI_SHADINGRATE_OPTION, (RtToken) "string camerahits", &cells, RI_NULL);
            RiHider("raytrace", RI_NULL);
            RiFormat(48, 36, 1);
            RiPixelSamples(1, 1);
            RiShadingRate(0.1f); // fine grids, so that the frustum culls whole grids close to the frame's edge
            RiDisplay("cell-fallback.tif", "file", "rgba", RI_NULL);
            float fov = 40.0f;
            RiProjection(RI_PERSPECTIVE, "fov", &fov, RI_NULL);
            if (kind == 0)
                RiDepthOfField(0.5f, 1.0f, 5.0f); // a wide lens focused short of the quad, so that lens rays of the border pixels reach grids REYES culled
            RiWorldBegin();
            RiSurface("cell_probe_surface", RI_NULL);
            RiAttributeBegin();
            if (kind == 0) {
                // a quad a little larger than the frame: the lens rays of the border pixels land beyond the grids the frustum keeps
                float P[12] = {-6.0f, -5.0f, 10.0f, 6.0f, -5.0f, 10.0f, 6.0f, 5.0f, 10.0f, -6.0f, 5.0f, 10.0f};
                RiPolygon(4, RI_P, P, RI_NULL);
            }
            else if (kind == 1) {
                RtToken tokens[1] = {(RtToken) "file"};
                RtString path = const_cast<RtString>(g_pluginImplicit.c_str());
                RtPointer params[1] = {(RtPointer)&path};
                RiGeometryV("implicit", 1, tokens, params);
            }
            else {
                RiTranslate(0.0f, 0.0f, 6.0f);
                RtToken tokens[1] = {(RtToken) "file"};
                RtString path = const_cast<RtString>(g_pluginDlo.c_str());
                RtPointer params[1] = {(RtPointer)&path};
                RiGeometryV("dlo", 1, tokens, params);
            }
            RiAttributeEnd();
            RiWorldEnd();
            RiEnd();
            setGridShadeObserver(nullptr);
            {
                std::lock_guard<std::mutex> guard(g_lock);
                g_run = nullptr;
            }
            const int fallbacks = stats.numCellFallbackHits.load() - fb0;
            const int layouts = stats.numCellLayouts.load() - lay0;
            const char *names[3] = {"depth of field, lens rays beyond the frustum", "implicit surface", "DSO object"};
            printf("  %s: %d fallback hits, %d layouts, %zu cell grids\n", names[kind], fallbacks, layouts, run.grids.size());
            CHECK(fallbacks > 0, (std::string(names[kind]) + ": hits fell back to per-hit shading and were counted").c_str());
            if (kind != 0)
                CHECK(run.grids.empty(), (std::string(names[kind]) + ": a surface the capture records no grid for shades no cell").c_str());
            else
                CHECK(!run.grids.empty(), "the depth-of-field quad still shades cells where it can");
        }
        return 0;
    }

    int modeSparse() {
        // the perf scenes' one-pixel strip of a 400-unit plane, with the Option set before the scene is read
        SOptions o;
        Run reyes, cells;
        CHECK(render("cell-perf-sparse-reyes", o, reyes), "the reyes strip renders");
        SOptions c;
        c.camerahits = "cells";
        CHECK(render("cell-perf-sparse-raytrace", c, cells), "the raytrace strip renders with cells");
        printf("  sparse strip: reyes created %d grids (shaded %zu), raytrace cells shaded %zu\n", reyes.rasterGridsCreated, reyes.grids.size(), cells.grids.size());
        CHECK(!cells.grids.empty(), "the strip's grids are shaded");
        CHECK((int)cells.grids.size() <= reyes.rasterGridsCreated, "no more grids are shaded than REYES dices for the same view (SC-007)");
        return 0;
    }

    int modeTilted() {
        SOptions o;
        Run reyes, cells;
        CHECK(render("cell-tilted-reyes", o, reyes), "the reyes scene renders");
        CHECK(render("cell-tilted-raytrace", o, cells), "the raytrace scene renders");
        CHECK(!cells.grids.empty(), "the raytrace hider shaded cells");
        double worst = 0, sum = 0;
        size_t n = 0;
        if (reyes.rgba.data.size() == cells.rgba.data.size()) {
            for (size_t i = 0; i < reyes.rgba.data.size(); ++i) {
                if (i % reyes.rgba.channels == 3)
                    continue;
                const double d = std::fabs((double)reyes.rgba.data[i] - cells.rgba.data[i]);
                worst = std::max(worst, d);
                sum += d;
                ++n;
            }
        }
        printf("  tilted plane: parametric against screen-space interpolation, largest residual %g, mean %g over %zu values (a characterisation: no threshold)\n", worst, n ? sum / n : 0.0, n);
        return 0;
    }

    int modeConstant() {
        SOptions o;
        Run reyes, cells;
        CHECK(render("cell-constant-reyes", o, reyes), "the reyes scene renders");
        CHECK(render("cell-constant-raytrace", o, cells), "the raytrace scene renders");
        CHECK(!cells.grids.empty(), "the raytrace hider shaded cells");
        // every pixel of the raytrace image is the (u, v) of one grid vertex: the v0 corner of its quad (weights 1, 0, 0, 0)
        std::set<std::pair<uint32_t, uint32_t>> vertices;
        for (const auto &uv : cells.vertexUV)
            vertices.insert({bits(uv.first), bits(uv.second)});
        size_t bad = 0, total = (size_t)cells.rgba.width * cells.rgba.height;
        for (size_t i = 0; i < total && !cells.rgba.data.empty(); ++i) {
            const float *p = &cells.rgba.data[i * cells.rgba.channels];
            if (vertices.find({bits(p[0]), bits(p[1])}) == vertices.end())
                ++bad;
        }
        size_t equal = 0;
        for (size_t i = 0; i < total && reyes.rgba.data.size() == cells.rgba.data.size(); ++i)
            equal += (std::memcmp(&reyes.rgba.data[i * 4], &cells.rgba.data[i * 4], 3 * sizeof(float)) == 0) ? 1 : 0;
        printf("  constant: %zu of %zu pixels are not the (u, v) of a vertex; %zu pixels equal REYES's\n", bad, total, equal);
        CHECK(total > 0 && bad == 0, "under ShadingInterpolation constant every pixel is the value of one grid vertex (the v0 corner)");
        return 0;
    }

    int modeMatte() {
        std::vector<std::string> scenes = {"cell-matte-sphere"};
        for (const char *k : {"triangle", "quad", "bilinear", "bicubic", "patchmesh", "nurbs", "sphere", "cone", "cylinder", "disk", "paraboloid", "hyperboloid", "torus", "subdiv", "blobby",
                               "instance", "procedural", "csgleaf", "defaultsurface", "displaced"})
            scenes.push_back(std::string("cell-set-") + k);
        for (const std::string &s : scenes) {
            SOptions c, h;
            c.camerahits = "cells";
            h.camerahits = "hits";
            Run cells, hits;
            const bool ok = render(s + "-raytrace", c, cells) && render(s + "-raytrace", h, hits);
            CHECK(ok, (s + ": both renders").c_str());
            if (!ok)
                continue;
            CHECK(!cells.grids.empty(), (s + ": the raytrace hider shaded cells (a comparison of two per-hit images would be vacuous)").c_str());
            CHECK(!cells.z.data.empty() && sameImage(cells.z, hits.z), (s + ": the z display with cells equals the one with hits byte for byte").c_str());
            if (s == "cell-matte-sphere")
                CHECK(sameImage(cells.rgba, hits.rgba), "the matte pixels with cells equal the ones with hits byte for byte");
        }
        return 0;
    }

} // namespace

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s <scene dir> <mode> [kind | implicit plugin, dlo plugin]\n", argv[0]);
        return 2;
    }
    g_sceneDir = argv[1];
    const std::string mode = argv[2];
    if ((mode == "fallback" || mode == "foot-width") && argc > 4) { // the two plug-in modules the scene drives
        g_pluginImplicit = argv[3];
        g_pluginDlo = argv[4];
    }
    int rc = 2;
    if (mode == "set" && argc > 3)
        rc = modeSet(argv[3]);
    else if (mode == "layout")
        rc = modeLayout();
    else if (mode == "time-static")
        rc = modeTime(false);
    else if (mode == "time-motion")
        rc = modeTime(true);
    else if (mode == "time-openstatic")
        rc = modeTimeOpenStatic();
    else if (mode == "strata-times")
        rc = modeStrataTimes();
    else if (mode == "strata-zbuffer")
        rc = modeStrataZbuffer();
    else if (mode == "strata-constant")
        rc = modeStrataConstant();
    else if (mode == "gi")
        rc = modeGi();
    else if (mode == "crop")
        rc = modeCrop();
    else if (mode == "one-hit")
        rc = modeOneHit();
    else if (mode == "foot-width")
        rc = modeFootWidth();
    else if (mode == "foot-deriv")
        rc = modeFootDeriv();
    else if (mode == "foot-secondary")
        rc = modeFootSecondary();
    else if (mode == "aov")
        rc = modeAov();
    else if (mode == "silhouette")
        rc = modeSilhouette();
    else if (mode == "transparency")
        rc = modeTransparency();
    else if (mode == "rate")
        rc = modeRate();
    else if (mode == "once")
        rc = modeOnce();
    else if (mode == "fallback")
        rc = modeFallback();
    else if (mode == "sparse")
        rc = modeSparse();
    else if (mode == "tilted")
        rc = modeTilted();
    else if (mode == "constant")
        rc = modeConstant();
    else if (mode == "matte")
        rc = modeMatte();
    else
        fprintf(stderr, "unknown mode %s\n", mode.c_str());
    printf("cell shading %s: %d checks passed, %d failed\n", mode.c_str(), g_passed, g_failed);
    return rc != 0 ? rc : (g_failed == 0 ? 0 : 1);
}
