/**
 * Project: openRender
 *
 * File: display_fixture.c
 *
 * Description:
 *   Spec 067 (T057), the test-double display of the exit status, cancellation and stream tests. Its behaviour is chosen by a Display
 *   parameter, `string behaviour`, so that "a frame is in progress" never depends on the speed of the machine:
 *
 *     (none), "ok"   starts, takes every tile and writes nothing
 *     "fail"         `start` fails, so the display fails: a frame whose every display fails ends with status 255
 *
 *   Phase 5 adds `slow` and `hold` (it creates a file named by a second parameter at its first tile and holds the frame open until another
 *   named file appears).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include <string.h>

#include "dsply.h"

OR_DISPLAY_DECLARE_VERSION()

static OrStatus displayStart(OrDisplayContext *ctx, const OrDisplayInfo *info, void **instance) {
    const char *behaviour = (const char *)orDisplayFindParameter(info, "behaviour", OR_DISPLAY_PARAM_STRING, 1);
    (void)ctx;
    *instance = NULL;
    if (behaviour != NULL && strcmp(behaviour, "fail") == 0)
        return OR_STATUS_ERROR;
    return OR_STATUS_OK;
}

static OrStatus displayData(OrDisplayContext *ctx, void *instance, int x, int y, int width, int height, float *pixels) {
    (void)ctx;
    (void)instance;
    (void)x;
    (void)y;
    (void)width;
    (void)height;
    (void)pixels;
    return OR_STATUS_OK;
}

static void displayFinish(OrDisplayContext *ctx, void *instance) {
    (void)ctx;
    (void)instance;
}

static const OrDisplayPlugin g_plugin = {{(uint32_t)sizeof(OrDisplayPlugin), OR_DISPLAY_ABI_VERSION}, displayStart, displayData, displayFinish};

const OrDisplayPlugin *orDisplayPlugin(const OrHostInfo *host) {
    (void)host;
    return &g_plugin;
}
