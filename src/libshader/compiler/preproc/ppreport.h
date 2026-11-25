/**
 * Project: openRender
 *
 * File: preproc/ppreport.h
 *
 * Description:
 *   The preprocessor's interface to the rest of the compiler library (spec 043): the message kinds, the report hook, and the
 *   entry points ppRun/ppReset. Plain C, free of pp.h's macros, so a C++ file can include it. Internal: not installed.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLCOMPILE_PPREPORT_H
#define RSLCOMPILE_PPREPORT_H

#include <stdio.h>

#define PPK_ERROR 0   /* non_fatal(): "<file>(<line>) Error: ..."                            */
#define PPK_WARNING 1 /* warning(): "<file>(<line>) Warning: ..."                            */
#define PPK_FATAL 2   /* fatal(): "FATAL: ..."                                               */
#define PPK_USAGE 3   /* a bad option or the usage text                                      */
#define PPK_MESSAGE 4 /* "#pragma message": "<file>(<line>): MESSAGE: ..." (stdout)          */

#ifdef __cplusplus
extern "C" {
#endif

/* message: the message alone; text: the whole line the preprocessor printed, without its newline */
typedef void (*PPReportFn)(void *user, int kind, const char *file, unsigned line, const char *message, const char *text);

void ppSetReportHook(PPReportFn hook, void *user);

/* Runs the preprocessor on inFile into outFile with the argv-style options of preprocess(); a fatal error returns instead of
 * ending the process. Returns 0 when the run completed (errors may have been counted), or the exit status the preprocessor ended
 * it with (1). Releases everything the run held. The preprocessor keeps global state: one run at a time. */
int ppRun(char *inFile, FILE *outFile, int argc, char **argv, int *errors, int *warnings);

#ifdef __cplusplus
}
#endif

#endif
