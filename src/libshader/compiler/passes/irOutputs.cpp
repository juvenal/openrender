/**
 * Project: openRender
 *
 * File: passes/irOutputs.cpp
 *
 * Description:
 *   irOperandOutputs(): see irOutputs.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "irOutputs.h"

namespace {
    bool isMessageBuiltin(const std::string &opcode) {
        static const char *const names[] = {"surface", "displacement", "atmosphere", "incident", "opposite", "attribute", "option", "rendererinfo", "textureinfo", "lightsource"};
        for (const char *n : names)
            if (opcode == n)
                return true;
        return false;
    }
} // namespace

namespace {
    // Spec 044 (Phase 9): the instructions that keep the array they change in the result slot and also depend on what it holds: push, resize, reserve and a store
    // (a resizable array's, rapush/raresize/rareserve/rastore, and a fixed array's chkstore) read its header or its other elements
    bool changesArrayInPlace(const std::string &opcode) {
        return opcode.compare(0, 6, "rapush") == 0 || opcode == "raresize" || opcode.compare(0, 11, "raresizedef") == 0 || opcode == "rareserve" || opcode.compare(0, 7, "rastore") == 0 || opcode.compare(0, 8, "chkstore") == 0;
    }
} // namespace

bool irResultIsRead(const IRInstr &instr) {
    if (instr.hasResult() && changesArrayInPlace(instr.opcode))
        return true;
    // proto is "o=" and then one character per argument, the first argument's included; a lower-case character is
    // an input. An upper-case first argument is written as well (setcomp's vector), and that write is the
    // instruction's own definition of its result, which every pass already sees.
    return instr.hasResult() && instr.proto.size() > 2 && instr.proto[0] == 'o' && instr.proto[1] == '=' &&
           instr.proto[2] >= 'a' && instr.proto[2] <= 'z';
}

std::vector<std::string> irOperandOutputs(const IRInstr &instr) {
    std::vector<std::string> out;

    // A builtin with no return value ("o=" prototype) keeps its first argument in the result slot, so operands[i]
    // is the prototype's argument i + 1, and an upper-case character marks a variable the call fills. Only
    // fresnel() has such outputs among the operands today (Kr and Kt, and R and T in the 7-argument form): the
    // compiler wrote them as an ordinary call argument and the passes believed they were unchanged (GitHub #403).
    // Upper case means an output only here: in a prototype with a return value it also marks a uniform string.
    if (instr.hasResult() && instr.proto.size() > 2 && instr.proto[0] == 'o' && instr.proto[1] == '=') {
        for (size_t i = 0; i < instr.operands.size() && 3 + i < instr.proto.size(); ++i) {
            const char c = instr.proto[3 + i];
            if (c >= 'A' && c <= 'Z')
                out.push_back(instr.operands[i].token);
        }
        return out;
    }

    // Spec 044 (Phase 9): pop(a), `rapop dest a`, writes the array it is given: its destination is the result, the array is an operand the instruction changes (the other
    // instructions that change a resizable array, push, resize, reserve, a store and a copy, name it in the result slot, which every pass sees as a write)
    if (instr.opcode.compare(0, 5, "rapop") == 0) {
        if (!instr.operands.empty())
            out.push_back(instr.operands[0].token);
        return out;
    }

    // The first value of the (name, value) list: operands =
    //   gatherHeader:              [category, P, N, sampleCone, samples, name0, value0, ...]
    //   occlusion/indirectdiffuse: [P, N, samples, name0, value0, ...]
    // occlusion()/indirectdiffuse() write a channel output (any name that is not one of their
    // parameters, e.g. "environmentdir") the same way: never as an IRInstr result. The values that are
    // parameters are only read, so listing them too costs nothing but a lifted uniform. Without this a
    // channel output initialized from a constant was promoted to uniform, and the JIT then bound it as a
    // uniform value rather than as a channel (GitHub #55).
    // The message-passing builtins write their output operand, the last one ([name, dest] and
    // textureinfo's [texture, data, dest]), as a call argument and not as an IRInstr result, and the
    // value may be a varying output parameter of the other shader: a destination initialized from a
    // constant was promoted to uniform, and the parameter was then refused as a varying value into a
    // uniform variable (GitHub #115 for lightsource(), GitHub #209 for the others).
    if (isMessageBuiltin(instr.opcode)) {
        if (instr.operands.size() > 1)
            out.push_back(instr.operands.back().token);
        return out;
    }

    // texture3d(name, P, N, "channel", value, ...): the value of a pair that names a channel is written the same
    // way (GitHub #403: a constant given to it before the call was reused after it). The pairs that are
    // parameters ("interpolate", ...) are only read; listing them is conservative.
    size_t first;
    if (instr.opcode == "gatherHeader")
        first = 6;
    else if (instr.opcode == "texture3d")
        first = 4;
    else if (instr.opcode == "occlusion" || instr.opcode == "indirectdiffuse")
        first = 4;
    else
        return out;

    for (size_t i = first; i < instr.operands.size(); i += 2)
        out.push_back(instr.operands[i].token);
    return out;
}
