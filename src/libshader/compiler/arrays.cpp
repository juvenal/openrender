/**
 * Project: openRender
 *
 * File: arrays.cpp
 *
 * Description:
 *   The RSL 2.0 whole-array expressions of layer 1 (spec 044, Phase 4). See arrays.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "arrays.h"
#include "structs.h"
#include "opcodes.h"
#include "rslo.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {

    void emit(FILE *out, const char *fmt, ...) {
        if (out == nullptr)
            return;
        va_list args;
        va_start(args, fmt);
        vfprintf(out, fmt, args);
        va_end(args);
    }

    bool atRsl2() {
        return rslo->languageLevel == SLC_LEVEL_RSL2;
    }

    // The element opcode family of an array type: f, v, m or s
    char familyOf(int type) {
        if (type & SLC_FLOAT)
            return 'f';
        if (type & SLC_VECTOR)
            return 'v';
        if (type & SLC_MATRIX)
            return 'm';
        return 's';
    }

    const char *copyOpcode(int type) {
        switch (familyOf(type)) {
            case 'f':
                return opcodeACopyF;
            case 'v':
                return opcodeACopyV;
            case 'm':
                return opcodeACopyM;
            default:
                return opcodeACopyS;
        }
    }

    const char *compareOpcode(int type) {
        switch (familyOf(type)) {
            case 'f':
                return opcodeACmpF;
            case 'v':
                return opcodeACmpV;
            case 'm':
                return opcodeACmpM;
            default:
                return opcodeACmpS;
        }
    }

    // R19: no layer-1 opcode runs in the init code of a parameter default. Reported once per construct, in the variable-collection traversal.
    void refuseInDefault(bool &reported, const CSourceLocation &where, const char *what) {
        if (!rslo->generatingInit || !rslo->collectingVariables || reported)
            return;
        reported = true;
        rslo->errorAt(where, "%s cannot be used while the default of a shader parameter is computed\n", what);
    }

    // `b = a` of two fixed arrays: acopy b a n
    class CArrayCopyExpression : public CExpression {
        public:
            CArrayCopyExpression(CVariable *d, CVariable *s) : CExpression(d->type & (SLC_TYPE_MASK | SLC_SUB_TYPE_MASK | SLC_UNIFORM)), dst(d), src(s), where(rslo->currentLocation()) {}

            void getCode(FILE *out, CVariable *dest) override {
                refuseInDefault(reported, where, "a whole-array assignment");
                if (dest != nullptr) {
                    rslo->error("Nested array assignments are not supported yet\n");
                    return;
                }
                emit(out, "%s\t%s %s %d\n", copyOpcode(dst->type), dst->codeName(), src->codeName(), resolvedArrayLength(dst));
            }

            CVariable *dst;
            CVariable *src;
            CSourceLocation where;
            bool reported = false;
    };

    // `a == b` (or `a != b`) of two fixed arrays of one length: acmp dest a b n, and a comparison with 0 for the second
    class CArrayCompareExpression : public CExpression {
        public:
            CArrayCompareExpression(CVariable *x, CVariable *y, bool ne) : CExpression(SLC_FLOAT | (x->type & y->type & SLC_UNIFORM)), a(x), b(y), notEqual(ne), where(rslo->currentLocation()) {}

            void getCode(FILE *out, CVariable *dest) override {
                refuseInDefault(reported, where, "a whole-array comparison");
                if (dest == nullptr) {
                    rslo->warning("Useless array comparison\n");
                    return;
                }
                if (!notEqual) {
                    emit(out, "%s\t%s %s %s %d\n", compareOpcode(a->type), dest->codeName(), a->codeName(), b->codeName(), resolvedArrayLength(a));
                    return;
                }
                CVariable *tmp = rslo->lockRegister(dest->type);
                emit(out, "%s\t%s %s %s %d\n", compareOpcode(a->type), tmp->codeName(), a->codeName(), b->codeName(), resolvedArrayLength(a));
                // not "not": that opcode is a bitwise complement; the negation is the comparison with 0. A varying result takes its 0 from a varying register: the
                // interpreter steps every operand of a varying comparison, so a literal would be read past its one cell (the outcome then depends on what follows it)
                if (dest->type & SLC_UNIFORM) {
                    emit(out, "%s\t%s %s 0\n", opcodeFloatEqual, dest->codeName(), tmp->codeName());
                }
                else {
                    CVariable *zero = rslo->lockRegister(dest->type);
                    emit(out, "%s\t%s 0\n", opcodeVUFloat, zero->codeName());
                    emit(out, "%s\t%s %s %s\n", opcodeFloatEqual, dest->codeName(), tmp->codeName(), zero->codeName());
                    rslo->releaseRegister(zero);
                }
                rslo->releaseRegister(tmp);
            }

            CVariable *a;
            CVariable *b;
            bool notEqual;
            CSourceLocation where;
            bool reported = false;
    };

    // arraylength(a) and capacity(a) of a fixed array: the length, uniform. Its place is checked (R19): it is a layer-1 builtin
    class CArrayLengthExpression : public CExpression {
        public:
            CArrayLengthExpression(const char *n, CVariable *v) : CExpression(SLC_FLOAT | SLC_UNIFORM), name(n), array(v), where(rslo->currentLocation()) {}

            void getCode(FILE *out, CVariable *dest) override {
                if (!rslo->generatingInit || !rslo->collectingVariables || reported) {
                    // fall through to the move
                }
                else {
                    reported = true;
                    rslo->errorAt(where, "\"%s\" cannot be used while the default of a shader parameter is computed\n", name.c_str());
                }
                if (dest == nullptr) {
                    rslo->warning("Useless %s expression\n", name.c_str());
                    return;
                }
                emit(out, "%s\t%s %d\n", opcodeMoveFloatFloat, dest->codeName(), resolvedArrayLength(array));
            }

            std::string name;
            CVariable *array;
            CSourceLocation where;
            bool reported = false;
    };

    // The variable a layer-1 builtin's first argument names, or nullptr
    CVariable *arrayArgument(CExpression *e) {
        CVariable *v = e->getVariable();
        return (v != nullptr && (v->type & SLC_ARRAY)) ? v : nullptr;
    }

    void deleteAll(CList<CExpression *> *parameters) {
        CExpression *e;
        while ((e = parameters->pop()) != nullptr)
            delete e;
        delete parameters;
    }

} // namespace

int resolvedArrayLength(const CVariable *v) {
    // Only a CParameter maps (a function's formal while the function is inlined; a shader parameter never does)
    while (const auto *p = dynamic_cast<const CParameter *>(v)) {
        if (p->mapping == nullptr)
            break;
        v = p->mapping;
    }
    return v != nullptr ? v->numItems : 0;
}

bool isWholeArray(CExpression *e) {
    return e != nullptr && arrayArgument(e) != nullptr;
}

const char *arrayElementTypeName(int type) {
    if (type & SLC_FLOAT)
        return "float";
    if (type & SLC_MATRIX)
        return "matrix";
    if (type & SLC_STRING)
        return "string";
    if (type & SLC_VCOLOR)
        return "color";
    if (type & SLC_VPOINT)
        return "point";
    if (type & SLC_VNORMAL)
        return "normal";
    return "vector";
}

CExpression *makeArrayAssignment(CVariable *dst, CExpression *rhs) {
    if (!(dst->type & SLC_ARRAY) || !isWholeArray(rhs))
        return nullptr;

    CVariable *src = rhs->getVariable();

    if (!atRsl2()) {
        rslo->warning("assigning the array \"%s\" copies only its first element in RSL 1; compile with -std=rsl2 or copy each element\n", src->symbolName);
        return nullptr;
    }

    // From here the statement is a layer-1 use, whether or not it is accepted
    rslo->layer1Used = true;

    if (dst->type & SLC_RDONLY) {
        rslo->error("Can not assign to rdonly %s\n", dst->symbolName);
        delete rhs;
        return new CNullExpression;
    }
    if ((dst->type & SLC_TYPE_MASK) != (src->type & SLC_TYPE_MASK)) {
        rslo->error("cannot assign array \"%s\" of type %s to \"%s\" of type %s\n", src->symbolName, arrayElementTypeName(src->type), dst->symbolName, arrayElementTypeName(dst->type));
        delete rhs;
        return new CNullExpression;
    }
    if (dst->numItems != src->numItems) {
        rslo->error("cannot assign array \"%s\" of length %d to \"%s\" of length %d\n", src->symbolName, src->numItems, dst->symbolName, dst->numItems);
        delete rhs;
        return new CNullExpression;
    }
    if ((dst->type & SLC_UNIFORM) && !(src->type & SLC_UNIFORM)) {
        rslo->error("Can not assign varying to uniform %s\n", dst->symbolName);
        delete rhs;
        return new CNullExpression;
    }

    CExpression *copy = new CArrayCopyExpression(dst, src);
    delete rhs;
    return copy;
}

CExpression *makeArrayComparison(CExpression *a, CExpression *b, bool notEqual) {
    const bool wa = isWholeArray(a);
    const bool wb = isWholeArray(b);
    if (!wa && !wb)
        return nullptr;

    CVariable *va = wa ? a->getVariable() : nullptr;
    CVariable *vb = wb ? b->getVariable() : nullptr;

    if (!atRsl2()) {
        rslo->warning("comparing the array \"%s\" compares only its first element in RSL 1; compile with -std=rsl2 or compare each element\n", (wa ? va : vb)->symbolName);
        return nullptr;
    }

    rslo->layer1Used = true;

    if (!(wa && wb)) {
        rslo->error("a whole array cannot be used with \"%s\": \"%s\"\n", notEqual ? "!=" : "==", (wa ? va : vb)->symbolName);
        delete a;
        delete b;
        return new CNullExpression;
    }
    if ((va->type & SLC_TYPE_MASK) != (vb->type & SLC_TYPE_MASK)) {
        rslo->error("cannot compare array \"%s\" of type %s with \"%s\" of type %s\n", va->symbolName, arrayElementTypeName(va->type), vb->symbolName, arrayElementTypeName(vb->type));
        delete a;
        delete b;
        return new CNullExpression;
    }

    // Arrays of different lengths are not equal: folded, nothing is emitted
    if (va->numItems != vb->numItems) {
        delete a;
        delete b;
        return new CConstantTerminalExpression(SLC_FLOAT, strdup(notEqual ? "1" : "0"));
    }

    CExpression *cmp = new CArrayCompareExpression(va, vb, notEqual);
    delete a;
    delete b;
    return cmp;
}

bool refuseWholeArrayOperand(CExpression *a, CExpression *b, const char *op) {
    if (!atRsl2())
        return false;
    if (refuseStructOperand(a, b, op))
        return true;
    CVariable *v = (a != nullptr && isWholeArray(a)) ? a->getVariable() : ((b != nullptr && isWholeArray(b)) ? b->getVariable() : nullptr);
    if (v == nullptr)
        return false;
    rslo->error("a whole array cannot be used with \"%s\": \"%s\"\n", op, v->symbolName);
    return true;
}

bool refuseWholeArrayOperand(CExpression *a, CExpression *b, CExpression *c, const char *op) {
    return refuseWholeArrayOperand(a, b, op) || refuseWholeArrayOperand(c, nullptr, op);
}

const char *operatorSpelling(const char *opcodeFloat) {
    struct SSpelling {
            const char *const *opcode;
            const char *text;
    };
    static const SSpelling table[] = {
        {&opcodeAddFloatFloat, "+"},
        {&opcodeSubFloatFloat, "-"},
        {&opcodeMulFloatFloat, "*"},
        {&opcodeDivFloatFloat, "/"},
        {&opcodeAnd, "&&"},
        {&opcodeOr, "||"},
        {&opcodeFloatGreater, ">"},
        {&opcodeFloatLess, "<"},
        {&opcodeFloatEGreater, ">="},
        {&opcodeFloatELess, "<="},
        {&opcodeFloatEqual, "=="},
        {&opcodeFloatNotEqual, "!="},
        {&opcodeNegFloat, "-"},
        {&opcodeNot, "!"},
    };
    for (const SSpelling &s : table)
        if (opcodeFloat == *s.opcode)
            return s.text;
    return "operator";
}

void checkBuiltinArrayArguments(const char *name, const char *prototype, CList<CExpression *> *arguments) {
    if (!atRsl2() || arguments == nullptr || prototype == nullptr || prototype[0] == '\0' || prototype[1] != '=')
        return;

    // The prototype letter each argument matches: a letter followed by '*' or '+' repeats, '!' (a parameter list) stays, and past the
    // end the last letter stays
    const char *p = prototype + 2;
    char c = '.';
    for (CExpression *e = arguments->first(); e != nullptr; e = arguments->next()) {
        if (*p != '\0') {
            c = *p;
            const bool repeats = p[1] == '*' || p[1] == '+';
            if (!repeats && c != '!')
                p++;
        }
        if (isStructValue(e)) {
            if (refuseStructOperand(e, nullptr, name))
                return;
        }
        if (CVariable *v = arrayArgument(e)) {
            if (!(c >= 'A' && c <= 'Z')) {
                rslo->error("a whole array cannot be used with \"%s\": \"%s\"\n", name, v->symbolName);
                return;
            }
        }
    }
}

bool isArrayBuiltinName(const char *name) {
    static const char *const names[] = {"arraylength", "capacity", "resize", "reserve", "push", "pop"};
    for (const char *n : names)
        if (strcmp(name, n) == 0)
            return true;
    return false;
}

CExpression *makeArrayBuiltinCall(const char *name, CList<CExpression *> *parameters) {
    // Any call of the six is a layer-1 use, whatever its arguments (language.md section 1)
    rslo->layer1Used = true;

    CExpression *first = parameters->numItems > 0 ? (*parameters)[0] : nullptr;
    CVariable *v = first != nullptr ? arrayArgument(first) : nullptr;
    const bool query = strcmp(name, "arraylength") == 0 || strcmp(name, "capacity") == 0;

    if (first == nullptr || v == nullptr) {
        rslo->error("\"%s\" needs an array\n", name);
        deleteAll(parameters);
        return new CNullExpression;
    }
    if (query && parameters->numItems == 1) {
        CExpression *e = new CArrayLengthExpression(name, v);
        deleteAll(parameters);
        return e;
    }
    if (!query) {
        rslo->error("\"%s\" needs a resizable array; \"%s\" has the fixed length %d\n", name, v->symbolName, v->numItems);
        deleteAll(parameters);
        return new CNullExpression;
    }
    rslo->error("Function \"%s\" is not found\n", name);
    deleteAll(parameters);
    return new CNullExpression;
}

void hintArrayBuiltin(const char *name) {
    rslo->error("\"%s\" is an RSL 2.0 builtin: compile with -std=rsl2\n", name);
}
