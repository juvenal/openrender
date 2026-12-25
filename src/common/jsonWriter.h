/**
 * Project: openRender
 *
 * File: jsonWriter.h
 *
 * Description:
 *   A JSON text appender (spec 067, research R1). Infra, libRIBCommon. It appends one JSON value to a std::string and performs no I/O:
 *   the caller decides where the text goes. It includes only the standard library and keeps no process-wide state (no global and no
 *   function-local static), so a thread may use its own writer at any time.
 *
 *   Commas are the writer's. The nesting is checked with assert, so a wrong sequence of calls (a value in an object with no key, an
 *   end that does not match its begin, a second top-level value) stops a debug build and is not checked in a release build.
 *
 *   Strings: valid UTF-8 (RFC 3629) is copied as it is; every byte that is not part of a valid sequence is written as \u00xx with the
 *   byte's value, so nothing is dropped and the text is always valid JSON. " and \ are escaped, the control bytes as \b \f \n \r \t
 *   or \u00xx. Integers are written in full (an int64_t or a uint64_t above 2^53 loses no digit). A float and a double are written with
 *   std::to_chars, the shortest text that reads back equal (a float to the same float). JSON has no infinity and no NaN: they are
 *   written as the strings "Infinity", "-Infinity" and "NaN".
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef JSONWRITER_H
#define JSONWRITER_H

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

class CJsonWriter {
    public:
        // Appends to `target`, which must outlive the writer; the text already in it is kept
        explicit CJsonWriter(std::string &target);

        void beginObject();
        void endObject();
        void beginArray();
        void endArray();

        // The name of the next member; only inside an object, and always followed by exactly one value
        void key(std::string_view name);

        void value(std::string_view str);
        void value(const char *str); // a null pointer is written as null
        void value(bool flag);
        void value(float number);
        void value(double number);
        void null();

        // Any integer type but bool: a signed one as an int64_t, an unsigned one as a uint64_t
        template <std::integral T>
            requires(!std::same_as<T, bool>)
        void value(T number) {
            if constexpr (std::is_signed_v<T>)
                integer(static_cast<int64_t>(number));
            else
                unsignedInteger(static_cast<uint64_t>(number));
        }

        // The number of containers that are open: 0 when a value is complete
        size_t depth() const { return levels.size(); }

    private:
        struct SLevel {
                bool isObject;
                bool first;      // nothing was written in the container yet
                bool keyPending; // an object: a key was written and its value was not
        };

        void beforeValue();
        void integer(int64_t number);
        void unsignedInteger(uint64_t number);
        void quoted(std::string_view str);

        std::string &out;
        std::vector<SLevel> levels;
        bool topLevelDone;
};

#endif
