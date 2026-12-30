# Contract: the binary encoding, read and written

**Spec**: FR-001 to FR-015, FR-019 to FR-021 | Source of the byte layouts: RISpec 3.2 Appendix C (Tables C.1 and C.2), restated here in our own words.

## 1. Forms the reader accepts

A token starts with one byte. A byte below 0200 is ASCII. A byte from 0200 up is the start of a binary form. `d` is the number of fraction bytes and `w+1` the number of value bytes.

| First byte (octal) | Form | Bytes after it | Value |
|---|---|---|---|
| 0200 to 0217 | fixed-point number | `w+1` value bytes, `w` = (b - 0200) mod 4, `d` = (b - 0200) div 4 | the value bytes as a signed big-endian integer divided by 256^d |
| 0220 to 0237 | short string | n = b - 0220 bytes (0 to 15) | those bytes |
| 0240 to 0243 | long string | a length of 1 to 4 bytes (big-endian, unsigned), then that many bytes | those bytes |
| 0244 | single | 4 bytes | big-endian IEEE 754 binary32 |
| 0245 | double | 8 bytes | big-endian IEEE 754 binary64, narrowed to float |
| 0246 | encoded request | 1 byte, a request code | the request defined for that code |
| 0310 to 0313 | float array | a length of 1 to 4 bytes (the element count), then 4 bytes per element | an array of singles |
| 0314 | request definition | 1 byte code, then a string (encoded, or ASCII with quotes) | defines the code; no token is produced |
| 0315 | string-token definition, 1-byte token | 1 byte token, then a string | defines the token; no token is produced |
| 0316 | string-token definition, 2-byte token | 2 bytes token (big-endian), then a string | likewise |
| 0317 | string-token use, 1 byte | 1 byte token | the defined string |
| 0320 | string-token use, 2 bytes | 2 bytes token | the defined string |
| 0377 | the end marker of a RunProgram stream (kept as today) | none | ends the stream as the text form's `\377` does |
| every other value from 0200 up | reserved | | `badtoken` |

The request name of a definition is 1 to 40 ASCII letters. At most 256 codes exist. The 1-byte and 2-byte string tokens are separate namespaces: a reader keeps up to 256 one-byte tokens and up to 65,536 two-byte tokens per file (a definition beyond a table is `CODE_LIMIT`). Encoded strings have no escape sequences. A fixed-point or integer value, a single and a double all arrive at the grammar as one float; a number never passes through decimal text.

## 2. What the scanner receives from the filter

| Input | Text given to the scanner |
|---|---|
| ASCII bytes | the same bytes (a raw `\001` or `\002` outside a string or comment becomes `\006`) |
| a number, single or double | `\001` and the eight lower-case hex digits of the float's bit pattern |
| a string | `"` + `ribEncodeString(bytes)` + `"` (a NUL ends the string there, one warning) |
| an encoded request | the request name and one space |
| a float array | `[ ` then one number marker and a space per element, then `] ` |
| an error | `\002`; the error record waits in the filter's queue |

## 3. Errors (Table C.2 names; D4)

| Name | When | Handler code |
|---|---|---|
| `badtoken` | a reserved first byte | `CODE_BADTOKEN` |
| `badripcode` | a request code with no definition; a name that is not 1 to 40 letters | `CODE_BADTOKEN` |
| `badstringtoken` | a string token with no definition | `CODE_BADTOKEN` |
| `protocolbotch` | input ends inside a token; a malformed definition; a length within the limit that exceeds the remaining plain file | `CODE_SYNTAX` |
| (limit) | a string over 64 MiB; an array over 2^26 elements; a table over its size. Checked before the remaining-size rule | `CODE_LIMIT` |

One message per error: its Table C.2 name, the file name and the byte offset of the token's first byte. After an error the parse resumes at the next request (an encoded request or an ASCII request word); the statement in progress is dropped and no value of it reaches an interface call. A later error is reported only after the parse has resumed. Memory used never exceeds the bytes read plus one 64 KiB step.

## 4. The reader's guarantees (SC-001 to SC-005)

- Equality: a scene in text and the same scene in binary give the same call log, value for value (floats compared by bit pattern after the text's own narrowing).
- Chunk independence: the same calls whatever sizes the input arrives in, including 1 byte at a time and a gzip stream flushed after every byte.
- Definitions are per file: a file read by `ReadArchive` starts with empty tables and leaves the including file's tables as they were.
- Input that is entirely ASCII produces the same scanner input, byte for byte, as the starting tree.

## 5. The writer's policy (D3)

| Item | Rule |
|---|---|
| Request | defined at first use (`0314 code name`), in first-use order; later uses `0246 code`; the 257th and later requests are written as ASCII words |
| Integral scalar | an integer token of the fewest bytes (1 to 4) when the value is finite, integral, not negative zero and within 32 bits |
| Other scalar | a single (`0244`); never a double |
| Array of `%g` values | one float array (`0310` family) with the shortest length field |
| Array with an integer element | `[`, number tokens, `]` in ASCII brackets |
| String | up to 15 bytes short, otherwise long; from its second use, if it is 4 bytes or longer and the table has room, defined as a string token (1-byte tokens up to 256 entries, then 2-byte tokens up to 65,536) and used by token afterwards |
| Comment, structure comment, `ArchiveRecord`, the RunProgram marker | written as text, never encoded |
| Tables | fresh in each writer; a writer never reuses a file's tables for another file |

Every value read back from the written file equals the value the call was given: floats bit for bit, integers exactly, strings up to a NUL (FR-020).
