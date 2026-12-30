/**
 * Project: openRender
 *
 * File: ribString.cpp
 *
 * Description:
 *   The escape sequences of a RIB string (see ribString.h).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "ribString.h"

void ribDecodeString(char *str) {
    const char *r = str;
    char *w = str;

    while (*r != '\0') {
        if (r[0] != '\\' || r[1] == '\0') {
            *w++ = *r++;
            continue;
        }
        const char c = r[1];
        r += 2;
        switch (c) {
            case 'n':
                *w++ = '\n';
                break;
            case 'r':
                *w++ = '\r';
                break;
            case 't':
                *w++ = '\t';
                break;
            case 'b':
                *w++ = '\b';
                break;
            case 'f':
                *w++ = '\f';
                break;
            case '\n':
                break; // a line break inside the string: neither is part of it
            case '0':
            case '1':
            case '2':
            case '3':
            case '4':
            case '5':
            case '6':
            case '7':
            {
                unsigned int value = (unsigned int)(c - '0');
                for (int digits = 1; digits < 3 && *r >= '0' && *r <= '7'; digits++)
                    value = value * 8 + (unsigned int)(*r++ - '0');
                value &= 0xff;
                if (value != 0)
                    *w++ = (char)value;
                break;
            }
            default:
                *w++ = c; // \\ and \" too: the character itself
                break;
        }
    }
    *w = '\0';
}

std::string ribEncodeString(const char *str) {
    std::string text;
    if (str == nullptr)
        return text;
    for (const unsigned char *p = (const unsigned char *)str; *p != '\0'; p++) {
        switch (*p) {
            case '"':
                text += "\\\"";
                break;
            case '\\':
                text += "\\\\";
                break;
            case '\n':
                text += "\\n";
                break;
            case '\t':
                text += "\\t";
                break;
            case '\r':
                text += "\\r";
                break;
            case '\b':
                text += "\\b";
                break;
            case '\f':
                text += "\\f";
                break;
            default:
                if (*p < 0x20 || *p == 0x7f) {
                    text += '\\';
                    text += (char)('0' + ((*p >> 6) & 7));
                    text += (char)('0' + ((*p >> 3) & 7));
                    text += (char)('0' + (*p & 7));
                }
                else
                    text += (char)*p;
                break;
        }
    }
    return text;
}

std::string ribQuoted(const char *str) {
    return "\"" + ribEncodeString(str) + "\"";
}
