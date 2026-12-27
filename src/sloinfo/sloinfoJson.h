/**
 * Project: openRender
 *
 * File: sloinfoJson.h
 *
 * Description:
 *   `sloinfo --json` (spec 067, FR-021 to FR-023; contracts/sloinfo-json.md): one JSON object per shader file, written from what the
 *   shader-metadata API says (describeShaderFile) and nothing else.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef SLOINFOJSON_H
#define SLOINFOJSON_H

#include <string>
#include <vector>

// Describes each file and prints the result on stdout: the object of the file when there is one file, an array of objects, in the order given,
// when there are several. `format` is "rslo" or "slo" to force the reader, or nullptr to take it from the file's magic. Returns the exit status:
// 0 when every file has status `found`, else 1. Prints nothing on stderr.
int sloinfoJson(const std::vector<std::string> &files, const char *format);

#endif
