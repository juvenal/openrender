/**
 * Project: openRender
 *
 * File: ribInputFilter.h
 *
 * Description:
 *   Spec 073 (binary RIB, RISpec 3.2 Appendix C): the reader's input filter. One CRibInputFilter stands between a RIB file and the
 *   scanner (flex asks it for input through YY_INPUT, rib.l). It passes ASCII through untouched, keeping only the state of a string
 *   and of a comment, and decodes the binary forms of Table C.1 into text the scanner already understands: a number becomes the
 *   marker \001 and the eight hex digits of its float bit pattern, a string becomes a quoted string, an encoded request becomes
 *   its name, a float array becomes `[ `, a marker per element and `] `, a definition becomes nothing. An error becomes \002; its
 *   record waits in the filter's queue for the scanner's \002 rule. A raw \001 or \002 outside a string and a comment is written as
 *   \006, so it stays an unknown character as it was (GitHub #373).
 *
 *   The tables of definitions belong to the filter and so to one file: an archive read by ReadArchive has a filter of its own.
 *   Memory never exceeds the bytes actually read plus one 64 KiB step (D11). Includes common/ only (SceneInterface_NoCoreInclude).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef RIBINPUTFILTER_H
#define RIBINPUTFILTER_H

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

// The limits of a binary stream (FR-014, Q3): a string of at most 64 MiB and an array of at most 2^26 elements
constexpr size_t kRibMaxStringBytes = size_t(1) << 26;
constexpr size_t kRibMaxArrayElements = size_t(1) << 26;

// The six errors of the reader and the warning of a NUL inside a string
enum ERibFilterError {
    RIBERR_BADTOKEN,       // a reserved first byte (value: the byte)
    RIBERR_BADRIPCODE,     // a request code with no definition, or a name that is not 1 to 40 letters (value: the code)
    RIBERR_BADSTRINGTOKEN, // a string token with no definition (value: the token)
    RIBERR_PROTOCOLBOTCH,  // input ends inside a token, a malformed definition, or a length that exceeds the remaining plain file
    RIBERR_LIMIT_STRING,   // a string over the limit (value: 0, size: the claim)
    RIBERR_LIMIT_ARRAY,    // an array over the limit
    RIBERR_NUL_STRING      // a warning: a string that holds a NUL ends there
};

struct SRibFilterError {
        ERibFilterError kind;
        unsigned long long offset; // the byte offset of the token's first byte
        unsigned long long value;
        const char *detail; // a static text that says which case of the kind it is
};

class CRibInputFilter {
    public:
        // The source reads the file: the number of bytes (at most maxLength), 0 at the end. It reports what it cannot read itself.
        typedef int (*SourceRead)(void *context, char *buffer, int maxLength);

        // knownSize: the size of a plain file (a claim over what remains is protocolbotch at once), -1 when it is not known (a
        // compressed file, standard input, a descriptor, a pipe)
        CRibInputFilter(SourceRead source, void *context, const char *name, long long knownSize);
        ~CRibInputFilter();

        CRibInputFilter(const CRibInputFilter &) = delete;
        CRibInputFilter &operator=(const CRibInputFilter &) = delete;

        // The text for the scanner: at least one byte and at most maxLength, 0 at the end
        int read(char *buffer, int maxLength);

        // The oldest error record not reported yet; false when there is none
        bool popError(SRibFilterError &error);

        // True when the byte at `offset` of the text read so far (counted from 0 over every call of read) is the space the filter put in front of a request
        // it decoded from binary. A converter that writes text uses it to start a line there; the offsets are asked for in increasing order
        // (Tracking is off until asked for, so a reader that never asks keeps no list.)
        void trackBinaryRequests() { trackRequests = true; }
        bool binaryRequestAt(unsigned long long offset);

        // The name the messages carry: "<stdin>", "|N" or the file as it was given
        const char *name() const { return fileName.c_str(); }

    private:
        enum class Mode { Token,
                          StringBody,
                          ArrayBody,
                          Skip };
        enum class Text { Token,
                          InString,
                          InStringEscape,
                          InComment };
        enum StringResult { STRING_OK,
                            STRING_FAILED };

        void step();
        void stepText();
        void stepStringBody();
        void stepArrayBody();
        void stepSkip();
        void decodeBinary();

        bool need(size_t count);
        void raise(ERibFilterError kind, unsigned long long offset, unsigned long long value, const char *detail);
        void emitNumber(uint32_t bits);
        void emitString(const char *bytes, size_t length, unsigned long long offset);
        void startString(unsigned long long claimed, unsigned long long offset);
        void startArray(unsigned long long count, unsigned long long offset);
        StringResult readDefinitionString(std::string &value, unsigned long long offset);
        bool readBytes(std::string &value, size_t count);
        void discard(unsigned long long count);
        unsigned long long remainingPlain() const;

        SourceRead source;
        void *context;
        std::string fileName;
        long long knownSize;

        std::vector<unsigned char> in; // the input buffer (64 KiB)
        size_t inPos, inEnd;
        unsigned long long inBase; // the stream offset of in[0]
        bool eofSeen;

        std::string out; // the text produced and not read yet
        size_t outPos;
        bool done;

        Mode mode;
        Text text;
        unsigned long long bodyRemaining; // the payload bytes (a string, skip) or elements (an array) still to read
        unsigned long long bodyOffset;    // the first byte of the token whose payload this is
        bool bodyNul;
        size_t payloadPrefix; // the text queued when the payload in progress began: 0 when this call's text is the payload alone

        bool resync;
        bool prevWordChar;

        std::deque<SRibFilterError> errors;
        std::deque<unsigned long long> requestMarks; // the offsets of the spaces put in front of a decoded request, in the text read so far
        unsigned long long handedOut = 0;            // the bytes of text read() has returned
        bool trackRequests = false;

        std::string requests[256];
        bool requestDefined[256];
        std::string strings1[256];
        bool string1Defined[256];
        std::unordered_map<unsigned, std::string> strings2;
};

// The messages the scanner's \002 rule reports: the handler code and the text of a record
void ribReportFilterError(const char *file, const SRibFilterError &error);

// The size of a plain file, -1 for a compressed file or a name that cannot be read (CRibInputFilter's knownSize)
long long ribPlainFileSize(const char *path);

#endif
