/**
 * Project: openRender
 *
 * File: bxdfInstance.h
 *
 * Description:
 *   The Bxdf a `Bxdf` statement binds (spec 035, contracts/bxdf.md "Instance"): a table, the data its `create` made, the statement's handle,
 *   and the substitute surface of the interim rule IR-026 (A'). It lives in the attributes' bxdf slot as a CShaderGroupRefTarget and is
 *   never a CShaderInstance, so nothing may read the bxdf slot through shaderInstanceOf(): that is a static_cast and would turn this object
 *   into a shader. Use bxdfInstanceOf(), a checked cast that answers nullptr for anything else (a State double, an RSL instance an old
 *   test binds): a foreign object in the slot never selects the Bxdf path.
 *
 *   A Bxdf takes no instance key and no shader ordinal: it draws nothing (FR-016).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef BXDFINSTANCE_H
#define BXDFINSTANCE_H

#include <memory>
#include <string>
#include <vector>

#include "bxdfAbi.h"
#include "ri/state/stateHandles.h"

namespace openrender::shading {

    class CShaderNetwork; // libshader/shading/shaderNetwork.h

    // A connected parameter of a Bxdf (spec 034, data-model.md SBxdfConnection): the table parameter, where its value comes from in the Bxdf's network, and what
    // the host does to it per point
    struct SBxdfConnection {
            int param;       // the table parameter index
            int sourceLayer; // index into the Bxdf's own network's layers
            int sourceEntry; // the output's entry in the source layer's frame
            bool sourceUniform;
            int numFloats;       // 1 (float) or 3 (colour, or a point-like output into a colour)
            bool exclusiveMin;   // the table's connectable[param] == 2: a value at or below minValue becomes nextafterf(minValue, +inf)
            std::string warnKey; // the per-frame warning key of an out-of-range value
    };

    class CBxdfInstance final : public CShaderGroupRefTarget {
        public:
            // Takes the table's data (`create`'s result); `destroy` runs when the last reference goes
            CBxdfInstance(const OrBxdfTable *table, OrBxdfData *data, const char *handle);
            ~CBxdfInstance() override;
            CBxdfInstance(const CBxdfInstance &) = delete;
            CBxdfInstance &operator=(const CBxdfInstance &) = delete;

            const OrBxdfTable *table;
            OrBxdfData *data;
            std::string handle;
            // A' (Q-R1, RISpec 3.2 section 4.2.4): the defaultsurface RiWorldBegin bound (set at bind, or lazily by RiWorldBegin for a Bxdf bound
            // earlier), or empty for the built-in no-shader path. Never a user-bound Surface.
            ShaderGroupRef substituteSurface;

            // Spec 034: set only for a statement with references (null and empty otherwise: nothing below is used and `build` runs as it always did). The network
            // is the nodes the connections read; `numbers`, `strings`, `stringPointers` and `values` are the statement's own copies of what create was given (the
            // RIB parser's arena is rewound after every statement, gotcha 40), none resized after construction so the pointers in `values` stay valid
            std::shared_ptr<const CShaderNetwork> network;
            std::vector<SBxdfConnection> connections;
            std::vector<float> numbers;               // 3 floats per table parameter
            std::vector<std::string> strings;         // one per table parameter
            std::vector<const char *> stringPointers; // strings[p].c_str(): a string parameter's value is the address of this
            std::vector<const void *> values;         // one per parameter, pointing into numbers or stringPointers
    };

    // Checked: nullptr for an empty handle and for any object that is not a CBxdfInstance. Never use shaderInstanceOf(attributes.bxdf()).
    CBxdfInstance *bxdfInstanceOf(const ShaderGroupRef &ref);

} // namespace openrender::shading

#endif
