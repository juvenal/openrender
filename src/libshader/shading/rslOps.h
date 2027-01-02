/**
 * Project: openRender
 *
 * File: rslOps.h
 *
 * Description:
 *   Batch (instruction-outer) RSL opcode implementations.
 *   Each function processes ALL n vertices for one RSL instruction, checking
 *   per-vertex activity tags.  This is the single source of truth for shader
 *   arithmetic used by both the LLVM JIT (.slo) and (optionally) the interpreter.
 *
 *   Strides (str_* parameters):
 *     0 = uniform  — the base pointer holds one value shared by all vertices
 *     1 = varying float  — value at vertex i is base[i]
 *     3 = varying vector — value at vertex i is base[3*i .. 3*i+2]
 *    16 = varying matrix — value at vertex i is base[16*i .. 16*i+15]
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RI_RSLOPS_H
#define RI_RSLOPS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* -----------------------------------------------------------------------
 * Arithmetic — vector (stride-3)
 * ----------------------------------------------------------------------- */
void op_addvv(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_subvv(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_mulvv(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_divvv(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_negv(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_addvf(float *dst, int sd, const float *v, int sv, const float *f, int sf, int n, const int *tags);
void op_subvf(float *dst, int sd, const float *v, int sv, const float *f, int sf, int n, const int *tags);
void op_mulvf(float *dst, int sd, const float *v, int sv, const float *f, int sf, int n, const int *tags);
void op_divvf(float *dst, int sd, const float *v, int sv, const float *f, int sf, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Arithmetic — float (stride-1)
 * ----------------------------------------------------------------------- */
void op_addff(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_subff(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_mulff(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_divff(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_negf(float *dst, int sd, const float *a, int sa, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Float comparisons → 0.0 or 1.0
 * ----------------------------------------------------------------------- */
void op_flt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_fle(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_fgt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_fge(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_feq(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_fne(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Vector comparisons → 0.0 or 1.0 (all-components for eql/lt/gt, any-component for neql)
 * ----------------------------------------------------------------------- */
void op_veql(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_vneql(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
/* Matrix equality (spec 044: a matrix member of a struct compared whole): 1.0 when all 16 elements are equal. `!=` of a struct is the negation of the joined `==` */
void op_meql(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_velt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_vlt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_vegt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_vgt(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Logical negation (bitwise complement of the truncated-to-int operand,
 * mirroring the interpreter's NOTEXPR exactly — not a boolean "!")
 * ----------------------------------------------------------------------- */
void op_not(float *dst, int sd, const float *a, int sa, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Math — scalar float
 * ----------------------------------------------------------------------- */
void op_sqrt(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_inversesqrt(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_abs(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_sign(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_floor(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_ceil(float *dst, int sd, const float *a, int sa, int n, const int *tags);

// degrees()/round() (spec 017-jit-builtin-function-coverage, US4).
// round() truncates via (int)x, NOT real rounding -- mirrors the
// interpreter's own `#define FUNCTION(x) (int)x` exactly (FR-017).
void op_degrees(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_round(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_exp(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_log(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_sin(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_cos(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_tan(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_asin(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_acos(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_atan(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_log2(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_atan2(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_pow(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_mod(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_clampf(float *dst, int sd, const float *v, int sv, const float *lo, int sl, const float *hi, int sh, int n, const int *tags);
void op_mixf(float *dst, int sd, const float *a, int sa, const float *b, int sb, const float *t, int st, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Math — vector
 * ----------------------------------------------------------------------- */
void op_normalize(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_length(float *dst, int sd, const float *a, int sa, int n, const int *tags);
void op_dot(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_cross(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);

// determinant()/distance() (spec 017-jit-builtin-function-coverage, US4).
void op_determinant(float *dst, int sd, const float *m, int sm, int n, const int *tags);
void op_distance(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);

// ptlined() (spec 017-jit-builtin-function-coverage, US3): point-to-
// line-segment distance, byte-faithful transcription of PTLINEDEXP
// (scriptFunctions.h). Pure geometry, zero CShadingContext state.
void op_ptlined(float *dst, int sd, const float *pt, int sPt,
                const float *lineA, int sA, const float *lineB, int sB,
                int n, const int *tags);
void op_clampv(float *dst, int sd, const float *v, int sv, const float *lo, int sl, const float *hi, int sh, int n, const int *tags);
void op_mixv(float *dst, int sd, const float *a, int sa, const float *b, int sb, const float *t, int st, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Component access
 * ----------------------------------------------------------------------- */
void op_xcomp(float *dst, int sd, const float *v, int sv, int n, const int *tags);
void op_ycomp(float *dst, int sd, const float *v, int sv, int n, const int *tags);
void op_zcomp(float *dst, int sd, const float *v, int sv, int n, const int *tags);
void op_setxcomp(float *v, int sv, const float *f, int sf, int n, const int *tags);
void op_setycomp(float *v, int sv, const float *f, int sf, int n, const int *tags);
void op_setzcomp(float *v, int sv, const float *f, int sf, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Construction
 * ----------------------------------------------------------------------- */
/* vfromf dst src — broadcast float to 3-component vector */
void op_vfromf(float *dst, int sd, const float *f, int sf, int n, const int *tags);
/* vfromvff dst vec f1 f2 — vec with components replaced */
void op_vfromvff(float *dst, int sd, const float *v, int sv, const float *f1, int s1, const float *f2, int s2, int n, const int *tags);
/* vfromfff dst f0 f1 f2 — assemble vector from three floats */
void op_vfromfff(float *dst, int sd, const float *f0, int s0, const float *f1, int s1, const float *f2, int s2, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Move / copy
 * ----------------------------------------------------------------------- */
void op_moveff(float *dst, int sd, const float *src, int ss, int n, const int *tags);
void op_movevv(float *dst, int sd, const float *src, int ss, int n, const int *tags);
/* movess: mirror of Movess (SUNARYEXPR, empty OPERATION). scriptOpcodes.h:726
 * declares Movess's operands via OPERANDS2EXPR_PRE(char **, char **), and
 * SUNARYEXPR expands to `*res = *op;` - a genuine char* pointer copy, same
 * shape as op_seql/op_sneql's char** operands. */
void op_movess(char **dst, int sd, const char *const *src, int ss, int n, const int *tags);
/* Uniform-to-uniform copies (no loop, no tags) */
void op_vufloat(float *dst, float val);         /* dst[0] = val */
void op_vuvector(float *dst, const float *src); /* dst[0..2] = src[0..2] */

/* -----------------------------------------------------------------------
 * Geometry
 * ----------------------------------------------------------------------- */
void rsl_smoothstep(float *dst, int sd, const float *edge0, int s0, const float *edge1, int s1, const float *x, int sx, int n, const int *tags);

void op_faceforward(float *dst, int sd, const float *n_in, int sn, const float *i_in, int si, const float *ng, int sng, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Conditional tag management
 *   These implement IF2EXPR_PRE / ELSEIFEXPR_PRE / ENDIFEXPR_PRE exactly,
 *   but without the interpreter's numActive jmp() optimisation.
 * ----------------------------------------------------------------------- */
/* op_entry_counts: a light shader's starting counts (GitHub #100): the shading state's, which iterateLights()
 * publishes with the surface's tags; all-active when there is no context. */
void op_entry_counts(int n, int *numActive, int *numPassive);
void op_if_update(const float *cond, int scond, int *tags, int n, int *numActive, int *numPassive);
void op_else_update(int *tags, int n, int *numActive, int *numPassive);
void op_endif_update(int *tags, int n, int *numActive, int *numPassive);

/* -----------------------------------------------------------------------
 * Lighting (batch, instruction-outer — same semantics as interpreter)
 * ----------------------------------------------------------------------- */
/* Calls ctx->callAmbient(result) — same batch function the interpreter uses */
void op_ambient_batch(float *result, int n, const int *tags);
/* Calls ctx->callDiffuse(result, Nf) — same batch function the interpreter uses */
void op_diffuse_batch(float *result, int sr, const float *Nf, int sn, int n, const int *tags);
/* The three-argument diffuse(P, N, angle) (GitHub #245): calls ctx->callDiffuseCone; the steps are the operands' strides in floats (0 for a uniform operand) */
void op_diffuse_cone_batch(float *result, const float *P, int sp, const float *N, int sn, const float *angle, int sa, int n, const int *tags);
/* Calls ctx->callSpecular(result, Nf, V, roughness) — Phong specular highlight */
/* roughness is always a scalar (uniform) — passed as float* and read as roughness[0] */
void op_specular_batch(float *result, const float *Nf, int sn, const float *V, int sv, const float *roughness, int sr, int n, const int *tags);
/* op_phong_batch_v2: the same with the operands' strides (GitHub #113), so a varying `size` is read per point.
 * op_phong_batch is what a .slo compiled before #113 calls: Nf and V varying, `size` read at the first point. */
void op_phong_batch_v2(float *result, const float *Nf, int sn, const float *V, int sv, const float *size, int ss, int n, const int *tags);
void op_phong_batch(float *result, const float *Nf, const float *V, const float *size, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Shader attribute query (used inside illuminance loops)
 * ----------------------------------------------------------------------- */
/* Emitted before GitHub #115 (the last light that ran, float only); no longer emitted, kept for a .slo compiled before it. */
void op_lightsource_f(float *result, int sr, const char *attrName, float *outParam, int so, int n, const int *tags);
/* lightsource() (GitHub #115): the light of the current illuminance iteration, every type, result 1 or 0 per point. `resultKind`:
 * 1=float, 3=vector, 16=matrix, -1=string. The signature of the op_*_param family below. */
void op_lightsource_param(float *dst, int sd, const char *const *name,
                          void *dest, int sDest, int n, const int *tags, int resultKind);
/* An array destination (GitHub #505) passes its size in bytes; emitted only for a destination of more than one item of the kind. */
void op_lightsource_param_v2(float *dst, int sd, const char *const *name,
                             void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);

/* -----------------------------------------------------------------------
 * for / while loop (JIT path) — mirrors FOR3EXPR_PRE / FOREND3EXPR_PRE
 * ----------------------------------------------------------------------- */
/* op_for_check: test condition for each active vertex; marks those with cond==0
 * as loop-passive (tags[i] = execCount).  Increments *execCount. */
void op_for_check(const float *cond, int sc, int *execCount, int *tags, int n, int *numActive, int *numPassive);
/* op_forend: restore tags to pre-loop state; mirrors FOREND3EXPR_PRE. */
void op_forend(const int *execCount, int *tags, int n, int *numActive, int *numPassive);
/* op_for_break: mark all currently-active vertices as loop-exited. */
void op_for_break(const int *execCount, int *tags, int n, int *numActive, int *numPassive);
/* GitHub #437, #438: a loop whose body holds a `continue` or a `break` keeps `base`, n ints, one per lane: the tag the lane keeps through the loop (its tag at entry, or 0
 * once it left the loop by break or a failed condition) and -1 for a lane that is running; base[i] + *execCount is the lane's tag at the continue label.
 * op_for_begin_b records the entry state; op_for_check_b and op_for_break_b are op_for_check and op_for_break that also record the lanes that leave;
 * op_for_continue switches the running lanes off and answers 1 when none is left waiting at an enclosing `if` (nothing up to the latch can run);
 * op_for_break_b gives the lanes that break the tag of a lane that continued and answers 0 when a lane waits at an enclosing `if`, 1 when none waits and a
 * lane took a continue (go to the latch), 2 when none runs on (every tag is set as a failed condition leaves it: go to the loop's end, op_forend); op_for_latch, at the start of the latch block (before the update), sets every tag from `base`. */
void op_for_begin_b(const int *tags, int n, int *base);
void op_for_check_b(const float *cond, int sc, int *execCount, int *tags, int n, int *numActive, int *numPassive, int *base);
int op_for_break_b(const int *execCount, int *tags, int n, int *numActive, int *numPassive, int *base);
int op_for_continue(int *tags, int n, int *numActive, int *numPassive, const int *base);
void op_for_latch(const int *execCount, int *tags, int n, int *numActive, int *numPassive, const int *base);
/* GitHub #433: `break N` and `continue N` with N = levels > 1. bases[k] and ecs[k] are the lane record and the execution count of the loop k + 1 levels
 * out of the innermost (every loop of the first `levels` is armed). It marks the running lanes as gone from the loops 1 to levels - 1 (and from loop
 * `levels` for a break), and answers 0 when some lane still runs code between here and the loops' ends (the code goes on), 2 * m - 1 to go to the continue
 * label of loop m (a lane goes on there; the loop's hook or op_for_latch wakes it) and 2 * m to go to the end of loop m (the tags are already set for its forend). */
int op_for_levels(int isContinue, int levels, int *const *bases, const int *const *ecs, int *tags, int n, int *numActive, int *numPassive);

/* -----------------------------------------------------------------------
 * illuminance loop (surface shader construct, JIT path)
 * ----------------------------------------------------------------------- */
/* op_illuminance_begin: run all lights for (P,N,angle), enter first light's
 * conditional (load L/Cl, apply lightTags).  Returns 1 if iterating, 0 if done. */
int op_illuminance_begin_v2(const float *P, int sp, const float *N, int sn, const float *angle, int sa, int *tags, int n, int *numActive, int *numPassive, uint32_t callSite);
/* op_illuminance_begin_v3: the same for illuminance(category, ...) (GitHub #200). `category` points at the
 * category string ("" or null: every light; a leading '-' selects the lights that do not carry the name),
 * as the interpreter's CATEGORYLIGHT_PRE reads it. Emitted for the 4- and 6-operand forms only. */
int op_illuminance_begin_v3(const float *P, int sp, const float *N, int sn, const float *angle, int sa, int *tags, int n, int *numActive, int *numPassive, const char *const *category, uint32_t callSite);
/* op_illuminance_next: exit current light, advance to next, enter it.
 * Returns 1 if more iterations needed, 0 if done. */
int op_illuminance_next(int *tags, int n, int *numActive, int *numPassive);

/* -----------------------------------------------------------------------
 * gather / gatherElse / gatherEnd (surface shader construct, JIT path)
 * ----------------------------------------------------------------------- */
/* op_gather_begin: mirror of GATHEREXPR_PRE. Requires the active gather
 * bundle (set up by op_gatherHeader) to already be bound in the current
 * shading state. Returns 1 if the caller should jmp (all samples resolved
 * with no misses), 0 otherwise. */
int op_gather_begin(int *numActive, int *numPassive);
/* op_gather_else: mirror of GATHERELSEEXPR_PRE. Returns 1 if the caller
 * should jmp (gatherElse block taken). */
int op_gather_else(int *numActive, int *numPassive);
/* op_gather_end: mirror of GATHERENDEXPR_PRE. Returns 1 if more samples
 * remain (caller should jmp back to repeat the gather body); frees the
 * active gather bundle on the last sample. */
int op_gather_end(int *numActive, int *numPassive);

/* op_gatherHeader: mirror of GATHERHEADEREXPR_PRE + the per-vertex
 * GATHERHEADEREXPR/_UPDATE loop. names[i]/valuePtrs[i]/steps[i]/isVarying[i]
 * (i in [0, numPairs)) describe the named-parameter/output pairs resolved at
 * JIT compile time -- the 5 named overrides (bias/maxdist/samplebase/
 * distribution/label) and any surface:/ray: output bindings. Populates
 * currentShadingState->currentGather; must run before op_gather_begin.
 *
 * strideP/strideD/strideSampleCone are per-vertex float advances (3 for a
 * varying vector, 1 for a varying float, 0 for a uniform source) -- P/D are
 * effectively always varying in valid RSL, but sampleCone is commonly a
 * compile-time-uniform expression (e.g. radians(30)); the JIT's
 * CUniformLiftingPass can promote it to a single-element uniform slot, so
 * the per-vertex walk below must not blindly advance a uniform source's
 * pointer the way the raw P/D/sampleCone signature previously did. */
/* op_gatherHeader_v3: the same for a gather() whose category is not the literal "" or "illuminance" (GitHub #202). `category` points at the category
 * string: "" and "illuminance" gather, "samplepattern" makes the sample rays and traces none, any other name warns once per shader and gathers. A .slo
 * compiled before #202, and one that names "" or "illuminance", calls _v2, which is the plain gather. */
/* op_gatherHeader_v4/_v5 (GitHub #541): the pass count is passed as the operand's pointer and stride (0 uniform, 1 varying) and read at the first active
 * point, because under an enclosing branch element 0 of the operand is written only when point 0 is active. _v4 is the plain gather (the category is
 * "" or "illuminance"), _v5 takes the category like _v3. A .slo compiled before #541 calls _v2/_v3, which read the count as element 0. */
void op_gatherHeader_v5(const char *const *names, void *const *valuePtrs, const int *steps, const int *isVarying, int numPairs, const float *P, int strideP, const float *D, int strideD, const float *sampleCone, int strideSampleCone, const float *samples, int strideSamples, uint32_t callSite, const char *const *category);
void op_gatherHeader_v4(const char *const *names, void *const *valuePtrs, const int *steps, const int *isVarying, int numPairs, const float *P, int strideP, const float *D, int strideD, const float *sampleCone, int strideSampleCone, const float *samples, int strideSamples, uint32_t callSite);
void op_gatherHeader_v3(const char *const *names, void *const *valuePtrs, const int *steps, const int *isVarying, int numPairs, const float *P, int strideP, const float *D, int strideD, const float *sampleCone, int strideSampleCone, float samples, uint32_t callSite, const char *const *category);
void op_gatherHeader_v2(const char *const *names, void *const *valuePtrs, const int *steps, const int *isVarying, int numPairs, const float *P, int strideP, const float *D, int strideD, const float *sampleCone, int strideSampleCone, float samples, uint32_t callSite);

/* -----------------------------------------------------------------------
 * illuminate / endilluminate (light shader construct, JIT path)
 * ----------------------------------------------------------------------- */
/* op_illuminate_begin: mirror of ILLUMINATE1EXPR_PRE for LLVM .slo light shaders.
 * Computes L = Ps - from (with stride sf), gates vertices outside the cone. */
void op_illuminate_begin(const float *from, int sf, int *tags, int n, int *numActive, int *numPassive);
/* op_illuminate3_begin: mirror of ILLUMINATE3EXPR_PRE — spotlight/cone gate.
 * Computes L = Ps - from; gates vertex if outside cone (dot(axis,L) < cos(angle)*|L|)
 * or if back-facing (dot(Ns,L) > -costheta*|L|). */
void op_illuminate3_begin(const float *from, int sf, const float *axis, int sa, const float *angle, int st, int *tags, int n, int *numActive, int *numPassive);
/* op_illuminate_end: mirror of ILLUMINATEEND_PRE for LLVM .slo light shaders.
 * Saves (L,Cl) and Ol into CShadedLight, restores tags. */
void op_illuminate_end(int *tags, int n, int *numActive, int *numPassive);

/* op_solar_begin: mirror of SOLAR2EXPR_PRE for LLVM .slo directional light shaders.
 * Sets L = Nf * worldRadius, gates back-facing vertices. */
void op_solar_begin(const float *Nf, int sf, const float *thetaf, int st, int *tags, int n, int *numActive, int *numPassive);
/* op_solar0_begin: solar() with no arguments (mirror of SOLAR1EXPR_PRE). With the illumination
 * hook active it calls solarBegin(NULL, NULL); otherwise a tagged vertex gets its tag
 * incremented and an active one gets L = Ps. No culling, the counts do not change. */
void op_solar0_begin(int *tags, int n, int *numActive, int *numPassive);
/* op_solar_end: mirror of SOLAREND_PRE — saves (-normalize(L), Cl), restores tags. */
void op_solar_end(int *tags, int n, int *numActive, int *numPassive);

/* -----------------------------------------------------------------------
 * Coordinate-space transforms
 * ----------------------------------------------------------------------- */
void op_pfrom(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags);
void op_ptransform(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags);
void op_ntransform(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags);
void op_vtransform(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags);
/* vector "space" (...) / normal "space" (...): named -> current, the "from" matrix
 * without translation (the interpreter's vfrom opcode, GitHub #124). */
void op_vfrom(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags);

/* GitHub #10: transform()/vtransform()/ntransform() have three more overloads
 * beyond the single-space "S" form above, each with a different operand
 * shape that the JIT previously misread operand 0 as a space-name string
 * for regardless of which was actually instantiated. One op_* per overload
 * per family, mirroring the interpreter's TRANSFORM*EXPR/VTRANSFORM*EXPR/
 * NTRANSFORM*EXPR macros (shaderFunctions.h) exactly. */
/* "p=mp" / "v=mv" / "n=mn": matrix-argument overload, transform(M, P). No
 * space lookup at all -- direct matrix*point (or matrix-inverse-transpose*normal
 * for the normal form). */
void op_ptransform_m(float *dst, int sd, const float *m, int sm, const float *src, int ss, int n, const int *tags);
void op_vtransform_m(float *dst, int sd, const float *m, int sm, const float *src, int ss, int n, const int *tags);
void op_ntransform_m(float *dst, int sd, const float *m, int sm, const float *src, int ss, int n, const int *tags);
/* "p=SSp" / "v=SSv" / "n=SSn": two-space overload, transform(fromSpace, toSpace, P). */
void op_ptransform_ss(float *dst, int sd, const char *space1, const char *space2, const float *src, int ss, int n, const int *tags);
void op_vtransform_ss(float *dst, int sd, const char *space1, const char *space2, const float *src, int ss, int n, const int *tags);
void op_ntransform_ss(float *dst, int sd, const char *space1, const char *space2, const float *src, int ss, int n, const int *tags);
/* "p=Smp" / "v=Smv" / "n=Smn": space+matrix overload, transform(space, M, P). */
void op_ptransform_sm(float *dst, int sd, const char *space, const float *m, int sm, const float *src, int ss, int n, const int *tags);
void op_vtransform_sm(float *dst, int sd, const char *space, const float *m, int sm, const float *src, int ss, int n, const int *tags);
void op_ntransform_sm(float *dst, int sd, const char *space, const float *m, int sm, const float *src, int ss, int n, const int *tags);
/* op_cfrom: mirror of CFROMEXPR — color "space" (...) constructor, named→current
 * via convertColorFrom(). Unlike op_pfrom, resolves an ECoordinateSystem (not a
 * 4x4 matrix): color spaces (hsv/hsl/xyz/...) share the same name lookup as
 * point spaces but carry no transform matrix. */
void op_cfrom(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags);
/* op_mfrom: mirror of MFROMEXPR — matrix "space" (...) constructor, mulmm(res, from, src). */
void op_mfrom(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags);
/* op_ctransform: mirror of CTRANSFORMEXPR (shaderFunctions.h) — ctransform("space", c),
 * current→named via convertColorTo(). Distinct math from op_pfrom; must not be
 * routed through the pfrom/point-matrix family. */
void op_ctransform(float *dst, int sd, const char *space, const float *src, int ss, int n, const int *tags);
/* op_ctransform_ss: mirror of CTRANSFORMSEXPR — ctransform("from", "to", c) "c=SSc": from->rgb->to via
 * convertColorFrom() then convertColorTo() (spec 026, D8). */
void op_ctransform_ss(float *dst, int sd, const char *space1, const char *space2, const float *src, int ss, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Matrix arithmetic (stride-16)
 * ----------------------------------------------------------------------- */
/* addmm / submm: component-wise ADD/SUB, mirror MARITMETICEXPR (OPERATION +/-) */
void op_addmm(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_submm(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
/* mulmm: mirror of MULMMEXPR — matrix mtmp; mulmm(mtmp,op1,op2); movmm(res,mtmp) */
void op_mulmm(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
/* divmm: mirror of DIVMMEXPR — matrix inv; invertm(inv,op2); mulmm(res,op1,inv) */
void op_divmm(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
/* negm: mirror of MUNARYEXPR (OPERATION -) applied to all 16 elements */
void op_negm(float *dst, int sd, const float *a, int sa, int n, const int *tags);
/* movemm: mirror of Movemm (MUNARYEXPR, empty OPERATION) — plain 16-float copy */
void op_movemm(float *dst, int sd, const float *src, int ss, int n, const int *tags);
/* mfromv: mirror of MFROMVEXPR — diag(op[0],op[1],op[2],1) */
void op_mfromv(float *dst, int sd, const float *v, int sv, int n, const int *tags);
/* mfromf: mirror of MFROMFEXPR, the 2-operand arity of "mfromf" — diag(op[0],op[0],op[0],1) */
void op_mfromf(float *dst, int sd, const float *f, int sf, int n, const int *tags);
/* mfromf16: mirror of MFROMF17EXPR, the 17-operand arity of "mfromf" — res[k] = *e[k]
 * for k in 0..15. e/se are arrays of the 16 explicit-float operand pointers/strides
 * (dst is passed separately, so only 16 entries — not 17). */
void op_mfromf16(float *dst, int sd, const float *const *e, const int *se, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Layer G — additional math / comparison ops
 * ----------------------------------------------------------------------- */
/* max / min / logical */
void op_maxf(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_minf(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_andf(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
void op_orf(float *dst, int sd, const float *a, int sa, const float *b, int sb, int n, const int *tags);
/* degrees → radians */
void op_radians(float *dst, int sd, const float *a, int sa, int n, const int *tags);
/* string equality */
void op_seql(float *dst, int sd, const char *const *a, int sa, const char *const *b, int sb, int n, const int *tags);
void op_sneql(float *dst, int sd, const char *const *a, int sa, const char *const *b, int sb, int n, const int *tags);
/* filterstep (simplified: no antialiasing) */
void op_filterstep(float *dst, int sd, const float *edge, int se, const float *x, int sx, int n, const int *tags);
/* reflect / fresnel */
void op_reflect(float *dst, int sd, const float *I, int si, const float *N, int sn, int n, const int *tags);
void op_refract(float *dst, int sd, const float *I, int si, const float *N, int sn, const float *eta, int se, int n, const int *tags);

// specularbrdf() (spec 017-jit-builtin-function-coverage, US5): pure math,
// byte-faithful transcription of SPECULARBRDFEXPR (shaderFunctions.h) --
// same anti-parallel NaN guard as specular()'s halfway-vector (project
// gotcha #2): `dotvv(halfway,halfway) > 0` before normalizing.
void op_specularbrdf(float *dst, int sd, const float *L, int sL, const float *N, int sN,
                     const float *V, int sV, const float *roughness, int sR, int n, const int *tags);
void op_fresnel(const float *I, int si, const float *N, int sn, const float *eta, int se, float *Kr, int skr, float *Kt, int skt, float *R, int sr, float *T, int st, int n, const int *tags);
/* noise */
void op_noise_ff(float *dst, int sd, const float *x, int sx, int n, const int *tags);
void op_noise_fp(float *dst, int sd, const float *p, int sp, int n, const int *tags);
void op_noise_vf(float *dst, int sd, const float *x, int sx, int n, const int *tags);
void op_noise_vp(float *dst, int sd, const float *p, int sp, int n, const int *tags);
/* cellnoise — single-source variants */
void op_cellnoise_ff(float *dst, int sd, const float *x, int sx, int n, const int *tags);
void op_cellnoise_fp(float *dst, int sd, const float *p, int sp, int n, const int *tags);
void op_cellnoise_vf(float *dst, int sd, const float *x, int sx, int n, const int *tags);
void op_cellnoise_vp(float *dst, int sd, const float *p, int sp, int n, const int *tags);
/* cellnoise — two-source variants */
void op_cellnoise_fff(float *dst, int sd, const float *x, int sx, const float *y, int sy, int n, const int *tags);
void op_cellnoise_fpf(float *dst, int sd, const float *p, int sp, const float *f, int sf, int n, const int *tags);
void op_cellnoise_vff(float *dst, int sd, const float *x, int sx, const float *y, int sy, int n, const int *tags);
void op_cellnoise_vpf(float *dst, int sd, const float *p, int sp, const float *f, int sf, int n, const int *tags);
/* random / urandom (keyed draws via the current thread's CShadingContext::drawRandom()) */
void op_random_f_v2(float *dst, int sd, int n, const int *tags, uint32_t callSite);
void op_random_v_v2(float *dst, int sd, int n, const int *tags, uint32_t callSite);

// pnoise() (spec 017-jit-builtin-function-coverage, US5): periodic noise,
// 4 argument shapes (1D/2D/3D/4D) x 2 result kinds (float/vector), each
// a thin per-vertex loop over the matching pnoiseFloat/pnoiseVector
// overload (noise.h).
void op_pnoise_1d_f(float *dst, int sd, const float *x, int sx, const float *p, int sp, int n, const int *tags);
void op_pnoise_1d_v(float *dst, int sd, const float *x, int sx, const float *p, int sp, int n, const int *tags);
void op_pnoise_2d_f(float *dst, int sd, const float *x, int sx, const float *px, int spx,
                    const float *y, int sy, const float *py, int spy, int n, const int *tags);
void op_pnoise_2d_v(float *dst, int sd, const float *x, int sx, const float *px, int spx,
                    const float *y, int sy, const float *py, int spy, int n, const int *tags);
void op_pnoise_3d_f(float *dst, int sd, const float *P, int sP, const float *pp, int spp, int n, const int *tags);
void op_pnoise_3d_v(float *dst, int sd, const float *P, int sP, const float *pp, int spp, int n, const int *tags);
void op_pnoise_4d_f(float *dst, int sd, const float *P, int sP, const float *t, int st,
                    const float *pp, int spp, const float *pt, int spt, int n, const int *tags);
void op_pnoise_4d_v(float *dst, int sd, const float *P, int sP, const float *t, int st,
                    const float *pp, int spp, const float *pt, int spt, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Layer G — context-dependent geometric built-ins (call via activeContext())
 * ----------------------------------------------------------------------- */
void op_Du_ff(float *dst, int sd, const float *src, int ss, int n, const int *tags);
void op_Dv_ff(float *dst, int sd, const float *src, int ss, int n, const int *tags);
void op_Du_vv(float *dst, int sd, const float *src, int ss, int n, const int *tags);
void op_Dv_vv(float *dst, int sd, const float *src, int ss, int n, const int *tags);
void op_area(float *dst, int sd, const float *P, int sp, int n, const int *tags);
void op_calculatenormal(float *dst, int sd, const float *P, int sp, int n, const int *tags);
void op_depth(float *dst, int sd, const float *P, int sp, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Layer G — texture / environment / shadow (call via activeContext())
 * The "name" is a C string; channel is 0=R 1=G 2=B 3=A.
 * ----------------------------------------------------------------------- */
/* The optional parameter list of each (GitHub #55): pair i is names[i] with its value at values[i], steps[i] bytes per
 * item, varying when isVarying[i] is set. Every form carries the channel operand (ignored by the color forms and, for
 * the eight-coordinate and environment forms, by the float ones as the interpreter does). The eight-coordinate forms
 * take 8 coordinate pointers and 8 strides in arrays, s0 t0 s1 t1 s2 t2 s3 t3. The _v2 entries are gone (spec 027). */
#define TEXTURE_PL_PARAMS const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite
void op_texture_f_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *s, int ss, const float *t, int st, int n, const int *tags, TEXTURE_PL_PARAMS);
void op_texture_c_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *s, int ss, const float *t, int st, int n, const int *tags, TEXTURE_PL_PARAMS);
void op_texture_full_f_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *const *coords, const int *strides, int n, const int *tags, TEXTURE_PL_PARAMS);
void op_texture_full_c_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *const *coords, const int *strides, int n, const int *tags, TEXTURE_PL_PARAMS);
void op_environment_f_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *D, int sD, int n, const int *tags, TEXTURE_PL_PARAMS);
void op_environment_c_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *D, int sD, int n, const int *tags, TEXTURE_PL_PARAMS);
void op_shadow_f_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *Ps, int sPs, int n, const int *tags, TEXTURE_PL_PARAMS);
void op_shadow_c_v3(float *dst, int sd, const char *const *namepp, const float *chan, const float *Ps, int sPs, int n, const int *tags, TEXTURE_PL_PARAMS);
/* The four-point form of shadow() (spec 060, FR-017): the four point operands and their strides in two arrays, in the order P1 P2 P3 P4 */
void op_shadow4_f(float *dst, int sd, const char *const *namepp, const float *chan, const float *const P[4], const int sP[4], int n, const int *tags, TEXTURE_PL_PARAMS);
void op_shadow4_c(float *dst, int sd, const char *const *namepp, const float *chan, const float *const P[4], const int sP[4], int n, const int *tags, TEXTURE_PL_PARAMS);
#undef TEXTURE_PL_PARAMS

/* -----------------------------------------------------------------------
 * visibility()/transmission()/trace() (spec 017-jit-builtin-function-coverage,
 * US1) -- raytracing-tier trampolines. du/dv/N/time are the grid pointers
 * loaded by resolveVar("du"/"dv"/"N"/"time",...) in llvmEmitter.cpp; see
 * contracts/op-wrapper-abi.md. _v3 (GitHub #55) adds the call's optional
 * parameter list: pair i is names[i] with its value at values[i], steps[i]
 * bytes per item, varying when isVarying[i] is set. The _v2 entries are gone,
 * so a .slo compiled before #55 fails to bind instead of losing its list.
 * ----------------------------------------------------------------------- */
void op_visibility_v3(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                      const float *du, const float *dv, const float *N, const float *time,
                      int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite);
void op_transmission_v3(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                        const float *du, const float *dv, const float *N, const float *time,
                        int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite);
void op_trace_f_v3(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                   const float *du, const float *dv, const float *N, const float *time,
                   int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite);
void op_trace_c_v3(float *dst, int sd, const float *P, int sP, const float *D, int sD,
                   const float *du, const float *dv, const float *N, const float *time,
                   int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite);

// comp()/MComp() (spec 017-jit-builtin-function-coverage, US1): pure indexed
// reads, no CShadingContext state needed. op_comp = vector form (Comp,
// "f=vf"); op_mcomp = matrix form (MComp, "f=mff"), column-major 4x4 via
// element(row,col) = row+col*4 (algebra.h; scriptFunctions.h's MCOMPEXP).
void op_comp(float *dst, int sd, const float *v, int sv, const float *idx, int si,
             int n, const int *tags);
void op_mcomp(float *dst, int sd, const float *m, int sm, const float *ridx, int sr,
              const float *cidx, int sc, int n, const int *tags);

// setcomp()/setmcomp() (spec 017-jit-builtin-function-coverage, US4):
// runtime-indexed writes, generalizing the fixed-index setxcomp/setycomp/
// setzcomp shape above. op_setcomp = vector form (SetComp, "o=Vff");
// op_setmcomp = matrix form (SetMComp, "o=Mfff"), same element(row,col)
// convention as op_mcomp. `v`/`m` double as both the value written AND
// the value read back afterward (write-in-place, matching setxcomp's
// shape) -- there is no separate destination.
void op_setcomp(float *v, int sv, const float *idx, int si, const float *val, int sf,
                int n, const int *tags);
void op_setmcomp(float *m, int sm, const float *ridx, int sr, const float *cidx, int sc,
                 const float *val, int sf, int n, const int *tags);

// rotate()/scale()/translate() matrix-builder overloads (spec 017-jit-
// builtin-function-coverage, US4): share the `helper(mtmp,...);
// mulmm(res,op1,mtmp);` shape (TRANSLATEEXP/ROTATEEXPR/SCALEEXPR,
// scriptFunctions.h). Only the matrix-transform overloads (Translatem
// "m=mp", Rotatem "m=mfv", Scalem "m=mp") -- NOT Rotatep ("p=pfpp",
// point-about-axis rotation), which is a separate, unscoped overload.
void op_translate(float *dst, int sd, const float *m, int sm, const float *p, int sp,
                  int n, const int *tags);
void op_scale(float *dst, int sd, const float *m, int sm, const float *p, int sp,
              int n, const int *tags);
void op_rotate(float *dst, int sd, const float *m, int sm, const float *angle, int sa,
               const float *axis, int sax, int n, const int *tags);
// rotate(Q, angle, P1, P2): the point form, Rotatep "p=pfpp" -- Q about the axis through P1 and P2 (GitHub #229).
void op_rotatep(float *dst, int sd, const float *q, int sq, const float *angle, int sa,
                const float *p1, int s1, const float *p2, int s2, int n, const int *tags);

// occlusion()/indirectdiffuse() (spec 017-jit-builtin-function-coverage,
// US1): point-cloud/irradiance-cache lookup trampolines. _v3 (GitHub #55)
// adds the optional parameter list, as for trace() above.
void op_occlusion_v3(float *dst, int sd, const float *P, int sP, const float *N, int sN,
                     const float *samples, int sSamples, const float *du, const float *dv,
                     int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite);
void op_indirectdiffuse_v3(float *dst, int sd, const float *P, int sP, const float *N, int sN,
                           const float *samples, int sSamples, const float *du, const float *dv,
                           int n, const int *tags, const char *const *names, void *const *values, const int *steps, const int *isVarying, int numPairs, uint32_t callSite);

// texture3d()/bake3d() (spec 017-jit-builtin-function-coverage, US5):
// point-cloud read/write trampolines. See shading.h for scoping notes.
void op_texture3d(float *dst, int sd, const char *const *name,
                  const float *P, int sP, const float *N, int sN,
                  const float *du, const float *dv, int n, const int *tags);
void op_bake3d(float *dst, int sd, const char *const *name, const char *const *channels,
              const float *P, int sP, const float *N, int sN,
              const float *du, const float *dv, int n, const int *tags);

// surface()/displacement()/atmosphere()/incident()/opposite()/attribute()/
// option()/rendererinfo() (spec 017-jit-builtin-function-coverage, US5):
// named-parameter query trampolines. `resultKind`: 1=float, 3=vector,
// 16=matrix, -1=string. The _v2 entries (GitHub #121) are emitted for an array destination only and add its size in
// bytes; the others bound the destination by its kind (a scalar's size).
void op_surface_param(float *dst, int sd, const char *const *name,
                      void *dest, int sDest, int n, const int *tags, int resultKind);
void op_surface_param_v2(float *dst, int sd, const char *const *name,
                         void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
void op_displacement_param(float *dst, int sd, const char *const *name,
                           void *dest, int sDest, int n, const int *tags, int resultKind);
void op_displacement_param_v2(float *dst, int sd, const char *const *name,
                              void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
void op_atmosphere_param(float *dst, int sd, const char *const *name,
                         void *dest, int sDest, int n, const int *tags, int resultKind);
void op_atmosphere_param_v2(float *dst, int sd, const char *const *name,
                            void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
void op_incident_param(float *dst, int sd, const char *const *name,
                       void *dest, int sDest, int n, const int *tags, int resultKind);
void op_incident_param_v2(float *dst, int sd, const char *const *name,
                          void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
void op_opposite_param(float *dst, int sd, const char *const *name,
                       void *dest, int sDest, int n, const int *tags, int resultKind);
void op_opposite_param_v2(float *dst, int sd, const char *const *name,
                          void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
void op_attribute_param(float *dst, int sd, const char *const *name,
                        void *dest, int sDest, int n, const int *tags, int resultKind);
void op_attribute_param_v2(float *dst, int sd, const char *const *name,
                           void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
void op_option_param(float *dst, int sd, const char *const *name,
                     void *dest, int sDest, int n, const int *tags, int resultKind);
void op_option_param_v2(float *dst, int sd, const char *const *name,
                        void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);
void op_rendererinfo_param(float *dst, int sd, const char *const *name,
                           void *dest, int sDest, int n, const int *tags, int resultKind);
void op_rendererinfo_param_v2(float *dst, int sd, const char *const *name,
                              void *dest, int sDest, int n, const int *tags, int resultKind, int destBytes);

// textureinfo() (spec 017-jit-builtin-function-coverage, US5). resultKind:
// 1=float (sDest-wide), 3=vector, 16=matrix, -1=string.
void op_textureinfo(float *dst, int sd, const char *const *name,
                    const char *const *query, void *dest, int sDest,
                    int n, const int *tags, int resultKind);

// Deriv() (spec 017-jit-builtin-function-coverage, US5).
void op_deriv_f(float *dst, int sd, const float *num, int sNum,
                const float *denom, int sDenom, int n, const int *tags);
void op_deriv_v(float *dst, int sd, const float *num, int sNum,
                const float *denom, int sDenom, int n, const int *tags);

// rayinfo()/raylabel()/raydepth() (spec 017-jit-builtin-function-coverage,
// US3).
void op_rayinfo(float *dst, int sd, const char *const *query, int sQuery,
                void *dest, int sDest, int n, const int *tags, int isStringDest);
void op_raylabel(char **dst, int sd, int n, const int *tags);
void op_raydepth(float *dst, int sd, int n, const int *tags);

// photonmap() (spec 017-jit-builtin-function-coverage, US3): both
// overloads share this trampoline -- the 3rd (N) argument is unused.
void op_photonmap(float *dst, int sd, const char *const *name,
                  const float *P, int sP, int n, const int *tags);

// shadername() -- both overloads (spec 017-jit-builtin-function-coverage,
// US5). No-arg form ("s="): op_shadername. One-string-arg form ("s=s"):
// op_shadername_s.
void op_shadername(char **dst, int sd, int n, const int *tags);
void op_shadername_s(char **dst, int sd, const char *const *type, int sType,
                     int n, const int *tags);

// concat() (spec 017-jit-builtin-function-coverage, US4): N-ary string
// concatenation, delegating to CShadingContext::jitConcat -- unlike a
// plain free function, it needs threadMemory for its result allocation.
// `operands`/`strides` are parallel arrays of `numOperands` entries.
void op_concat(char **dst, int sd, const char *const *const *operands,
               const int *strides, int numOperands, int n, const int *tags);

// format() (spec 017-jit-builtin-function-coverage, US4): %f/%d/%c/%n/
// %p/%s/%m token-scanning, delegating to CShadingContext::jitFormat for
// the same threadMemory reason as concat. `operands[k]` is each trailing
// value operand's already-type-resolved pointer (via the JIT emitter's
// generic getVar()); `jitFormat` reinterprets it based on which
// specifier character is actually encountered.
void op_format(char **dst, int sd, const char *const *fmt, int sf,
               void *const *operands, const int *strides, int numOperands,
               int n, const int *tags);

// printf() (GitHub #11): same token-scanning as op_format, delegating to
// CShadingContext::jitPrintf. Pure side effect (stdout) -- no dst/result,
// unlike format().
void op_printf(const char *const *fmt, int sf, void *const *operands,
               const int *strides, int numOperands, int n, const int *tags);

// clearlighting() / debug() (spec 017-jit-builtin-function-coverage, US5).
// Both are pure side-effect calls -- no dst, no result.
void op_clearlighting();
void op_debug(int n, const int *tags);

// DSO shadeop call (spec 038): the JIT form of the interpreter's DSO / DSO_VOID dispatcher rows
// (scriptFunctions.h, DSOEXEC / DSOVOIDEXEC). `slotEntry` is the CDSO the loader bound into the module's slot
// array; `argv` holds argc + 1 pointers: [0] the destination of a value-returning operand (unused when `isVoid`),
// then the argc operands; `steps` holds the matching per-vertex byte sizes (0 for a uniform operand). `inInit` is 1
// in the shader's init function, which runs on one thread with the shared init data (thread index 0). With n == 1
// and no tags the operand runs once; otherwise once per active vertex, every pointer advancing by its step.
void op_dso_call(void *slotEntry, int isVoid, int inInit, int argc, void **argv, const int *steps, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Spline interpolation (Catmull-Rom, default basis, no basis-string variant)
 * knots[] is an array of numKnots float* pointers; all stride 3 for color,
 * stride 1 for float.
 * ----------------------------------------------------------------------- */
void op_spline_c(float *dst, int sd, const float *t, int st, int numKnots, float **knots, int n, const int *tags);
void op_spline_f(float *dst, int sd, const float *t, int st, int numKnots, float **knots, int n, const int *tags);

/* -----------------------------------------------------------------------
 * Array element access (array move ops)
 * One wrapper per element type serves both the plain opcode (ffroma/
 * vfroma/mfroma/sfroma) and its uniform-array/varying-index sibling
 * (uffroma/uvfroma/umfroma/usfroma): mirrors the interpreter's
 * ARRAY_UPDATE vs UARRAY_UPDATE macros, which differ only in whether the
 * array and index operands advance per vertex or stay fixed at the first
 * vertex's value. Callers pass the real per-vertex arrStride/idxStride for
 * the plain opcode, or 0 for both to hold the operand fixed (U-prefixed).
 * There is no U-prefixed write variant, but every operand — including
 * idx/val — still needs its real stride threaded through (0 for a
 * uniform/literal operand). The interpreter's dispatch loop never runs a
 * compile-time-uniform instruction more than once (see execute.cpp's
 * DEFOPCODE `code->uniform` fast path), so ARRAY_UPDATE's hardcoded
 * per-vertex advance is only ever reached for genuinely-varying
 * instructions and is safe as a fixed constant there. The JIT has no
 * equivalent single-shot path — it always calls these n=numVerts times —
 * so a uniform/literal idx or val (a single-element allocation) must be
 * re-read via a real stride of 0, exactly like every other array-op
 * operand, or the fixed advance walks past it.
 * ----------------------------------------------------------------------- */
void op_ffroma(float *dst, int sd, const float *arr, int arrStride, const float *idx, int idxStride, int n, const int *tags);
void op_vfroma(float *dst, int sd, const float *arr, int arrStride, const float *idx, int idxStride, int n, const int *tags);
void op_mfroma(float *dst, int sd, const float *arr, int arrStride, const float *idx, int idxStride, int n, const int *tags);
void op_sfroma(char **dst, int sd, const char *const *arr, int arrStride, const float *idx, int idxStride, int n, const int *tags);

void op_ftoa(float *arr, int arrStride, const float *idx, int idxStride, const float *val, int valStride, int n, const int *tags);
void op_vtoa(float *arr, int arrStride, const float *idx, int idxStride, const float *val, int valStride, int n, const int *tags);
void op_mtoa(float *arr, int arrStride, const float *idx, int idxStride, const float *val, int valStride, int n, const int *tags);
void op_stoa(char **arr, int arrStride, const float *idx, int idxStride, const char *const *val, int valStride, int n, const int *tags);

#ifdef __cplusplus
}

/* Supplies the shader-space from/to matrices to op_pfrom / op_ptransform
 * during JIT init execution.  Called by CRendererContext::init() before and
 * after jitInitEntry when libshader::activeContext() is not yet set.
 * Pass (nullptr, nullptr) to clear after jitInitEntry returns. */
void jitSetInitXform(const float *fromMat, const float *toMat);

/* Resolves any other named space during JIT init execution (GitHub #123), the
 * way the interpreter's init section does. Installed by CRendererContext::init()
 * around jitInitEntry and cleared with nullptr afterwards; Shading only calls it.
 * Returns false for an unknown name (the conversion is then the identity). */
using TJitInitCoordinateResolver = bool (*)(const char *name, const float *&from, const float *&to);
void jitSetInitCoordinateResolver(TJitInitCoordinateResolver resolver);

/* The strings a bind-time init computes (GitHub #192): concat(), format() and shadername() have no shading
 * context to allocate from or to ask, and the strings must outlive the arena region bind() runs the init in.
 * The backend installs the shader's name and a function that stores a copy of a string for the life of the
 * instance around jitInitEntry, and clears it with nullptr afterwards. */
struct TJitInitBinding {
        const char *shaderName;                                  // shadername()
        const char *(*keepString)(void *state, const char *str); // a copy that lives as long as the instance
        void *state;                                             // handed to keepString
};
void jitSetInitBinding(const TJitInitBinding *binding);

namespace libshader {
    // concat() and format() for every point of a batch, each result stored through `keep` (the context's arena while
    // shading, the instance's own strings at bind time). The bodies of CShadingContext::jitConcat/jitFormat.
    using TKeepString = const char *(*)(void *state, const char *str);
    void concatStrings(char **dst, int sd, const char *const *const *operands, const int *strides, int numOperands, int n,
                       const int *tags, TKeepString keep, void *state);
    void formatStrings(char **dst, int sd, const char *const *fmt, int sf, void *const *operands, const int *strides, int n,
                       const int *tags, TKeepString keep, void *state);
} // namespace libshader

#endif

#endif /* RI_RSLOPS_H */
