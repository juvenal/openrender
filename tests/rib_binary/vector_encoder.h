/**
 * Project: openRender
 *
 * File: vector_encoder.h
 *
 * Description:
 *   Spec 073 (binary RIB), the tests' own encoder of RISpec 3.2 Appendix C Table C.1, written from
 *   contracts/binary-encoding.md section 1 and the appendix alone. It includes no header of the product and shares no
 *   code with the reader or with the writer: a bug that the product's encoder and its decoder have in common cannot
 *   hide in a test that builds its input here.
 *
 *   One function per form and per width. Every function returns the bytes of the token as a string; a stream is the
 *   concatenation of tokens. ascii() and rawBytes() put bytes in a stream as they are, for a text part and for a
 *   malformed one.
 *
 *   The forms (the first byte, in octal):
 *     0200 to 0217  a number: 0200 + 4 * d + w, then w + 1 bytes, a signed big-endian integer, divided by 256^d
 *     0220 to 0237  a short string: 0220 + n, then n bytes (n = 0 to 15)
 *     0240 to 0243  a long string: a length of 1 to 4 bytes (big-endian), then the bytes
 *     0244          a single: 4 bytes, big-endian IEEE 754 binary32
 *     0245          a double: 8 bytes, big-endian IEEE 754 binary64
 *     0246          an encoded request: 1 byte, the request code
 *     0310 to 0313  a float array: a length of 1 to 4 bytes (the element count), then 4 bytes per element
 *     0314          a request definition: 1 byte code, then a string
 *     0315, 0316    a string-token definition: a 1-byte or 2-byte token, then a string
 *     0317, 0320    a string-token use: a 1-byte or 2-byte token
 *     0377          the end marker of a RunProgram stream
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RIB_BINARY_VECTOR_ENCODER_H
#define RIB_BINARY_VECTOR_ENCODER_H

#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace ribvec {

    namespace detail {
        // the `count` low bytes of `value`, most significant first
        inline std::string bigEndian(std::uint64_t value, int count) {
            std::string bytes;
            for (int i = count - 1; i >= 0; --i)
                bytes += static_cast<char>((value >> (8 * i)) & 0xff);
            return bytes;
        }
        inline char byteOf(unsigned octal) { return static_cast<char>(octal); }
        // the fewest bytes (1 to 4) that hold a length
        inline int lengthBytesFor(std::uint64_t length) {
            if (length < (1ull << 8))
                return 1;
            if (length < (1ull << 16))
                return 2;
            if (length < (1ull << 24))
                return 3;
            return 4;
        }
        // the fewest bytes (1 to 4) of a two's complement integer that holds a value
        inline int widthFor(std::int64_t value) {
            for (int width = 1; width <= 4; ++width) {
                const std::int64_t low = -(std::int64_t(1) << (8 * width - 1));
                const std::int64_t high = (std::int64_t(1) << (8 * width - 1)) - 1;
                if (value >= low && value <= high)
                    return width;
            }
            throw std::out_of_range("ribvec: a number needs more than 4 bytes");
        }
    } // namespace detail

    // ---- text and malformed streams ----------------------------------------------------------------------------------------

    // Text, as it is: a part of a stream that is ASCII
    inline std::string ascii(const std::string &text) { return text; }
    // Any bytes, as they are: for a malformed stream, a truncation or a reserved byte
    inline std::string rawBytes(const std::string &bytes) { return bytes; }

    // ---- numbers (0200 to 0217) --------------------------------------------------------------------------------------------

    // A number of `width` bytes (1 to 4) and `fraction` fraction bytes (0 to 3): the integer `value` divided by 256^fraction. The value must fit
    // `width` bytes as a signed integer.
    inline std::string fixed(std::int64_t value, int width, int fraction) {
        if (width < 1 || width > 4 || fraction < 0 || fraction > 3)
            throw std::out_of_range("ribvec::fixed: width 1 to 4, fraction 0 to 3");
        const std::int64_t low = -(std::int64_t(1) << (8 * width - 1));
        const std::int64_t high = (std::int64_t(1) << (8 * width - 1)) - 1;
        if (value < low || value > high)
            throw std::out_of_range("ribvec::fixed: the value does not fit the width");
        std::string bytes(1, detail::byteOf(0200 + 4 * fraction + (width - 1)));
        return bytes + detail::bigEndian(static_cast<std::uint64_t>(value), width);
    }
    // An integer with no fraction, in the fewest bytes
    inline std::string integer(std::int32_t value) { return fixed(value, detail::widthFor(value), 0); }
    // A number with `fraction` fraction bytes and the fewest value bytes that hold round(value * 256^fraction)
    inline std::string fixedPoint(double value, int fraction) {
        const std::int64_t scaled = static_cast<std::int64_t>(std::llround(value * std::pow(256.0, fraction)));
        return fixed(scaled, detail::widthFor(scaled), fraction);
    }

    // ---- strings (0220 to 0243) --------------------------------------------------------------------------------------------

    // A string of 0 to 15 bytes
    inline std::string shortString(const std::string &bytes) {
        if (bytes.size() > 15)
            throw std::out_of_range("ribvec::shortString: 15 bytes at most");
        return std::string(1, detail::byteOf(0220 + static_cast<unsigned>(bytes.size()))) + bytes;
    }
    // A string with a length field of `lengthBytes` bytes (1 to 4)
    inline std::string longString(const std::string &bytes, int lengthBytes) {
        if (lengthBytes < 1 || lengthBytes > 4)
            throw std::out_of_range("ribvec::longString: a length of 1 to 4 bytes");
        if (lengthBytes < 4 && bytes.size() >= (std::uint64_t(1) << (8 * lengthBytes)))
            throw std::out_of_range("ribvec::longString: the length does not fit its field");
        return std::string(1, detail::byteOf(0240 + (lengthBytes - 1))) + detail::bigEndian(bytes.size(), lengthBytes) + bytes;
    }
    // The shortest form of a string
    inline std::string string(const std::string &bytes) {
        return bytes.size() <= 15 ? shortString(bytes) : longString(bytes, detail::lengthBytesFor(bytes.size()));
    }
    // A long-string header with a length claimed and no bytes after it: a stream that lies about its size
    inline std::string longStringHeader(std::uint64_t claimedLength, int lengthBytes) {
        return std::string(1, detail::byteOf(0240 + (lengthBytes - 1))) + detail::bigEndian(claimedLength, lengthBytes);
    }

    // ---- floating point (0244, 0245) ---------------------------------------------------------------------------------------

    inline std::string single(float value) {
        std::uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        return std::string(1, detail::byteOf(0244)) + detail::bigEndian(bits, 4);
    }
    inline std::string singleFromBits(std::uint32_t bits) { return std::string(1, detail::byteOf(0244)) + detail::bigEndian(bits, 4); }
    inline std::string dbl(double value) {
        std::uint64_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        return std::string(1, detail::byteOf(0245)) + detail::bigEndian(bits, 8);
    }
    // A finite integral value that fits 4 signed bytes as an integer token, any other value as a single (the policy of the writer in
    // contracts/binary-encoding.md section 5, restated here)
    inline std::string number(double value) {
        if (std::isfinite(value) && value == std::floor(value) && !(value == 0.0 && std::signbit(value)) && value >= -2147483648.0 && value <= 2147483647.0)
            return integer(static_cast<std::int32_t>(value));
        return single(static_cast<float>(value));
    }

    // ---- requests and string tokens (0246, 0314 to 0320) -------------------------------------------------------------------

    inline std::string request(unsigned code) { return std::string(1, detail::byteOf(0246)) + static_cast<char>(code & 0xff); }
    inline std::string defineRequest(unsigned code, const std::string &name) {
        return std::string(1, detail::byteOf(0314)) + static_cast<char>(code & 0xff) + string(name);
    }
    inline std::string defineString1(unsigned token, const std::string &bytes) {
        return std::string(1, detail::byteOf(0315)) + static_cast<char>(token & 0xff) + string(bytes);
    }
    inline std::string defineString2(unsigned token, const std::string &bytes) {
        return std::string(1, detail::byteOf(0316)) + detail::bigEndian(token & 0xffff, 2) + string(bytes);
    }
    inline std::string useString1(unsigned token) { return std::string(1, detail::byteOf(0317)) + static_cast<char>(token & 0xff); }
    inline std::string useString2(unsigned token) { return std::string(1, detail::byteOf(0320)) + detail::bigEndian(token & 0xffff, 2); }

    // ---- float arrays (0310 to 0313) ---------------------------------------------------------------------------------------

    // The array's header: a length field of `lengthBytes` bytes (1 to 4) holding the element count
    inline std::string floatArrayHeader(std::uint64_t count, int lengthBytes) {
        if (lengthBytes < 1 || lengthBytes > 4)
            throw std::out_of_range("ribvec::floatArrayHeader: a length of 1 to 4 bytes");
        return std::string(1, detail::byteOf(0310 + (lengthBytes - 1))) + detail::bigEndian(count, lengthBytes);
    }
    inline std::string floatArray(const std::vector<float> &values, int lengthBytes) {
        if (lengthBytes < 4 && values.size() >= (std::uint64_t(1) << (8 * lengthBytes)))
            throw std::out_of_range("ribvec::floatArray: the count does not fit its field");
        std::string bytes = floatArrayHeader(values.size(), lengthBytes);
        for (float value : values) {
            std::uint32_t bits;
            std::memcpy(&bits, &value, sizeof(bits));
            bytes += detail::bigEndian(bits, 4);
        }
        return bytes;
    }
    // The shortest length field
    inline std::string floatArray(const std::vector<float> &values) { return floatArray(values, detail::lengthBytesFor(values.size())); }

    // ---- the end marker (0377) ---------------------------------------------------------------------------------------------

    inline std::string marker() { return std::string(1, detail::byteOf(0377)); }

} // namespace ribvec

#endif
