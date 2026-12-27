/**
 * Project: openRender
 *
 * File: cancelSignals.h
 *
 * Description:
 *   The SIGINT and SIGTERM handlers of a render (spec 067, research R17, contracts/exit-status.md "Cancellation"). The first signal only
 *   records its number with requestCancel (common/cancel.h); a later SIGINT or SIGTERM ends the process at once with 128 plus its own
 *   number (_exit). Only async-signal-safe calls run in the handler. SIGHUP and SIGINFO keep their statistics handler, which orender.cpp
 *   installs.
 *
 *   installCancelHandlers() is called for a render only, after the options are read and before start-up begins; a run that renders
 *   nothing (--capabilities, -h, -v, -k) and every other program keep the default behaviour of a signal. A signal that is ignored when
 *   the function runs stays ignored (M2).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef CANCELSIGNALS_H
#define CANCELSIGNALS_H

void installCancelHandlers();

#endif
