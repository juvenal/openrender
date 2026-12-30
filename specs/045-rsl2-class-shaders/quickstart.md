# Quickstart: seeing layer 2 work

Prerequisites: a configured build (`cmake -B build -S .`, vcpkg as in `COMPILING.txt`); every build and test goes through `~/.claude/bin/cpujob <label> <command>` (at most `-j4`, sweeps `-j2`).
Nothing below is run by the plan stage.

1. **A class surface, interpreter.** Write `tests/rsl2class/shaders/matte_class.sl2`:

   ```text
   class matte_class(float Kd = 0.8) {
       uniform float scale;                      // a member, set once by construct()
       public varying float lit;                 // readable by other shaders' surface("lit", x)
       public void construct() { scale = Kd; }
       public void begin() { lit = 0; }
       public void surface(output color Ci, Oi) {
           normal Nf = faceforward(normalize(N), I);
           lit = scale; Oi = Os;
           Ci = Oi * Cs * (scale * diffuse(Nf));
       }
   }
   ```

   `oshader -std=rsl2 matte_class.sl2` writes `matte_class.rslo`; `sloinfo matte_class.rslo` shows `Class: surface`, `Entries: begin, surface`, the member `lit` as public. A render with
   `Surface "matte_class" "Kd" [0.5]` equals the classic `matte` at 0.5 within the classic test's threshold.
2. **JIT parity.** `oshader -std=rsl2 --jit matte_class.sl2` writes a `.slo` with the class node and no `matte_class` function; the same scene under `Option "shaderformat" "slo"` renders the same.
3. **Break and continue.** The probes of `tests/rsl2class/shaders/bc_*.sl2` give the hand-computed pairs of User Story 9 in both formats.
4. **Older loader pin.** `ctest --test-dir build -L rsl2_layer2 -R Fixture` runs the class fixtures through the engine loader, `sloinfo` and the `.slo` loader and checks each refuses it.
5. **Everything stays as it was.** `ctest --test-dir build -R 'Compiler_Bytes137|Shaders_BytesUnchanged|Sloinfo_Output137'` and `-L architecture`.

Expected: steps 1 to 3 green, step 4 shows the three refusals, step 5 unchanged. The end-of-converge runs (nightly-only tests, the determinism sweep, `tools/oracle.py`) are in tasks.md.
