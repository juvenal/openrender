# Contract: diagnostics of layer 2

Every row is one record (category, file, line, text) in the compile result and on `oshader`'s stderr (rows D28 to D34 are raised by the engine or the loaders, not the compiler, and reach the log as the engine's other messages do, and as records in `libRSLShade`); a refusal that names a later spec has the status `OR_STATUS_UNSUPPORTED`, the rest
`OR_STATUS_ERROR`. No malformed source ends the process (`Compiler_NoExitCorpus`). The texts below are the intent; the exact wording is fixed in phase 4 and pinned by the corpus. Each row has a
file in `tests/rsl2class/malformed/`.

| # | Condition | Category | Text (intent) | Phase |
|---|---|---|---|---|
| D1 | class with no pipeline method | language | a class shader with no pipeline method is not supported by this library version yet (planned for spec 046) | 4 |
| D2 | `diffuselighting` or `specularlighting` defined | language | method `diffuselighting` is not supported by this library version yet (planned for spec 047) | 4 |
| D3 | methods of two kinds | language | class `C` defines `surface` (a surface method) and `light` (a light method); one class is one kind | 4 |
| D4 | `surface` with `prelighting`/`lighting`/`postlighting` | language | `surface` cannot be combined with `lighting`; use one or the other | 4 |
| D5 | wrong signature | language | method `opacity` must be `opacity(output color Oi)` | 4 |
| D6 | pipeline method not `public`, or defined twice | language | pipeline method `surface` must be public / is already defined | 4 |
| D7 | `Ci`/`Oi`/`L`/`Cl` as a global inside a class | language | `Ci` is not a global inside a class; it is the output parameter of `surface` | 4 |
| D8 | `public` struct, resizable or array-of-struct member | language | public member `m` has no message-passing form yet (a basic type or fixed array only) | 4 |
| D9 | write to a `constant` member outside the init and `construct()` | language | member `k` is constant and is set only by its initialiser and `construct()` | 4 |
| D10 | `attribute()` in `construct()` | language | `attribute()` cannot be called in `construct()`; use `begin()` | 4 |
| D11 | `varying` member or varying global read in `construct()` | language | `construct()` runs before any point exists; `x` is varying | 4 |
| D12 | initialiser on a struct member | language | a struct member takes its struct's defaults; assign it in `construct()` or `begin()` | 4 |
| D13 | `this` as a value in a class | language | `this` as a value is not supported by this library version yet (planned for spec 046) | 4 |
| D14 | optional method parameter | language | a method parameter with a default is not supported by this library version yet (planned for spec 046) | 4 |
| D15 | `caller`, shader values, co-shader builtins | language | `caller` is not supported by this library version yet (planned for spec 046) | 4 |
| D16 | construct not allowed for the kind (`illuminance` outside surface/volume methods, `illuminate`/`solar` outside `light`, builtin mask) | language | the spec 059 texts, now naming the method | 4, 6 |
| D17 | member name clashes | language | member `x` is already declared (as a parameter) | 4 |
| D18 | `break N`/`continue N` through a light construct | language | see [break-continue.md](break-continue.md) | 2 |
| D19 | struct member function: call on a function result | language | a member function is called on a variable, a member or an element | 9 |
| D20 | struct member function: recursion | language | member function `f` calls itself (through `g`) | 9 |
| D21 | `private` member used outside the struct's member functions | language | member `b` of struct `S` is private | 9 |
| D22 | base struct unknown, repeated or a diamond | language | struct `B` appears twice in the ancestry of `D` | 10 |
| D23 | ambiguous base member | language | `m` is defined in both `B1` and `B2`; write `B1::m` or `B2::m` | 10 |
| D24 | implicit derived-to-base conversion | language | `D` is not converted to `B`; use `v->B` | 10 |
| D25 | `::` anywhere else | language | `::` names a base member or a global function only | 10 |
| D26 | class shader with a `reference` parameter | language | a class shader cannot take a reference parameter | 4 |
| D27 | `Pattern` statement naming a class | incapable (engine) | `Pattern` cannot bind a class shader; nothing was bound | 6 |
| D28 | member named in a RIB statement | engine | the existing unknown-parameter error | 5 |
| D29 | class record in an object below 2.2 / 2.4 | loader | RSL class record in an object of format `<v>` | 5 |
| D30 | entry with no section, or section with no entry | loader | class entry `<name>` has no code | 5 |
| D31 | `member` word without a class record | loader | member variable in an object that has no class record | 5 |
| D32 | class `.slo` missing an entry function | loader | class shader `<name>`: entry function `<name>.<entry>` is missing | 7 |
| D33 | resizable member left non-empty by `construct()` (Q24: kept, the data is per-call memory) | runtime (once per shader), `CODE_CONSISTENCY` warning, a record in `libRSLShade` | `construct()` cannot leave data in a resizable member; it is emptied | 5 |
| D34 | a lookup made while `construct()` runs answers a moving coordinate system (FR-041) | `CODE_CONSISTENCY` warning, once per shader; a record in `libRSLShade` | construct() of shader `<name>` read a coordinate system that moves during the shutter; the value it stores is the one at shutter open and is not updated. Compute it in begin() or a method (in a varying member where it must be exact) | 5 |
| D35 | `public` or `private` before a function outside any class or struct body (the `method.sl` shape of spec 044's detection) | language | `public` and `private` are accepted only inside a class or a struct; this function is not a method | 4 |
| D36 | a class member's initialiser is not a constant (FR-010) | language | the initialiser of member `m` must be a constant (proposed wording, Q28: the member form of 044's struct text "the default of struct member `m` must be a constant"; the maintainer approves it before it is written) | 4 |

Rows D1 and D13 to D15 stay after this spec as permanent kinds; the seven that named spec 045 (class shader, method, struct member function, inheritance, `this`, `::`, `private`) are removed and
the scan of FR-027 enforces it.
