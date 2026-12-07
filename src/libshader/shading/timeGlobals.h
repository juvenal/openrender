/**
 * Project: openRender
 *
 * File: timeGlobals.h
 *
 * Description:
 *   Spec 060 (US5): which of a shader's time bits are a read of the globals `time`, `dtime` or `dPdtime`, and not the
 *   time a builtin's ray carries. `CShader::timeGlobals` holds them; the frame is "static for shading" when no bound
 *   shader reads one (render/rendererFrame.cpp). The `.rslo` loader fills it from the global operands it resolves; a
 *   `.slo` module records it in the named metadata `openrender.shader.timeglobals` (format 2.2.0), and this file holds
 *   the rule for a module without the node, which is a function of its inputs so a test can run it on all of them.
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef TIMEGLOBALS_H
#define TIMEGLOBALS_H

#include "common/rendererc.h"

namespace libshader {

// The three bits of `usedParameters` that a global read sets
constexpr unsigned int kTimeGlobalBits = PARAMETER_TIME | PARAMETER_DTIME | PARAMETER_DPDTIME;

// The time globals of a `.slo` module.
//   hasNode / nodeMask   the module has the node `openrender.shader.timeglobals` and its value: exact, only its time bits count
//   storedMask           the module's `usedParameters`
//   declaresTimeBuiltin  the module declares one of op_shadow*, op_environment*, op_transmission*, op_visibility*
// With no node (a module written before the node existed) the stored mask cannot tell a global read from a builtin's
// row: a module that declares none of the four builtins can only have got its time bits from a global, so they are an
// explicit read; one that declares one is taken as not reading (the builtin's row is the likely source).
inline unsigned int sloTimeGlobals(bool hasNode, unsigned int nodeMask, unsigned int storedMask, bool declaresTimeBuiltin) {
    if (hasNode)
        return nodeMask & kTimeGlobalBits;
    if (declaresTimeBuiltin)
        return 0;
    return storedMask & kTimeGlobalBits;
}

} // namespace libshader

#endif
