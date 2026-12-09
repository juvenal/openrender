# `oshader -d debug` before and after the removal of the preprocessor traces (O-9), macOS

A review item for Checkpoint 1, not a reference (no test reads it). Decided at Checkpoint 0: `-d debug` stays as it is, so the traces show only with `ORENDER_INSTR_LEVEL=debug`; the second run of each file is that run. `debug_before_macos.txt` is Phase 0 (4,511 lines), `debug_after_macos.txt` is this phase.

```diff
@@ -7,4505 +7,4 @@
 --- stdout
 --- stderr
 Compiling cel.sl
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <TC> with <1>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <asm> with <;
-#pragma asm
-_PARAM_
-#pragma endasm
->
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__LINE__> with <ƒ>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__FILE__> with <„>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__TIME__> with <…>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__DATE__> with <†>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__NOW__> with <‡>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__NEXT__> with <ˆ>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__PREV__> with <‰>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__ARG_STRING__> with <0>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__ASM_EXPAND__> with <0>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__COMMENT_RECURSE__> with <0>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__MACRO_RESCAN__> with <0>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__MACRO_STACK__> with <0>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <__TRIGRAPH__> with <0>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1165: lookup: __EOL_COMMENT__ - 
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1182: NOT found.
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1165: lookup: OPENRENDER - 
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1182: NOT found.
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp2.c:1245: sbind: name <OPENRENDER> with <1>
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp3.c:573: inc_open: shaders/cel.sl
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp4.c:158: gettoken:
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp4.c:353:  in comment
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp4.c:450:  returning: < > type:  
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp4.c:574: puttoken: < >
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp4.c:158: gettoken:
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp4.c:450:  returning: <
-> type: 
-
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp4.c:574: puttoken: <
->
-[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp4.c:158: gettoken:
... (every removed line is a `[T] [DEBUG] <WT>/src/libshader/compiler/preproc/pp*.c:<line>: ...` trace)
```

Counts:

- lines removed: 4501
- lines added: 0
- removed lines that do not start with a `[T] [DEBUG] <WT>/.../preproc/pp*.c` marker: 412, all continuation lines of multi-line trace messages (the text of a macro body or a token printed inside a trace: `type: `, `>`, `#pragma asm`, blank lines). `diff` reports one hunk: the whole difference is the removed traces, nothing else changed, and the first run (no `ORENDER_INSTR_LEVEL`) is identical.
