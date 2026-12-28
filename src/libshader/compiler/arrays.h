/**
 * Project: openRender
 *
 * File: arrays.h
 *
 * Description:
 *   The RSL 2.0 whole-array expressions of layer 1 (spec 044, contracts/language.md section 6): `b = a` (acopy), `a == b` and `a != b`
 *   (acmp), the six array builtins on a fixed array (arraylength and capacity fold to the length; resize, reserve, push and pop are
 *   refused), and the checks that keep a whole array out of every other operator, out of `?:` and out of a builtin that takes none.
 *   At the RSL 1 level a whole-array assignment or comparison keeps its bytes (the first element only) and the compiler warns.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef COMPILER_ARRAYS_H
#define COMPILER_ARRAYS_H

#include "expression.h"
#include <string>

// True when the expression is the bare name of an array variable (not one of its elements)
bool isWholeArray(CExpression *e);

// The length of the array a variable stands for when its code is generated: a formal `float v[]` of a function being inlined is its actual (the
// formal's own length is the placeholder 1); any other variable is itself. A null variable has length 0 (it is never one: the callers hold arrays)
int resolvedArrayLength(const CVariable *v);

// The variable an array name stands for when its code is generated: through a formal's mapping to its actual (any chain of calls) and through an `extern` to the
// variable it names. Any other variable is itself. Spec 044 (Phase 9): what decides whether an array is resizable, and the depth of the varying regions it
// was declared at
CVariable *arrayRoot(CVariable *v);
bool isResizableArray(CVariable *v);

// A local array declaration `T name[length]` or `T name[]` (rsloVariableIdentifierList). `length` is the expression between the brackets, null for `[]`; it is
// consumed. Makes the variable and puts it in the declaration list. A constant length is the fixed array it always was (null: nothing to execute); `[]` and a uniform
// computed length at the RSL 2.0 level are a resizable array, and the expression returned is what the declaration executes each time it is reached
CExpression *declareLocalArray(const char *name, CExpression *length);

// Spec 044 (Phase 11), for structs.cpp: a constant number as a length reads it (a literal or a negated one); the R19 error of a layer-1 construct in a parameter's
// default (once per construct: `reported`; true when it reported now); the items per element of a leaf of a resizable array of structs (1 for any other variable);
// the length in elements a fixed array has beside a resizable one (its items divided by the other's items per element); the name of an array for a message (`a`
// for the leaf `a[]->x`)
bool constantNumberOf(CExpression *e, double &v);
bool refuseLayer1InDefault(bool &reported, const CSourceLocation &where, const char *what);
int itemsPerElement(const CVariable *root);
int fixedElements(const CVariable *fixed, const CVariable *resizableRoot);
std::string arrayDisplayName(const CVariable *v);

// The name a diagnostic gives the element type of an array of that type: float, color, point, vector, normal, matrix, string
const char *arrayElementTypeName(int type);

// `b = a` where b is an array. Returns nullptr when the ordinary path applies (the right side is not a whole array, or the level is
// RSL 1, where a warning is given and the bytes stay what they were); otherwise the copy, or a null expression after an error.
CExpression *makeArrayAssignment(CVariable *dst, CExpression *rhs, bool quiet = false);

// `a == b` and `a != b` where either side is a whole array. Returns nullptr when the ordinary path applies (neither side is a
// whole array, or the level is RSL 1, where a warning is given). Takes the operands when it returns an expression.
CExpression *makeArrayComparison(CExpression *a, CExpression *b, bool notEqual);

// A whole array as an operand of an operator other than `=`, `==` and `!=`, or of `?:`: at the RSL 2.0 level the error
// `a whole array cannot be used with "<op>": "<a>"`. True when an operand is one (the caller returns a null expression).
bool refuseWholeArrayOperand(CExpression *a, CExpression *b, const char *op);
bool refuseWholeArrayOperand(CExpression *a, CExpression *b, CExpression *c, const char *op);

// The spelling of the operator a getOperation() call was made for, from its float opcode
const char *operatorSpelling(const char *opcodeFloat);

// At the RSL 2.0 level, a whole array among the arguments of a builtin that takes none in that place is an error naming the builtin.
// `prototype` is the builtin's (uppercase letters are output variables or arrays and take one).
void checkBuiltinArrayArguments(const char *name, const char *prototype, CList<CExpression *> *arguments);

// A resizable array given to a builtin or a DSO operand: they take no resizable array, at the RSL 2.0 level the error `"<name>" does not take a resizable array: "<a>"`.
// The first form reads the arrays that are resizable as declared (the parse), the second those a formal or an extern turned out to be (the call being generated);
// true when it reported
bool refuseResizableArguments(const char *name, CList<CExpression *> *arguments, const CSourceLocation &where);

// The six names of layer 1 (arraylength, capacity, resize, reserve, push, pop)
bool isArrayBuiltinName(const char *name);

// A call of one of the six names with no user function of that name (RSL 2.0 level): the expression, or a null expression after an
// error. Consumes the parameters.
CExpression *makeArrayBuiltinCall(const char *name, CList<CExpression *> *parameters);

// The RSL 1 level: the hint that follows the "not found" error of a call of one of the six names
void hintArrayBuiltin(const char *name);

#endif // COMPILER_ARRAYS_H
