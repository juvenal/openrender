/**
 * tests/rsl2/dso/struct_op.c
 *
 * Spec 044, Phase 7 (FR-037, S10, #415): a shader DSO module (shadeop 1.1.0, strict C17) for Rsl2_Malformed_dso_struct. It has two operands:
 *   float struct_op(float, float)   a valid operand of basic types (the sum of its arguments): a whole struct passed to it is an error, a member passed to it is not
 *   float struct_vec(Vec)           a prototype that names a struct type: the declaration parser of libRIBShadeop knows only the eight basic type words, so the declaration is
 *                                   rejected and the operand is never registered (src/shadeop is not part of 044)
 * One table per operand, as every fixture of tests/plugins/shadeop has: a scan for an operand opens the module by the name of its table.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "shadeop.h"

SHADEOP_DECLARE_VERSION()

SHADEOP_TABLE(struct_op) = {{"float struct_op(float, float)", "", ""}, {"", "", ""}};

SHADEOP(struct_op) {
    (void)initdata;
    (void)argc;
    *(float *)argv[0] = *(float *)argv[1] + *(float *)argv[2];
}

SHADEOP_TABLE(struct_vec) = {{"float struct_vec(Vec)", "", ""}, {"", "", ""}};

SHADEOP(struct_vec) {
    (void)initdata;
    (void)argc;
    (void)argv;
}
