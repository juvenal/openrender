---
title: "Conditional RIB"
---

RIB blocks can be included or skipped depending on an expression, with `IfBegin "<expr>"`, `ElseIf "<expr>"`, `Else` and `IfEnd`. Blocks nest.

```
Option "user" "string mode" "bake"
IfBegin "$Option:user:mode == 'bake'"
  Attribute "dice" "rasterorient" 0
  Attribute "cull" "backfacing" 0
  Attribute "cull" "hidden" 0
  Surface "bakingShader"
Else
  Surface "readingShader"
IfEnd
```

## Expressions

- `$name` looks up a value: `$Option:<category>:<name>`, `$Attribute:<category>:<name>`; `$user:<name>` tries the user attributes, then the user options.
- `$(expr)` looks up a name computed by a string expression.
- Arithmetic `+ - * /` and parentheses.
- Comparisons `== != < <= >= >`; strings are compared when either side is a string.
- Logical `&&` and `||`.
- Numbers and `'string literals'`.
- `defined($name)` and `concat(e1, e2)`.

## C API

```
RtVoid RiIfBegin(const char *expr, ...);
RtVoid RiIfBeginV(const char *expr, RtInt n, RtToken tokens[], RtPointer parms[]);
RtVoid RiElseIf(const char *expr, ...);
RtVoid RiElseIfV(const char *expr, RtInt n, RtToken tokens[], RtPointer parms[]);
RtVoid RiElse(void);
RtVoid RiIfEnd(void);
```
