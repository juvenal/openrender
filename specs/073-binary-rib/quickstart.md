# Quickstart: seeing each story work

Prerequisites: a build of the branch (`cpujob 073-build cmake --build build --config Release -j4`) and the scenes in `examples/rib/`. Every build and test goes through `~/.claude/bin/cpujob`. Expected outcomes are the spec's success criteria.

1. **Convert a scene to binary and back (US5, US3).**
   `build/src/ribconvert/ribconvert --binary examples/rib/teapot.rib -o /tmp/teapot-bin.rib`, then `build/src/ribconvert/ribconvert --ascii /tmp/teapot-bin.rib | head`. The binary file is smaller than the text file (SC-007) and the text read back parses to the same scene; text to text is the input unchanged, comments included.
2. **Render a binary scene (US1).** `build/src/orender/orender /tmp/teapot-bin.rib` writes the same image as the text scene (compare with `examples/rib/` output).
3. **Mixed and gzip input (US2).** `gzip -c /tmp/teapot-bin.rib > t.rib.gz` and render it; concatenate a text header with the binary body and render it; read a binary file from `cat t.rib | orender -`.
4. **Write binary from a render's RIB output (US3, US4).** `RIFORMAT=binary RICOMPRESSION=gzip` set in the environment and a C program that calls `RiBegin("out.rib")`: the file is binary and gzip. `Option "rib" "format" ["ascii"]` before `RiBegin` overrides the variable.
5. **Style (US6).** The style belongs to the writer: set `RIASCIISTYLE=indented` (or `Option "rib" "asciistyle" ["indented"]`) for a program that writes a RIB with `RiBegin("out.rib")`: block bodies are indented by tabs; with the variable unset the output equals the starting tree's. `ribconvert` reads no style: it writes the input's own text.
   **Inline archives (US5).** `ribconvert -i -I archives scene.rib` writes the scene with every `ReadArchive` replaced by the archive; without `-i` the statement stays.
6. **Errors (US7).** `printf '\247' > bad.rib; orender bad.rib` reports `badtoken` with the file name and byte 0; a truncated binary file reports `protocolbotch`; the next request still parses.
7. **Capabilities (US8).** `orender --capabilities --json | grep -A4 '"rib"'`; `orender --events - ...` still reports schema 1.0.0.
8. **Test labels.** `cpujob 073-test ctest --test-dir build -L rib_binary -j4 --output-on-failure`, `-L rib_parse`, `-L architecture`, `-L '^machine_interface$'`, `-L bindings`.
