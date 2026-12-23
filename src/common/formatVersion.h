/**
 * Project: openRender
 *
 * File: formatVersion.h
 *
 * Description:
 *   The compatibility rule shared by the shader file formats (rsloFormat.h for
 *   .rslo, sloFormat.h for .slo), and a strict parser for a "major.minor.patch"
 *   string.
 *
 *   A loader reads a file when the file's MAJOR equals the loader's. A file
 *   whose MINOR is greater than the loader's loads with one warning (spec 044,
 *   2026-12-23: the rule of the plug-in ABIs, checkPluginVersion), because a
 *   MINOR only adds. The PATCH never takes part.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef FORMAT_VERSION_H
#define FORMAT_VERSION_H

#include <cctype>
#include <cstdlib>

struct SFormatVersion {
        int major = 0;
        int minor = 0;
        int patch = 0;
};

// True when a loader that supports `supportedMajor.supportedMinor` can read a file
// written in format `fileMajor.fileMinor`: the MAJOR is the loader's. A newer MINOR
// is read too (see formatVersionNewerMinor, which the loader warns on).
inline bool formatVersionReadable(int fileMajor, int /*fileMinor*/, int supportedMajor, int /*supportedMinor*/) {
    return fileMajor == supportedMajor;
}

// True when the file is readable and its MINOR is greater than the loader's: the
// loader loads it and says so once.
inline bool formatVersionNewerMinor(int fileMajor, int fileMinor, int supportedMajor, int supportedMinor) {
    return fileMajor == supportedMajor && fileMinor > supportedMinor;
}

// The semver verdict for a format or protocol that a newer minor may extend (GitHub #427): the saved files
// of fileResource.h and the network handshake. A file of the reader's MAJOR and a MINOR not greater than the
// reader's is Readable; a greater MINOR of the same MAJOR is NewerMinor (read, with one warning: a minor only
// appends to the format, so the reader loads what it knows and ignores what it does not); any other MAJOR is
// Unreadable. The PATCH never takes part. formatVersionReadable() above stays the shader formats' own rule.
enum class EFormatVerdict { Readable,
                            NewerMinor,
                            Unreadable };

inline EFormatVerdict formatVersionVerdict(int fileMajor, int fileMinor, int supportedMajor, int supportedMinor) {
    if (fileMajor != supportedMajor || fileMinor < 0)
        return EFormatVerdict::Unreadable;
    return fileMinor <= supportedMinor ? EFormatVerdict::Readable : EFormatVerdict::NewerMinor;
}

// Parse "major.minor.patch": three non-negative decimal numbers, separated by
// dots, optionally followed by whitespace. Anything else is rejected and `out` is
// left alone.
inline bool parseFormatVersion(const char *text, SFormatVersion &out) {
    if (!text)
        return false;
    int part[3];
    const char *p = text;
    for (int i = 0; i < 3; ++i) {
        if (!isdigit(static_cast<unsigned char>(*p)))
            return false;
        char *end = nullptr;
        const long v = strtol(p, &end, 10);
        if (v < 0 || v > 1000000)
            return false;
        part[i] = static_cast<int>(v);
        p = end;
        if (i < 2) {
            if (*p != '.')
                return false;
            ++p;
        }
    }
    while (*p && isspace(static_cast<unsigned char>(*p)))
        ++p;
    if (*p)
        return false;
    out.major = part[0];
    out.minor = part[1];
    out.patch = part[2];
    return true;
}

#endif
