/**
 * Project: openRender
 *
 * File: ribBinaryEncoder.h
 *
 * Description:
 *   Spec 073 (binary RIB, RISpec 3.2 Appendix C): the writer's encoder. CRibOut formats every statement as text through out(); in
 *   binary mode the same format strings go to one CRibBinaryEncoder instead of to vsnprintf. The encoder walks the format string:
 *   the literal text is the grammar of a RIB statement (a request word, brackets, a quoted string), and the four directives the
 *   writer uses are its values: %g a number, %d and %i an integer, %s more text. It turns each into the token of the policy of
 *   contracts/binary-encoding.md section 5 (D3):
 *     - a request is defined at its first use and used by its code after (the 257th is an ASCII word);
 *     - an integral scalar is the shortest integer token, any other scalar a single, never a double;
 *     - an array of %g values is one float array, an array with an integer or a string element is `[` tokens `]` in ASCII brackets;
 *     - a string is short up to 15 bytes, else long, and from its second use, at 4 bytes or more, a string token;
 *     - a comment, a structure comment and a raw record (raw()) are text.
 *   The tables belong to the encoder, and so to one writer. The bytes go to a sink in steps of 64 KiB; flush() and finish() send
 *   what is pending. Includes common/ only (SceneInterface_RibOutNoCore).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RIBBINARYENCODER_H
#define RIBBINARYENCODER_H

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class CRibBinaryEncoder {
    public:
        // Called with the bytes to write: at most 64 KiB and a little over, in order
        typedef void (*Sink)(void *user, const char *bytes, size_t count);

        CRibBinaryEncoder(Sink sink, void *user);

        // One statement's formatting, the arguments `fmt` asks for (%g a double, %d and %i an int, %s a string, %% a percent sign)
        void format(const char *fmt, va_list args);

        // Bytes that are written as they are (a record of ArchiveRecord, the RunProgram marker): the pending word ends first
        void raw(const char *bytes, size_t count);

        // Send the bytes that are ready to the sink
        void flush();

        // End what is pending (a word, an unclosed array) and flush
        void finish();

    private:
        enum State { Between,
                     InWord,
                     InString,
                     InComment };

        // An element of an array in progress
        struct Element {
                enum Kind { Float,
                            Integer,
                            String } kind;
                double number;
                std::string text;
        };

        void text(const char *chars, size_t count);
        void feed(char c);
        void endWord();
        void endString();
        void beginArray();
        void endArray();
        void number(double value);
        void integer(int value);
        void scalar(double value);
        void writeInteger(int32_t value);
        void writeSingle(float value);
        void writeString(const std::string &bytes);
        void writeStringToken(const std::string &bytes);
        void writeFloatArray(const std::vector<Element> &elements);
        void put(const char *bytes, size_t count);
        void put(char byte) { put(&byte, 1); }
        void putBigEndian(uint64_t value, int count);

        Sink sink;
        void *user;
        std::string pending; // bytes not sent yet
        State state = Between;
        bool escaped = false; // the last character of a string was a backslash
        bool inArray = false; // between `[` and `]`
        std::string word;     // the word in progress
        std::string quoted;   // the text of the string in progress, between its quotes
        std::vector<Element> elements;

        std::unordered_map<std::string, unsigned> requests; // the request names defined so far, with their codes
        std::unordered_map<std::string, unsigned> tokens;   // the strings defined as tokens, with their token numbers
        std::unordered_set<std::string> seenOnce;           // strings of 4 bytes or more used once, not defined yet
};

#endif
