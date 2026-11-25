/**
 * Project: openRender
 *
 * File: passes/passManager.cpp
 *
 * Description:
 *   CPassManager implementation.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "passManager.h"
#include <cstdio>

void CPassManager::addPass(std::unique_ptr<CIRPass> pass) {
    passes_.push_back(std::move(pass));
}

void CPassManager::run(IRModule &mod, bool dumpIR) {
    auto trace = [this](const std::string &line) {
        if (traceSink_) // with none the trace is dropped: the library writes to no process stream (FR-017)
            traceSink_(line);
    };
    for (auto &pass : passes_) {
        if (dumpIR)
            trace(std::string("[IR] Running pass: ") + pass->name());
        const bool changed = pass->run(mod);
        if (dumpIR && changed)
            trace(std::string("[IR] Pass ") + pass->name() + " modified the module.");
    }
}
