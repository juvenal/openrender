# Contract: The Film Table, Integrator Interface 2.2.0 (`src/ri/transport/film.h`)

Strict C17, the same header as spec 042's `OrTransportFilm`. Spec 042's hand-off text ("064 appends a commit, a layout query and the filter") is amended:
the commit is the Hiders' host's (`hider-host.md`), not a member of the film table (maintainer's answer, Q1 of the clarify pass).

## Appended after `writeSamples`

```c
typedef struct OrFilmLayout {
        uint32_t structSize;
        int numExtraChannels;
        int numExtraCompChannels;
        int numExtraNonCompChannels;
        const int *sampleOrder;          /* 2 * numExtraChannels ints: variable entry, number of samples */
        const int *compChannelOrder;     /* 4 * numExtraCompChannels ints: offset, number of samples, matte mode, variable entry */
        const int *nonCompChannelOrder;  /* 4 * numExtraNonCompChannels ints, the same four fields */
        const float *sampleDefaults;     /* the per-sample defaults of every extra channel, back to back (numExtraSamples floats) */
} OrFilmLayout;

typedef float (*OrFilmFilterFunction)(float x, float y, float xwidth, float ywidth);

typedef struct OrFilmFilter {
        uint32_t structSize;
        float width, height;
        int mode;                        /* 0 precomputed kernel, 1 continuous function: the values of COptions::FILTER_MODE_* */
        const float *kernel;             /* precomputed: (pixelXsamples + 2 xSampleOffset) * (pixelYsamples + 2 ySampleOffset) floats, row by row */
        OrFilmFilterFunction function;   /* never NULL */
} OrFilmFilter;

typedef struct OrFilmDeepOutput {
        uint32_t structSize;
        void *context;
        float threshold;
        int64_t (*beginTile)(void *context);
        int (*endTile)(void *context, int64_t position, int tileIndex, const float *data, int64_t numFloats);
} OrFilmDeepOutput;

/* in OrTransportFilm, after writeSamples: read only when structSize covers them */
const OrFilmLayout *layout;
const OrFilmFilter *filter;
const OrFilmDeepOutput *deepOutput;   /* the hider's film only (Q6); NULL in the film passed to `render` */
```

`<stdint.h>` for the integer types; no C++ header. A 2.1.0 film (its `structSize` stops after `writeSamples`) reads as "no layout, no filter, no deep
output". The 2.1.0 offsets and sizes of every existing struct do not move (`Direct_AbiLayout` keeps them and gains the new offsets).

## Semantics

- **Layout and filter** are filled in every film, for the whole frame: the film the host gives a hider and the film a hider (or the direct frame consumer)
  builds for `render`. They are views of the display set-up's arrays and the kernel; the pointers equal the statics' (`HiderFilm_Layout`).
- **`beginTile`** takes the deep shadow file's lock and returns the tile's byte position (`ftell`); it returns a negative number and takes no lock when the
  frame has no deep shadow file. **`endTile`** writes `numFloats` floats at the file's current position with the core's `writeFloat32Array`, records the
  index entries of `tileIndex` (`position`, and the byte count since `position`) as `int`s, and releases the lock. A failed write reports one `CODE_SYSTEM`
  error, records no index entry and releases the lock (research R7, Q7). Exactly one `endTile` follows each successful `beginTile`, on the same thread.
- **`threshold`** is the deep shadow threshold of the frame (`tsmThreshold`).
- **Filled in the hider's film only:** `deepOutput`. A film passed to an integrator's `render` has `deepOutput == NULL`; a later spec (050) may fill it
  as a MINOR step.

## Version and the documents

`OR_INTEGRATOR_ABI_VERSION` becomes `OR_ABI_VERSION(2, 2, 0)` with the history row: "2.2.0 | Spec 064. Additive: `OrFilmLayout`, `OrFilmFilter` and
`OrFilmDeepOutput` after `writeSamples` in `OrTransportFilm` (read when `structSize` covers them); a 2.1.0 integrator and a 2.1.0 film are unchanged."
The row, `DEVNOTES_DETAILS/PLUGIN_ABI.md`'s table, `DIRECT_INTEGRATOR.md` and the guide agree (`PluginAbi_DocPaths`, `Direct_DocPaths`). `orender
--capabilities` prints the macro (`capabilities.cpp:187`), so it reports 2.2.0 with no edit of that file.

## Tests that pin 2.1.0 and move (each edit shown to the maintainer before it is written, no expectation weakened)

`tests/direct/direct_layout_c17.c` (the `_Static_assert` on the version; gains the new structs' sizes), `tests/direct/test_abi_layout.cpp` (the version
text and the table row; the 2.1.0 offsets stay asserted), `tests/direct/test_table_checks.cpp`, `tests/direct/check_doc_paths_mutation.cmake` (its
`REPLACE "The integrator ABI version 2.1.0"` mutation), `tests/unit/registry/integrator_doubles.cpp` (its 2.1.0 table comment and a 2.2.0 case).
