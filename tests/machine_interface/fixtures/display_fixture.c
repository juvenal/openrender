/**
 * Project: openRender
 *
 * File: display_fixture.c
 *
 * Description:
 *   Spec 067 (T057, T072), the test-double display of the exit status, cancellation and stream tests. Its behaviour is chosen by a Display
 *   parameter, `string behaviour`, so that "a frame is in progress" never depends on the speed of the machine:
 *
 *     (none), "ok"   starts, takes every tile and writes nothing
 *     "fail"         `start` fails, so the display fails: a frame whose every display fails ends with status 255
 *     "faildata"     `start` succeeds and the first `data` call fails, so the display is disabled in the middle of the frame (a frame whose
 *                    only display does this ends with status 255: the second text of the error, "every display failed, the image is not complete")
 *     "slow"         takes every tile, each one `int delay` milliseconds (default 20), so a frame of many buckets lasts long enough for a
 *                    signal to arrive while buckets are left
 *     "hold"         takes tiles at once until the tile numbered `int tiles` (default 1), then holds the frame open (its `data` call does
 *                    not return) until the file named by `string release` exists, or for 20 seconds
 *
 *   Three more parameters apply to "ok", "slow" and "hold":
 *     string started   a file the display creates when it has received `int tiles` tiles (default 1): the test waits for it and sends
 *                      its signal then, instead of after a sleep
 *     string release   ("hold" only) the file the test creates to let the frame go on
 *     string finished  a file the display creates in `finish`: a frame that was cancelled still finishes every display it started
 *
 *   All the files are created in the process's working directory (or as written: the name is used as given).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
// strict C17 hides nanosleep (POSIX) on glibc: ask for POSIX 2008 before the first include
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "dsply.h"

OR_DISPLAY_DECLARE_VERSION()

typedef struct {
        int behaviour; // 0 ok, 1 slow, 2 hold, 3 faildata
        int delayMs;
        int tiles; // the tile that creates `started` (1 based)
        int received;
        char started[1024];
        char release[1024];
        char finished[1024];
} SFixture;

static void sleepMs(int ms) {
    struct timespec t;
    t.tv_sec = ms / 1000;
    t.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&t, NULL);
}

static void touch(const char *path) {
    if (path[0] != '\0') {
        FILE *f = fopen(path, "w");
        if (f != NULL)
            fclose(f);
    }
}

// the `finished` file holds the number of tiles the display received: a cancelled frame is shown by a count below the frame's number of tiles
static void writeCount(const char *path, int count) {
    if (path[0] != '\0') {
        FILE *f = fopen(path, "w");
        if (f != NULL) {
            fprintf(f, "%d\n", count);
            fclose(f);
        }
    }
}

static int fileExists(const char *path) {
    FILE *f = fopen(path, "r");
    if (f == NULL)
        return 0;
    fclose(f);
    return 1;
}

static void copyString(char *to, const char *from) {
    to[0] = '\0';
    if (from != NULL && strlen(from) < 1024)
        strcpy(to, from);
}

static OrStatus displayStart(OrDisplayContext *ctx, const OrDisplayInfo *info, void **instance) {
    const char *behaviour = (const char *)orDisplayFindParameter(info, "behaviour", OR_DISPLAY_PARAM_STRING, 1);
    const int *tiles = (const int *)orDisplayFindParameter(info, "tiles", OR_DISPLAY_PARAM_INTEGER, 1);
    const int *delay = (const int *)orDisplayFindParameter(info, "delay", OR_DISPLAY_PARAM_INTEGER, 1);
    SFixture *fixture;
    (void)ctx;
    *instance = NULL;
    if (behaviour != NULL && strcmp(behaviour, "fail") == 0)
        return OR_STATUS_ERROR;
    fixture = (SFixture *)calloc(1, sizeof(SFixture));
    if (fixture == NULL)
        return OR_STATUS_ERROR;
    if (behaviour != NULL) {
        if (strcmp(behaviour, "slow") == 0)
            fixture->behaviour = 1;
        else if (strcmp(behaviour, "hold") == 0)
            fixture->behaviour = 2;
        else if (strcmp(behaviour, "faildata") == 0)
            fixture->behaviour = 3;
    }
    fixture->delayMs = delay != NULL ? delay[0] : 20;
    fixture->tiles = tiles != NULL && tiles[0] > 0 ? tiles[0] : 1;
    copyString(fixture->started, (const char *)orDisplayFindParameter(info, "started", OR_DISPLAY_PARAM_STRING, 1));
    copyString(fixture->release, (const char *)orDisplayFindParameter(info, "release", OR_DISPLAY_PARAM_STRING, 1));
    copyString(fixture->finished, (const char *)orDisplayFindParameter(info, "finished", OR_DISPLAY_PARAM_STRING, 1));
    *instance = fixture;
    return OR_STATUS_OK;
}

static OrStatus displayData(OrDisplayContext *ctx, void *instance, int x, int y, int width, int height, float *pixels) {
    SFixture *fixture = (SFixture *)instance;
    int received;
    (void)ctx;
    (void)x;
    (void)y;
    (void)width;
    (void)height;
    (void)pixels;
    if (fixture == NULL)
        return OR_STATUS_OK;
    received = __atomic_add_fetch(&fixture->received, 1, __ATOMIC_SEQ_CST);
    if (fixture->behaviour == 3)
        return OR_STATUS_ERROR;
    if (received == fixture->tiles)
        touch(fixture->started);
    if (fixture->behaviour == 1)
        sleepMs(fixture->delayMs);
    else if (fixture->behaviour == 2 && received == fixture->tiles) {
        int waited;
        for (waited = 0; waited < 10000 && !fileExists(fixture->release); waited++)
            sleepMs(2);
    }
    return OR_STATUS_OK;
}

static void displayFinish(OrDisplayContext *ctx, void *instance) {
    SFixture *fixture = (SFixture *)instance;
    (void)ctx;
    if (fixture != NULL) {
        writeCount(fixture->finished, __atomic_load_n(&fixture->received, __ATOMIC_SEQ_CST));
        free(fixture);
    }
}

static const OrDisplayPlugin g_plugin = {{(uint32_t)sizeof(OrDisplayPlugin), OR_DISPLAY_ABI_VERSION}, displayStart, displayData, displayFinish};

const OrDisplayPlugin *orDisplayPlugin(const OrHostInfo *host) {
    (void)host;
    return &g_plugin;
}
