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
- Logical `&&`, `||` and `~` (not). `!` on its own is not an operator.
- Integer operators `&` (and), `|` (or) and `^` (exclusive or, not a power).
- `=~` compares two strings for equality; it does not match patterns (GitHub #143).
- Numbers and `'string literals'`.
- `defined(name)` tests whether a value exists, written without `$`: `defined(user:level)`. With `$` it evaluates the value instead (GitHub #143).
- `concat(e1, e2)` joins two strings.

Put parentheses around every comparison and every product. The operators do not bind in the usual order: `&&` and `||` bind
more tightly than the comparisons, so `$user:a == 2 && $user:b == 3` is read as `$user:a == (2 && $user:b) == 3`, and `/` binds
less tightly than `*`, so `8 / 2 * 2` is 2 (GitHub #142). Write `($user:a == 2) && ($user:b == 3)` and `((8 / 2) * 2)`.
{.warn}

## C API

```
RtVoid RiIfBegin(const char *expr, ...);
RtVoid RiIfBeginV(const char *expr, RtInt n, RtToken tokens[], RtPointer parms[]);
RtVoid RiElseIf(const char *expr, ...);
RtVoid RiElseIfV(const char *expr, RtInt n, RtToken tokens[], RtPointer parms[]);
RtVoid RiElse(void);
RtVoid RiIfEnd(void);
```
