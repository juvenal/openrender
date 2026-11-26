/**
 * Project: openRender
 *
 * File: api/memoryStreams.h
 *
 * Description:
 *   Memory streams and the atomic file write of the compiler library (spec 043, FR-010, FR-012): the .rslo text and the preprocessed text
 *   go through open_memstream and fmemopen, never a temporary file; a path output is written to a temporary name in the target's
 *   directory and renamed over the target only when the object is complete.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLCOMPILE_API_MEMORYSTREAMS_H
#define RSLCOMPILE_API_MEMORYSTREAMS_H

#include <cstdio>
#include <string>

namespace rslcapi {

    // A write stream onto a growing buffer (open_memstream). close() ends the stream and makes data()/size() valid.
    class CMemoryWriter {
        public:
            CMemoryWriter() = default;
            CMemoryWriter(const CMemoryWriter &) = delete;
            CMemoryWriter &operator=(const CMemoryWriter &) = delete;
            ~CMemoryWriter();

            FILE *open(); // nullptr when the stream cannot be created
            bool close(); // flushes and closes; false when the stream reported an error
            const char *data() const { return buffer_ != nullptr ? buffer_ : ""; }
            size_t size() const { return size_; }

        private:
            char *buffer_ = nullptr;
            size_t size_ = 0;
            FILE *stream_ = nullptr;
    };

    // A read stream over `size` bytes (fmemopen). A zero-length source gets a dedicated one-byte stream holding a space (fmemopen refuses size 0
    // on macOS and on older glibc); the parser sees only white space, as it would in an empty source.
    class CMemoryReader {
        public:
            CMemoryReader() = default;
            CMemoryReader(const CMemoryReader &) = delete;
            CMemoryReader &operator=(const CMemoryReader &) = delete;
            ~CMemoryReader();

            FILE *open(const char *data, size_t size);

        private:
            FILE *stream_ = nullptr;
            char space_[2] = {' ', '\n'};
    };

    // Writes `size` bytes to <path>.tmp-<pid>-<n> in the same directory and renames it over `path`. On any failure the temporary is removed
    // and `error` holds the system's reason (strerror); `path` is then untouched.
    bool writeFileAtomically(const std::string &path, const char *data, size_t size, std::string &error);

} // namespace rslcapi

#endif
