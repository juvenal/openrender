# Data Model: Binary RIB

**Spec**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Research**: [research.md](research.md)

Internal types only; none is a public ABI. Names are the plan's; the implement stage may rename them. Where an entity is a state machine, the states and
the transitions the tests must cover are listed.

## 1. `CRibInputFilter` (reader, one per file; `src/ri/parse/ribInputFilter.{h,cpp}`)

| Field | Meaning |
|---|---|
| `source` | the opened input: a `gzFile` (zlib builds) or a `FILE *`; never owned (the caller closes it) |
| `sourceSize` | the plain file's size from `stat` at open, or unknown (gzip, standard input, descriptor, pipe) |
| `offset` | bytes taken from the (decompressed) source so far; the byte offset of every message |
| `in[]`, `inPos`, `inEnd` | the filter's own input buffer (64 KiB) |
| `out` (queue of bytes) | what has been decoded and not yet handed to flex; drained by `read()` |
| `text` | the text state: `Token` (between tokens), `InString`, `InStringEscape`, `InComment` |
| `requests[256]` | per-file request table: code to name (empty = undefined) |
| `strings` | per-file string tables: 1-byte tokens (at most 256 entries) and 2-byte tokens (at most 65,536 entries) are separate namespaces, keyed as a 17-bit value with the width in the top bit; a definition beyond a table is `Limit` |
| `errors` (queue) | `SRibFilterError` records for the `\002` markers the scanner has not reached yet |
| `resync` | true from a reported binary error until a request token is written |
| `eof` | the source has ended; the filter has written everything |

**Operations.**

- `size_t read(char *buf, size_t max)` is `YY_INPUT`: it returns at least one byte unless the input has ended; it never returns more than `max`; what does not fit stays in `out`.
- `void setChunkLimit(size_t)` (test seam, default 0 = none) caps one pull from the source.
- `ribFilterErrorPop()`: the scanner's `\002` rule takes the next record.

**Token start rule** (one byte at `Token`): `0x00..0x7f` is ASCII: `"` goes to `InString`, `#` to `InComment`, `\001` and `\002` are written as `\006` (R6), anything else is copied. `0x80..0xff` is Table
C.1: `0377` is copied (the end marker), the table forms below decode, every other byte is `badtoken`.

**Forms** (the contract has the byte layouts): number `0200..0217` -> one marker `\001hhhhhhhh`; single `0244`, double `0245` likewise; short string `0220..0237`, long string `0240..0243`, a use of a string token
`0317`/`0320` -> a quoted string; encoded request `0246 c` -> `name `; array `0310..0313` -> `[`, markers, `]`; definitions `0314`, `0315`, `0316` write nothing (they fill a table). A definition's string
argument is read in encoded or ASCII form (white space allowed before an ASCII one).

**State transitions the tests must hit.**

```
Token --"--> InString --\--> InStringEscape --any--> InString ;  InString --"--> Token
Token --#--> InComment --\n--> Token
Token --0x80..0xff--> (decode a token) --done--> Token | --error--> (queue a record, write \002, set resync) --> Token
resync: an invalid top-bit byte is dropped silently; a valid token is still decoded (and discarded by the grammar);
        an encoded request written, or an ASCII letter at a token start, ends resync
end of source inside a token --> protocolbotch record, then eof
```

**Validation rules.** A length (`0240..0243`, `0310..0313`) is read, checked against the size limit first (`Limit`), then, for a source of known size, against what remains (`ProtocolBotch`), and only then is the payload pulled, in steps of at most 64 KiB. A request name is 1 to 40 ASCII letters. A string token
that is used before it is defined is `badstringtoken`; a request code used before definition is `badripcode`. A string defined twice under the same token replaces the first (the later definition wins, as a table of
slots would); a request redefined likewise. A NUL inside a decoded string ends the string there and queues one warning record.

**Lifetime.** Created after the input is opened (`ribParse`, the `ReadArchive` rule), deleted before it is closed; nothing outlives the file.

## 2. `SRibFilterError`

| Field | Meaning |
|---|---|
| `kind` | `BadToken`, `BadRipCode`, `BadStringToken`, `ProtocolBotch`, `Limit`, `NulString` (a warning) |
| `offset` | byte offset in the decompressed stream of the first byte of the offending token |
| `value` | the byte, the code or the claimed length, for the message |

Mapping (D4): `BadToken`, `BadRipCode`, `BadStringToken` to `CODE_BADTOKEN`; `ProtocolBotch` to `CODE_SYNTAX`; `Limit` to `CODE_LIMIT`; `NulString` to `CODE_BADTOKEN` as a warning (`CODE_LOG` is silent, gotcha: use `CODE_BADTOKEN`).

## 3. Scanner additions (`rib.l`)

