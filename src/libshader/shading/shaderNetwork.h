/**
 * Project: openRender
 *
 * File: shaderNetwork.h
 *
 * Description:
 *   The network of a shader group (spec 034, data-model.md CShaderNetwork, SEdge, SConnection; contracts/shader-group.md). A network is the layers a
 *   group runs before its terminal (pattern nodes, in dependency order, each once) and the connections between them: immutable after construction and
 *   shared across threads (two threads may run one group at once: nothing per batch is stored here). Also the fixed standard-global table of R3, which
 *   gives a node a private copy of every global it could write.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef SHADERNETWORK_H
#define SHADERNETWORK_H

#include <vector>

#include "common/variable.h"

class CShaderInstance;
class CRendererServices;

namespace openrender::shading {

    // SConnection::destLayer of a connection that feeds the group's terminal
    constexpr int kTerminal = -1;

    // One global a node may write: the renderer's own declaration of VARIABLE_<variable> (its container and floats per item), copied before each node
    // runs and swapped into the composite varying table (R3)
    struct SStandardGlobal {
            int variable;
            bool uniform;
            int numFloats;
    };

    // The globals VARIABLE_P to VARIABLE_DPDTIME as `services` declares them, computed once per process. The list does not depend on a node's usedParameters
    // and covers every global the compiler lets a surface shader name (Network_Isolation_GlobalList)
    const std::vector<SStandardGlobal> &standardGlobals(const CRendererServices &services);

    // The persistent form of a connection: endpoints are instances, so a group that joins another group's network copies them as they are
    struct SEdge {
            enum class Pair { Exact,
                              ColorPointLike };

            const CShaderInstance *source; // the node layer whose output is read
            const CVariable *output;       // the output in source's parameter list
            const CShaderInstance *dest;   // the layer whose parameter is fed: a node, or the group's terminal
            const CVariable *parameter;    // the parameter in dest's parameter list
            Pair pair;                     // the floats are copied as they are in both cases; kept for diagnostics and tests

            bool operator==(const SEdge &o) const { return source == o.source && output == o.output && dest == o.dest && parameter == o.parameter; }
    };

    // The run form of a connection, resolved against one network's own layers
    struct SConnection {
            int sourceLayer; // index into the network's layers
            int sourceEntry; // the output's entry in the source layer's frame
            bool sourceUniform;
            int destLayer; // index into the layers, or kTerminal
            int destEntry; // the parameter's entry in the destination frame
            bool destUniform;
            int numFloats; // per item: 1 (float), 3 (colour and point-like), 16 (matrix)
    };

    class CShaderNetwork {
        public:
            // `layers` are in dependency order, each once; the network takes one reference of each (released with it). `terminal` is identity only: the
            // instance the network feeds, or nullptr for a Bxdf's network
            CShaderNetwork(const CShaderInstance *terminal, std::vector<CShaderInstance *> layers, std::vector<SEdge> edges);
            ~CShaderNetwork();
            CShaderNetwork(const CShaderNetwork &) = delete;
            CShaderNetwork &operator=(const CShaderNetwork &) = delete;

            const CShaderInstance *terminal;
            std::vector<CShaderInstance *> layers;
            std::vector<SEdge> edges;
            std::vector<SConnection> connections;
            unsigned int usedParameters; // OR of requiredParameters() over the layers
            unsigned int timeGlobals;    // OR of timeGlobals() over the layers (spec 060: the time bits a node reads as globals)
    };

} // namespace openrender::shading

#endif
