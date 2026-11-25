/**
 * Project: openRender
 *
 * File: api/memoryStreams.cpp
 *
 * Description:
 *   See memoryStreams.h (spec 043, FR-010, FR-012).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "api/memoryStreams.h"

#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <cstring>

namespace rslcapi {

    CMemoryWriter::~CMemoryWriter() {
        if (stream_ != nullptr)
            fclose(stream_);
        free(buffer_);
    }

    FILE *CMemoryWriter::open() {
        stream_ = open_memstream(&buffer_, &size_);
        return stream_;
    }

    bool CMemoryWriter::close() {
        if (stream_ == nullptr)
            return false;
        const bool ok = fflush(stream_) == 0 && ferror(stream_) == 0;
        const bool closed = fclose(stream_) == 0;
        stream_ = nullptr;
        return ok && closed;
    }

    CMemoryReader::~CMemoryReader() {
        if (stream_ != nullptr)
            fclose(stream_);
    }

    FILE *CMemoryReader::open(const char *data, size_t size) {
        if (size == 0)
            stream_ = fmemopen(space_, 1, "r");
        else
            stream_ = fmemopen(const_cast<char *>(data), size, "r");
        return stream_;
    }

    bool writeFileAtomically(const std::string &path, const char *data, size_t size, std::string &error) {
        static std::atomic<unsigned> counter{0};
        const std::string temporary = path + ".tmp-" + std::to_string((long)getpid()) + "-" + std::to_string(counter.fetch_add(1));
        FILE *f = fopen(temporary.c_str(), "wb");
        if (f == nullptr) {
            error = "cannot write \"" + path + "\": " + strerror(errno);
            return false;
        }
        const bool wrote = size == 0 || fwrite(data, 1, size, f) == size;
        const bool flushed = fflush(f) == 0;
        const bool closed = fclose(f) == 0;
        if (!(wrote && flushed && closed)) {
            error = "cannot write \"" + path + "\": " + strerror(errno);
            remove(temporary.c_str());
            return false;
        }
        if (rename(temporary.c_str(), path.c_str()) != 0) {
            error = "cannot write \"" + path + "\": " + strerror(errno);
            remove(temporary.c_str());
            return false;
        }
        return true;
    }

} // namespace rslcapi
