/**
 * Project: openRender
 *
 * File: arrays.h
 *
 * Description:
 *   The RSL 2.0 whole-array expressions of layer 1 (spec 044, contracts/language.md section 6): `b = a` (acopy), `a == b` and `a != b`
 *   (acmp), the six array builtins on a fixed array (arraylength and capacity fold to the length; resize, reserve, push and pop are
 *   refused), and the checks that keep a whole array out of every other operator, out of `?:` and out of a builtin that takes none.
 *   The same at the RSL 1 level (GitHub #405): the whole array is copied or compared, and the object says language 2.0, as RISpec 3.2 defines no such operation.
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

// `b = a` where b is an array. Returns nullptr when the ordinary path applies (the right side is not a whole array); otherwise the copy, or a
// null expression after an error. The same at the RSL 1 and the RSL 2.0 level (GitHub #405): the statement makes the object say 2.0.
CExpression *makeArrayAssignment(CVariable *dst, CExpression *rhs, bool quiet = false);

// `a = 2` (a whole array on the left, a value that is not a whole array on the right) and `x = a` (a whole array assigned to a variable that is not an array):
// an error at the RSL 1 and the RSL 2.0 level (GitHub #405; RISpec 3.3 section 11 defines assignment between arrays only, and PRMan 14 rejects an array assigned to a
// non-array). Returns true after the error, with `rhs` deleted by the caller.
bool refuseArrayScalarAssignment(CVariable *dst, CExpression *rhs);

// `a == b` and `a != b` where either side is a whole array. Returns nullptr when the ordinary path applies (neither side is a
// whole array). Takes the operands when it returns an expression. The same at both levels (GitHub #405).
CExpression *makeArrayComparison(CExpression *a, CExpression *b, bool notEqual);

// A whole array as an operand of an operator other than `=`, `==` and `!=`, or of `?:`: at the RSL 2.0 level the error
// `a whole array cannot be used with "<op>": "<a>"`. True when an operand is one (the caller returns a null expression).
bool refuseWholeArrayOperand(CExpression *a, CExpression *b, const char *op);
bool refuseWholeArrayOperand(CExpression *a, CExpression *b, CExpression *c, const char *op);

// The spelling of the operator a getOperation() call was made for, from its float opcode
const char *operatorSpelling(const char *opcodeFloat);

// A whole array where one value is wanted (the operand of a cast or a condition, an index, an initialiser item, a returned value, the right side of a compound
// assignment), and the target of `+=`, `-=`, `*=`, `/=`, `++` and `--` (GitHub #499): at both levels the error `a whole array cannot be used with "<what>": "<a>"`,
// RISpec 3.2 section 11.6 (arrays are not atomic) and section 13.1. True after the error; the expression is not deleted, the compile fails at the end.
bool refuseWholeArrayValue(CExpression *e, const char *what);
bool refuseWholeArrayUpdate(CVariable *dst, CExpression *rhs, const char *op);
// GitHub #499: the operands of a binary rule that the rule is about to consume. When either is a whole array both are deleted and a null expression is
// returned (the error is reported); otherwise nullptr and the operands are untouched.
CExpression *refusedWholeArrayOperands(CExpression *a, CExpression *b, const char *op);
// GitHub #499: one argument of a call of the user function `name` against its formal (RISpec 3.2 section 14.2): a value goes to a value formal and an
// array to an array formal. One error, the argument is kept.
void refuseArgumentShape(const CVariable *parameter, CExpression *argument, const char *name);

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
