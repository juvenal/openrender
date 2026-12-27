/**
 * Project: openRender
 *
 * File: capabilityReport.h
 *
 * Description:
 *   The printers of the capability report (spec 067, FR-013 to FR-014): the text for people and the JSON for programs, both built from the
 *   SCapabilities value of ribRender (render/capabilities.h). Pure functions of that value: they print nothing and read nothing.
 *   contracts/capabilities.md is the contract of the JSON; the text has no fixed format.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef CAPABILITYREPORT_H
#define CAPABILITYREPORT_H

#include <string>

#include "capabilities.h"

// One JSON object on one line, schema 1.0.0, with no trailing newline
std::string capabilityReportJson(const SCapabilities &capabilities);

// The text form, one line per item, ending in a newline
std::string capabilityReportText(const SCapabilities &capabilities);

#endif