- `\001[0-9a-f]{8}`: `yylval->real` from the 32 bits; returns `RIB_FLOAT`.
- `\002`: pops one `SRibFilterError`, reports it, sets `ribErrorReported`, returns `RIB_UNKNOWN_CHARACTER`.
- `TRibFile` gains `CRibInputFilter *filter`; the static `ribFilter` is the current file's.
- `riberror()`: if `ribErrorReported` it clears the flag and returns without a message; otherwise as today.

## 4. `CRibBinaryEncoder` (writer; `src/ri/output/ribBinaryEncoder.{h,cpp}`)

| Field | Meaning |
|---|---|
| `sink` | where bytes go: a callback to `CRibOut`'s byte writer (gzip, `FILE`, pipe) through a 64 KiB staging buffer |
| `state` | `Between`, `InWord`, `InString`, `InComment`, `InArray` |
| `word`, `string` | the word or string text being collected |
| `array` | the elements of an open `[`: `{ float value; bool fromInteger; }` while only numbers have been seen, plus a flag `mixed` |
| `requestCodes` | name to code, in first-use order, at most 256 |
| `stringTokens` | string to token, 1-byte tokens up to 256 entries and then 2-byte tokens up to 65,536 entries; `seenOnce` set with the cap of 65,792 strings |

**Entry points.** `format(const char *fmt, va_list)` (the whole of `out()`); `raw(const char *, size_t)` (what `vout()` and the header comments need); `flush()`; `finish()` (the destructor). `format` walks the
format: a literal run goes through the state machine; `%g` calls `number(double, false)`; `%d`/`%i` call `number(long long, true)`; `%s` calls `text(const char *)`. Any other directive is `CODE_BUG` and ends the call.

**Emission rules (D3).** `number`: inside an open array it is held; outside, an integral finite value within 32 bits that is not negative zero is `0200+w` and `w+1` value bytes, anything else `0244` and four bytes. `]`:
if every held element came from `%g` the array is `0310+l` with its count and 4 bytes per element; otherwise `[`, one number token per element, `]`. A word is a request: the first use writes `0314 code <string>`, every
use `0246 code`. A string (the text between its quotes, decoded with `ribDecodeString`): up to 15 bytes `0220+n`, else `0240+(k-1)` and `k` length bytes; on its second use and when it is 4 bytes or longer, and the table
has room, `0315` (token below 256) or `0316` and then the string; afterwards `0317`/`0320` and the token.

**Invariants.** The bytes written for a call read back, through the reader, to the call's values: for every `%g` the float is the same bit pattern; for every `%d` the same integer (up to 2^24 exactly, then the float
nearest); for every string the same bytes up to a NUL. A comment is written as the ASCII it was. After `finish()` no byte is held.

## 5. Writer controls (`ribOut.cpp`)

| Control | Values | Where set | Resolved |
|---|---|---|---|
| format | unset, `ascii`, `binary` | `Option "rib" "format"` (before `RiBegin` in `ri.cpp`; in a writer in `CRibOut::RiOptionV`) | when a writer is created: option, else `RIFORMAT`, else `ascii` |
| compression | unset, `none`, `gzip` | `"compression"` (unchanged), `preferCompressedRibOut` kept | option, else `RICOMPRESSION`, else none; a `.gz`, `.z`, `.Z` name forces gzip |
| asciistyle | unset, a set of `indented`, `wide` (comma list) | `Option "rib" "string asciistyle"` | option, else `RIASCIISTYLE`, else none |

A binary writer ignores `asciistyle`. Unknown values: the option is an error naming it (as `compression` today); the environment value is one warning and the default (D7).

`CRibOut` new members: `bool binary`, `CRibBinaryEncoder *encoder`, `bool indented`, `int blockDepth`, `bool atLineStart`.

## 6. Capability object (`SCapabilityRib` in `capabilities.h`)

`formats` (vector of string), `compressions`, `asciiStyles`, copied from `ribOutFormats.h`; written as the required JSON object `rib` and the text line (contract: capabilities-rib.md).

## 7. Converter run (`ribconvert`)

`options { format, gzip, inlineArchives, archiveDirectories[], outputName | stdout, inputs[] (default one: "-") }`; for each input (and each inlined archive) one `CRibInputFilter`, one byte scanner and the emitter (text or `CRibBinaryEncoder`); an error count; no parse, no `RiBegin`. Exit 0, 1 or 255.

## 8. Test doubles and seams

- `CCallLog` (`tests/rib_binary/`): a `CRiInterface` that records every call as a line (name, then each argument in a canonical text form with floats as their bit pattern); text and binary forms of a scene are equal when their logs are.
- The vector encoder (`tests/rib_binary/vector_encoder.h`): written from Table C.1 with no include of the product's encoder; every width and boundary has a named vector.
- `ribSetInputChunkLimit(size_t)`: the chunk seam, null (0) in production.
