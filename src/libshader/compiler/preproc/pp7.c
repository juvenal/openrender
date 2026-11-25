/**
 * Project: openRender
 *
 * File: pp7.c
 *
 * Description:
 *   This file implements the functionality for pp7.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

/************************************************************************/
/*									*/
/*	File:	pp7.c							*/
/*									*/
/*	Error message routines.						*/
/*									*/
/*	Written by:							*/
/*			Gary Oliver					*/
/*			3420 NW Elmwood Dr.				*/
/*			PO Box 826					*/
/*			Corvallis, Oregon 97339				*/
/*			(503)758-5549					*/
/*	Maintained by:							*/
/*			Kirk Bailey					*/
/*			Logical Systems					*/
/*			P.O. Box 1702					*/
/*			Corvallis, OR 97339				*/
/*			(503)753-9051					*/
/*									*/
/*	This program is hereby placed in the public domain.  In		*/
/*	contrast to other claims of "public domain", this means no	*/
/*	copyright is claimed and you may do anything you like with PP,	*/
/*	including selling it!  As a gesture of courtesy, please retain	*/
/*	the authorship information in the source code and		*/
/*	documentation.							*/
/*									*/
/*	Functions contained within this module:				*/
/*									*/
/*		end_of_file		Fatal for Unexpected EOF.	*/
/*		fatal			Print FATAL diagnostic.		*/
/*		illegal_symbol		Print illegal symbol diagnostic.*/
/*		non_fatal		Print normal error message.	*/
/*		out_of_memory		Fatal for out of memory.	*/
/*		prmsg			Print a error/warning message.	*/
/*		warning			Print a warning message.	*/
/*									*/
/************************************************************************/

#include "pp.h"
#include "ppext.h"
#include <stdio.h>

/************************************************************************/
/*									*/
/*	end_of_file							*/
/*									*/
/*	Print fatal "Unexpected EOF" message.				*/
/*									*/
/************************************************************************/

void end_of_file(void) {
    fatal("Unexpected end of file", "");
}

/************************************************************************/
/*									*/
/*	fatal								*/
/*									*/
/*	Print error message to standard error and abort.		*/
/*									*/
/************************************************************************/

void fatal(const char *s1, const char *s2) {
    size_t n = strlen(s1) + strlen(s2) + 16;
    char *message = (char *)ppMalloc(n);
    char *text = (char *)ppMalloc(n + 8);
    if (message != NULL && text != NULL) {
        snprintf(message, n, "%s%s", s1, s2);
        snprintf(text, n + 8, "FATAL: %s%s", s1, s2);
        ppReport(PPK_FATAL, Mainfile, 0, message, text);
    }
    free(message);
    free(text);
    ppAbort(TRUE);
}

/************************************************************************/
/*									*/
/*	illegal_symbol							*/
/*									*/
/*	Print error message with Token as illegal symbol name.		*/
/*									*/
/************************************************************************/

void illegal_symbol(void) {
    non_fatal("Invalid symbol name", Token);
}

/************************************************************************/
/*									*/
/*	non_fatal							*/
/*									*/
/*	Print error message to standard error and count it.		*/
/*									*/
/************************************************************************/

void non_fatal(const char *s1, const char *s2) {
    prmsg("Error: ", s1, s2);
    Errors++; /* Count the error */
}

/************************************************************************/
/*									*/
/*	out_of_memory							*/
/*									*/
/*	Print fatal "Out of memory" message.				*/
/*									*/
/************************************************************************/

void out_of_memory(void) {
    fatal("Out of memory", "");
}

/************************************************************************/
/*									*/
/*	prmsg								*/
/*									*/
/*	Print a non_fatal/warning message to standard error.		*/
/*									*/
/*	Note:	If the file stack is < 0, then all files have been	*/
/*		popped off the stack.  Use 0 (the original file name.)	*/
/*									*/
/************************************************************************/

void prmsg(const char *s1, const char *s2, const char *s3) {
    const char *file = Filelevel >= 0 && Filestack[Filelevel] != NULL ? Filestack[Filelevel]->f_name : Mainfile;
    const int kind = (s1[0] == 'W') ? PPK_WARNING : PPK_ERROR;
    size_t n = strlen(file) + strlen(s1) + strlen(s2) + strlen(s3) + 48;
    char *message = (char *)ppMalloc(n);
    char *text = (char *)ppMalloc(n);
    if (message == NULL || text == NULL) {
        free(message);
        free(text);
        return;
    }
    if (s3[0] == 0) {
        snprintf(message, n, "%s", s2);
        snprintf(text, n, "%s(%u) %s%s", file, (unsigned)LLine, s1, s2);
    }
    else {
        snprintf(message, n, "%s \"%s\"", s2, s3);
        snprintf(text, n, "%s(%u) %s%s \"%s\"", file, (unsigned)LLine, s1, s2, s3);
    }
    ppReport(kind, file, (unsigned)LLine, message, text);
    free(message);
    free(text);
}

/************************************************************************/
/*									*/
/*	warning								*/
/*									*/
/*	Print standard warning message to standard error.		*/
/*									*/
/************************************************************************/

void warning(const char *s1, const char *s2) {
    Warnings++; /* Count the warning */
    prmsg("Warning: ", s1, s2);
}

/************************************************************************/
/*									*/
/*	ppReport, ppAbort, ppSetReportHook (spec 043)			*/
/*									*/
/*	Every message goes through ppReport(): the hook the caller	*/
/*	installed receives it; with none, the legacy text is printed.	*/
/*	ppAbort() ends the run with a longjmp to ppRun(), or exit().	*/
/*									*/
/************************************************************************/

int (*ppAllocFailHook)(void) = NULL;

void *ppMalloc(size_t size) {
    if (ppAllocFailHook != NULL && ppAllocFailHook() != 0)
        return NULL;
    return malloc(size);
}

void ppSetReportHook(PPReportFn hook, void *user) {
    ReportHook = hook;
    ReportUser = user;
}

void ppReport(int kind, const char *file, unsigned line, const char *message, const char *text) {
    if (ReportHook != NULL)
        ReportHook(ReportUser, kind, file, line, message, text);
    else
        rslcLegacyReport(kind, text);
}

_Noreturn void ppAbort(int status) {
    AbortStatus = status;
    if (AbortJump != NULL)
        longjmp(*AbortJump, 1);
    /* Unreachable: every entry of the library runs under ppRun(), which arms AbortJump. The library never ends the process (FR-019). */
    __builtin_trap();
}
