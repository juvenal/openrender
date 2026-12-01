/**
 * Project: openRender
 *
 * File: geometryHost.cpp
 *
 * Description:
 *   Registration hook for the Geometry host (spec 021).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "geometryHost.h"

#include <atomic>
#include <cstring>

#include "common/global.h"
#include "common/os.h"

static std::atomic<CGeometryHost *> installedHost{nullptr};

void setGeometryHost(CGeometryHost *host) {
    installedHost.store(host, std::memory_order_release);
}

CGeometryHost *geometryHost() {
    return installedHost.load(std::memory_order_acquire);
}

int geometryLocateTextureFile(char *result, const char *name) {
    if (CGeometryHost *host = geometryHost())
        return host->locateTextureFile(result, name);

    // No renderer: no search path, no network and no temporary directory to look in
    if (strlen(name) >= (size_t)OS_MAX_PATH_LENGTH || !osFileExists(name))
        return FALSE;
    strcpy(result, name);
    return TRUE;
}
