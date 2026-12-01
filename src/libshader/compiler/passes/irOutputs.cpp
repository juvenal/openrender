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

std::vector<std::string> irOperandOutputs(const IRInstr &instr) {
    std::vector<std::string> out;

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

    size_t first;
    if (instr.opcode == "gatherHeader")
        first = 6;
    else if (instr.opcode == "occlusion" || instr.opcode == "indirectdiffuse")
        first = 4;
    else
        return out;

    for (size_t i = first; i < instr.operands.size(); i += 2)
        out.push_back(instr.operands[i].token);
    return out;
}
