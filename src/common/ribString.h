/**
 * Project: openRender
 *
 * File: ribString.h
 *
 * Description:
 *   The escape sequences of a RIB string (RISpec 3.2, RIB binding, Strings; GitHub #370). Infra,
 *   libRIBCommon. The reader decodes the text between a string's quotes, the writer encodes a
 *   string into that text. These are not osProcessEscapes (common/os.h), which the RSL lexers use
 *   and which decodes four escapes only.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RIBSTRING_H
#define RIBSTRING_H

#include <string>

// Decode the text between a string's quotes, in place (the result is never longer). \n \r \t \b \f \\ \"
// stand for their character, \ddd (one to three octal digits, the high bits masked off) for that byte,
// a backslash and a newline for nothing, and a backslash before any other character for that
// character. \0, \00 and \000 stand for nothing: a string has no room for a NUL. A trailing lone
// backslash is kept.
void ribDecodeString(char *str);

// The text to write between a string's quotes: \" \\ \n \t \r \b \f for those characters, \ooo (three
// octal digits) for any other byte below 0x20 and for 0x7f, every other byte as it is.
std::string ribEncodeString(const char *str);

// The string with its quotes, ready for a RIB writer (a null string is empty)
std::string ribQuoted(const char *str);

#endif
