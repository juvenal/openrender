/**
 * Project: openRender
 *
 * File: passes/irOutputs.h
 *
 * Description:
 *   irOperandOutputs(): the variables an IR instruction writes through an operand.
 *
 *   A builtin that fills a variable it is handed (the destination of lightsource(), the value
 *   operands of gather(), occlusion() and indirectdiffuse()) writes it as a call argument and not as
 *   the instruction's result, so a pass that reads only IRInstr::result cannot see the write.
 *   Uniform lifting, constant folding, common-subexpression elimination and loop-invariant hoisting
 *   all ask this one function (spec 059, FR-016, FR-022, research R10), so they agree on what an
 *   instruction defines.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef OSHADER_PASSES_IROUTPUTS_H
#define OSHADER_PASSES_IROUTPUTS_H

#include "../ir.h"
#include <string>
#include <vector>

// The tokens `instr` writes through an operand (never its result), in operand order:
//   - the message builtins (surface, displacement, atmosphere, incident, opposite, attribute, option,
//     rendererinfo, textureinfo, lightsource): the last operand, when there is more than one;
//   - gatherHeader: operands 6, 8, ... (the value of each "name:X", value pair);
//   - occlusion, indirectdiffuse, texture3d: operands 4, 6, ... (the value of each name, value pair);
//   - a builtin with no return value (an "o=" prototype: only fresnel() has any): the operands whose
//     prototype character is upper case (Kr, Kt and, in the 7-argument form, R and T).
// Some of these are only read (a "maxdist"-style parameter): listing them is conservative.
std::vector<std::string> irOperandOutputs(const IRInstr &instr);

// True when `instr` READS the variable in its result slot. A builtin with no return value (an "o=" prototype:
// fresnel(), debug(), printf()) keeps its first argument there, so a pass that counts only `operands` as uses
// takes the argument for a dead write. False for an upper-case first argument (setcomp() fills it: the slot is
// the instruction's own definition) and for every instruction that really has a result (GitHub #403, and #14).
bool irResultIsRead(const IRInstr &instr);

#endif // OSHADER_PASSES_IROUTPUTS_H
