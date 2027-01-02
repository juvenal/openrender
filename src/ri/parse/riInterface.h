/**
 * Project: openRender
 *
 * File: riInterface.h
 *
 * Description:
 *   This file defines the interface for riInterface.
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
//  File				:	riInterface.h
//  Classes				:	CRiInterface
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#ifndef RIINTERFACE_H
#define RIINTERFACE_H

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "../geometry/objectSink.h" // IObjectSink: where CObject::instantiate() reports its objects (spec 031)
#include "ri.h"
#include "ri_config.h"

class CObject;     // forward declaration for addObject()
class CAttributes; // forward declaration for getAttributes()
class COptions;    // forward declaration for getOptions()

///////////////////////////////////////////////////////////////////////
// Class				:	CRiInterface
// Description			:	This is the virtual class that implements the RenderMan interface
// Comments				:
class CRiInterface : public IObjectSink {
    public:
        // Assigns nothing global and attaches nothing: a constructed context is not the active one until
        // riInstallContext() makes it so (spec 038)
        CRiInterface();
        // If the context is installed, riUninstallContext(this) runs here, after the derived destructor
        // has reported (the end-of-render statistics still reach the context's own handler)
        virtual ~CRiInterface();

        void addObject(CObject *) override {}

        // General-purpose accessor for a context that tracks a real
        // CAttributes stack (CRendererContext, CRibGeometryContext); one that
        // doesn't (e.g. CRibOut, which tracks only uStep/vStep in its own
        // lightweight, unrelated CRibAttributes type -- there is no
        // CAttributes* it could honestly return) falls back to NULL. See
        // getBasisSteps() just below for the one thing every concrete
        // CRiInterface actually needs to answer correctly regardless.
        virtual CAttributes *getAttributes(int) { return nullptr; }

        // The shared RIB grammar (rib.y) needs the currently active bicubic-
        // patch basis step sizes to validate PatchMesh/Curves vertex counts
        // while parsing -- per RISpec 3.2 section 5.2, the number of patches
        // (hence the expected vertex/varying/uniform counts) a PatchMeshV
        // request produces is *defined* in terms of the current u/v basis's
        // step size (RiBasis, itself part of the graphics state), not just
        // validated against it -- so this needs to be right for every
        // CRiInterface implementation that parses RIB text, RIB-generator
        // mode (RiBegin with a filename, RISpec's own term -- see CRibOut)
        // included, not only the rendering/preview paths. A narrower virtual
        // than getAttributes() on purpose: unlike CRendererContext/
        // CRibGeometryContext, CRibOut has no real CAttributes to hand back,
        // but does track uStep/vStep itself (in CRibAttributes, for its own
        // RIB-text-generation correctness) and can answer this exactly. The
        // base default is the RISpec default basis (bezier, step 3) --
        // correct for a context that's never had RiBasis() called on it, not
        // just a safe fallback for one that doesn't track this at all.
        virtual void getBasisSteps(int &uStep, int &vStep) {
            uStep = 3;
            vStep = 3;
        }

        // Same reasoning, for the RIB lexer's `ReadArchive "file"` handling
        // (parse/rib.l): it needs the active Options' archivePath to resolve
        // a bare (no-directory-component) archive filename via search path.
        // CRendererContext overrides this with its real accessor; a context
        // that doesn't track a real COptions (CRibGeometryContext included --
        // it tracks only a lightweight camera/screen-window struct, not a
        // real COptions) falls back to NULL here, and the lexer degrades to
        // "no search path" rather than crashing -- an explicit relative/
        // absolute archive path (the common case) still resolves correctly
        // either way, since that branch of locateFile() never consults the
        // search path at all.
        virtual COptions *getOptions() { return nullptr; }

        virtual void RiDeclare(const char *, const char *);

        virtual void RiFrameBegin(int);
        virtual void RiFrameEnd(void);
        virtual void RiWorldBegin(void);
        virtual void RiWorldEnd(void);

        virtual void RiFormat(int xres, int yres, float aspect);
        virtual void RiFrameAspectRatio(float aspect);
        virtual void RiScreenWindow(float left, float right, float bot, float top);
        virtual void RiCropWindow(float xmin, float xmax, float ymin, float ymax);
        virtual void RiProjectionV(const char *name, int n, const char *tokens[], const void *params[]);
        virtual void RiClipping(float hither, float yon);
        virtual void RiClippingPlane(float x, float y, float z, float nx, float ny, float nz);
        virtual void RiDepthOfField(float fstop, float focallength, float focaldistance);
        virtual void RiShutter(float smin, float smax);

        virtual void RiPixelVariance(float variation);
        virtual void RiPixelSamples(float xsamples, float ysamples);
        virtual void RiPixelFilter(float (*function)(float, float, float, float), float xwidth, float ywidth);
        virtual void RiExposure(float gain, float gamma);
        virtual void RiImagerV(const char *name, int n, const char *tokens[], const void *params[]);
        virtual void RiQuantize(const char *type, int one, int qmin, int qmax, float ampl);
        virtual void RiDisplayV(const char *name, const char *type, const char *mode, int n, const char *tokens[], const void *params[]);
        virtual void RiCustomDisplayV(const char *name, RtToken mode, RtDisplayStartFunction, RtDisplayDataFunction, RtDisplayFinishFunction, RtInt n, RtToken tokens[], RtPointer params[]);
        virtual void RiDisplayChannelV(const char *channel, int n, const char *tokens[], const void *params[]);

        virtual void RiHiderV(const char *type, int n, const char *tokens[], const void *params[]);
        virtual void RiIntegratorV(const char *name, int n, const char *tokens[], const void *params[]);
        virtual void RiColorSamples(int N, float *nRGB, float *RGBn);
        virtual void RiRelativeDetail(float relativedetail);
        virtual void RiOptionV(const char *name, int n, const char *tokens[], const void *params[]);

        virtual void RiAttributeBegin(void);
        virtual void RiAttributeEnd(void);
        virtual void RiColor(float *Cs);
        virtual void RiOpacity(float *Cs);
        virtual void RiTextureCoordinates(float s1, float t1, float s2, float t2, float s3, float t3, float s4, float t4);

        virtual void *RiLightSourceV(const char *name, int n, const char *tokens[], const void *params[]);
        virtual void *RiAreaLightSourceV(const char *name, int n, const char *tokens[], const void *params[]);

        virtual void RiIlluminate(const void *light, int onoff);
        virtual void RiSurfaceV(const char *name, int n, const char *tokens[], const void *params[]);
        virtual void RiBxdfV(const char *name, const char *handle, int n, const char *tokens[], const void *params[]);    // spec 035: ignored by default
        virtual void RiPatternV(const char *name, const char *handle, int n, const char *tokens[], const void *params[]); // spec 034: ignored by default
        virtual void RiAtmosphereV(const char *name, int n, const char *tokens[], const void *params[]);
        virtual void RiInteriorV(const char *name, int n, const char *tokens[], const void *params[]);
        virtual void RiExteriorV(const char *name, int n, const char *tokens[], const void *params[]);
        virtual void RiShadingRate(float size);
        virtual void RiShadingInterpolation(const char *type);
        virtual void RiMatte(int onoff);

        virtual void RiBound(float *bound);
        virtual void RiDetail(float *bound);
        virtual void RiDetailRange(float minvis, float lowtran, float uptran, float maxvis);
        virtual void RiGeometricApproximation(const char *type, float value);
        virtual void RiGeometricRepresentation(const char *type);
        virtual void RiOrientation(const char *orientation), RiReverseOrientation(void);
        virtual void RiSides(int nsides);

        virtual void RiIdentity(void);
        virtual void RiTransform(float transform[][4]);
        virtual void RiConcatTransform(float transform[][4]);
        virtual void RiPerspective(float fov);
        virtual void RiTranslate(float dx, float dy, float dz);
        virtual void RiRotate(float angle, float dx, float dy, float dz);
        virtual void RiScale(float dx, float dy, float dz);
        virtual void RiSkew(float angle, float dx1, float dy1, float dz1, float dx2, float dy2, float dz2);
        virtual void RiDeformationV(const char *name, int n, const char *tokens[], const void *params[]);
        virtual void RiDisplacementV(const char *name, int n, const char *tokens[], const void *params[]);
        virtual void RiCoordinateSystem(const char *space);
        virtual void RiCoordSysTransform(const char *space);

        virtual RtPoint *RiTransformPoints(const char *fromspace, const char *tospace, int npoints, RtPoint *points);

        virtual void RiTransformBegin(void);
        virtual void RiTransformEnd(void);

        virtual void RiAttributeV(const char *name, int n, const char *tokens[], const void *params[]);

        virtual void RiPolygonV(int nvertices, int n, const char *tokens[], const void *params[]);
        virtual void RiGeneralPolygonV(int nloops, int *nverts, int n, const char *tokens[], const void *params[]);
        virtual void RiPointsPolygonsV(int npolys, int *nverts, int *verts, int n, const char *tokens[], const void *params[]);
        virtual void RiPointsGeneralPolygonsV(int npolys, int *nloops, int *nverts, int *verts, int n, const char *tokens[], const void *params[]);
        virtual void RiBasis(float ubasis[][4], int ustep, float vbasis[][4], int vstep);
        virtual void RiPatchV(const char *type, int n, const char *tokens[], const void *params[]);
        virtual void RiPatchMeshV(const char *type, int nu, const char *uwrap, int nv, const char *vwrap, int n, const char *tokens[], const void *params[]);
        virtual void RiNuPatchV(int nu, int uorder, float *uknot, float umin, float umax, int nv, int vorder, float *vknot, float vmin, float vmax, int n, const char *tokens[], const void *params[]);
        virtual void RiTrimCurve(int nloops, int *ncurves, int *order, float *knot, float *amin, float *amax, int *n, float *u, float *v, float *w);

        virtual void RiSphereV(float radius, float zmin, float zmax, float thetamax, int n, const char *tokens[], const void *params[]);
        virtual void RiConeV(float height, float radius, float thetamax, int n, const char *tokens[], const void *params[]);
        virtual void RiCylinderV(float radius, float zmin, float zmax, float thetamax, int n, const char *tokens[], const void *params[]);
        virtual void RiHyperboloidV(float *point1, float *point2, float thetamax, int n, const char *tokens[], const void *params[]);
        virtual void RiParaboloidV(float rmax, float zmin, float zmax, float thetamax, int n, const char *tokens[], const void *params[]);
        virtual void RiDiskV(float height, float radius, float thetamax, int n, const char *tokens[], const void *params[]);
        virtual void RiTorusV(float majorrad, float minorrad, float phimin, float phimax, float thetamax, int n, const char *tokens[], const void *params[]);
        virtual void RiProcedural(void *data, float *bound, void (*subdivfunc)(void *, float), void (*freefunc)(void *));
        virtual void RiGeometryV(const char *type, int n, const char *tokens[], const void *params[]);

        virtual void RiCurvesV(const char *degree, int ncurves, int nverts[], const char *wrap, int n, const char *tokens[], const void *params[]);
        virtual void RiPointsV(int npts, int n, const char *tokens[], const void *params[]);
        virtual void RiSubdivisionMeshV(const char *scheme, int nfaces, int nvertices[], int vertices[], int ntags, const char *tags[], int nargs[], int intargs[], float floatargs[], int n, const char *tokens[], const void *params[]);
        virtual void RiHierarchicalSubdivisionMeshV(const char *scheme, int nfaces, int nvertices[], int vertices[], int ntags, const char *tags[], int nargs[], int intargs[], float floatargs[], int noverrides, int overrideFaceIndex[], int overrideLevel[], const char *overrideTags[], float overrideValues[], int n, const char *tokens[], const void *params[]);
        virtual void RiBlobbyV(int nleaf, int ncode, int code[], int nflt, float flt[], int nstr, const char *str[], int n, const char *tokens[], const void *params[]);

        virtual void RiProcDelayedReadArchive(const char *data, float detail);
        virtual void RiProcRunProgram(const char *data, float detail);
        virtual void RiProcDynamicLoad(const char *data, float detail);

        virtual void RiProcFree(const char *);

        virtual void RiSolidBegin(const char *type);
        virtual void RiSolidEnd(void);
        virtual void *RiObjectBegin(void);

        virtual void RiObjectEnd(void);
        virtual void RiObjectInstance(const void *handle);
        virtual void RiMotionBeginV(int N, float times[]);
        virtual void RiMotionEnd(void);

        virtual void RiMakeTextureV(const char *pic, const char *tex, const char *swrap, const char *twrap, float (*filterfunc)(float, float, float, float), float swidth, float twidth, int n, const char *tokens[], const void *params[]);
        virtual void RiMakeBumpV(const char *pic, const char *tex, const char *swrap, const char *twrap, float (*filterfunc)(float, float, float, float), float swidth, float twidth, int n, const char *tokens[], const void *params[]);
        virtual void RiMakeLatLongEnvironmentV(const char *pic, const char *tex, float (*filterfunc)(float, float, float, float), float swidth, float twidth, int n, const char *tokens[], const void *params[]);
        virtual void RiMakeCubeFaceEnvironmentV(const char *px, const char *nx, const char *py, const char *ny, const char *pz, const char *nz, const char *tex, float fov, float (*filterfunc)(float, float, float, float), float swidth, float twidth, int n, const char *tokens[], const void *params[]);
        virtual void RiMakeShadowV(const char *pic, const char *tex, int n, const char *tokens[], const void *params[]);
        virtual void RiMakeBrickMapV(int n, const char **src, const char *dest, int numTokens, const char *tokens[], const void *params[]);

        virtual void RiErrorHandler(void (*handler)(int, int, const char *));

        virtual void RiArchiveRecord(const char *type, const char *format, va_list args);
        virtual void RiReadArchiveV(const char *filename, void (*callback)(const char *, ...), int n, const char *tokens[], const void *params[]);

        virtual void *RiArchiveBeginV(const char *name, int n, const char *tokens[], const void *parms[]);
        virtual void RiArchiveEnd(void);

        virtual void RiResourceV(const char *handle, const char *type, int n, const char *tokens[], const void *parms[]);
        virtual void RiResourceBegin(void);
        virtual void RiResourceEnd(void);

        virtual void RiIfBeginV(const char *expr, int n, const char *tokens[], const void *parms[]);
        virtual void RiElseIfV(const char *expr, int n, const char *tokens[], const void *parms[]);
        virtual void RiElse(void);
        virtual void RiIfEnd(void);

        virtual void RiError(int, int, const char *);

    protected:
        void (*errorHandler)(int, int, const char *);

    private:
        CRiInterface *riPrevious = nullptr; // the context that was active when this one was installed
        bool riInstalled = false;
        friend void riInstallContext(CRiInterface *);
        friend void riUninstallContext(CRiInterface *);
        friend CRiInterface *riPreviousContext(const CRiInterface *);
};

// The parameter lists of ReadArchive and ArchiveBegin (GitHub #559). RISpec 3.2 and the 3.3 draft define no parameter for
// either call; the one openRender knows is PRMan's "__handleid" on ArchiveBegin, a string that replaces the archive's
// name. On this call it is a string by definition: PRMan's C form is the bare "__handleid" with an RtString value, and the inline
// declarations "string __handleid" and "<class> string __handleid" are accepted too. Any other declared type ("float __handleid")
// is an ordinary, ignored parameter.
//
// archiveHandleIndex() is the index of that parameter in tokens, or -1. archiveParameterName() is the parameter's name
// without the type words of an inline declaration.
inline const char *archiveParameterName(const char *token) {
    const char *last = token;
    for (const char *c = token; *c != '\0'; ++c)
        if (*c == ' ' || *c == '\t')
            last = c + 1;
    return last;
}

inline int archiveHandleIndex(int n, const char *const tokens[]) {
    for (int i = 0; i < n; i++) {
        const char *name = archiveParameterName(tokens[i]);
        if (strcmp(name, "__handleid") != 0)
            continue;
        // the words before the name: "string" or "<class> string"
        const char *end = name;
        while (end > tokens[i] && (end[-1] == ' ' || end[-1] == '\t'))
            --end;
        const char *begin = end;
        while (begin > tokens[i] && begin[-1] != ' ' && begin[-1] != '\t')
            --begin;
        if (begin == name) // bare: a string on this call
            return i;
        if (end - begin == 6 && strncmp(begin, "string", 6) == 0)
            return i;
    }
    return -1;
}

// Make context the active one (renderMan), remembering the context active before it, and route diagnostics
// to it (riDiagnosticsAttach, idempotent). Installing an installed context is a bug (CODE_BUG, ignored).
void riInstallContext(CRiInterface *context);

// If context is the active one: the remembered context becomes active again, and diagnostics are re-attached
// when it is non-null, detached when it is null. If context is installed but not active (RiContext switched
// away from it): only the mark is cleared. Not installed: nothing.
void riUninstallContext(CRiInterface *context);

// The context that was active when context was installed (nullptr when none, or not installed).
CRiInterface *riPreviousContext(const CRiInterface *context);

extern CRiInterface *renderMan; // This is the global variable that's implementing the RenderMan interface

#endif
