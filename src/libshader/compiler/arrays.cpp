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
#include <algorithm>
#include <cmath>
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

    // The value of a constant number: a literal, or a literal negated (`-1`: the grammar does not fold it, and CExpression::value() of a negation is false)
    bool constantNumber(CExpression *e, double &v) {
        char text[256];
        if (e->value(text)) {
            v = atof(text);
            return true;
        }
        if (const auto *u = dynamic_cast<const CUnaryExpression *>(e)) {
            if (u->opcode == opcodeNegFloat && u->first != nullptr && constantNumber(u->first, v)) {
                v = -v;
                return true;
            }
        }
        return false;
    }

    // An array whose kind (fixed or resizable) and length are known only when the call that inlines the function is generated: a resizable array, an unsized
    // formal `T v[]` and an extern
    bool openKind(const CVariable *v) {
        return v->resizable || v->unsized || (v->type & SLC_EXTERN) != 0;
    }

    // A formal of a function or an extern: what it stands for is known when a call is generated
    bool deferredKind(const CVariable *v) {
        return (v->type & SLC_EXTERN) != 0 || (dynamic_cast<const CParameter *>(v) != nullptr && !(v->type & SLC_PARAMETER));
    }

    // The opcode of an element family
    const char *familyOpcode(int type, const char *f, const char *v, const char *m, const char *s) {
        switch (familyOf(type)) {
            case 'f':
                return f;
            case 'v':
                return v;
            case 'm':
                return m;
            default:
                return s;
        }
    }

    // Where the call that gave a formal its actual is: the last formal of the chain from `v` to the variable it stands for (its mapping is the variable)
    CSourceLocation boundLocation(const CVariable *v, const CSourceLocation &fallback) {
        const CParameter *last = nullptr;
        for (int guard = 0; v != nullptr && guard < 256; ++guard) {
            const auto *p = dynamic_cast<const CParameter *>(v);
            if (p == nullptr || p->mapping == nullptr)
                break;
            last = p;
            v = p->mapping;
        }
        if (last != nullptr && last->boundAt.line != 0)
            return last->boundAt;
        return fallback;
    }

    // A call that changes the length of an array (push, pop, resize, reserve, a whole-array assignment): the array's variable when it is resizable and the
    // varying-region check (language.md section 7) passes, null after the one error (reported once per construct, in the collecting traversal)
    CVariable *lengthChangeTarget(const char *what, CVariable *v, const CSourceLocation &where, bool &reported) {
        CVariable *root = arrayRoot(v);
        if (root == nullptr || !(root->type & SLC_ARRAY))
            return nullptr;
        if (!root->resizable) {
            if (rslo->collectingVariables && !reported) {
                reported = true;
                rslo->errorAt(boundLocation(v, where), "\"%s\" needs a resizable array; \"%s\" has the fixed length %d\n", what, arrayDisplayName(root).c_str(), root->numItems);
            }
            return nullptr;
        }
        if (rslo->varyingDepth > root->declDepth) {
            if (rslo->collectingVariables && !reported) {
                reported = true;
                rslo->errorAt(where, "\"%s\" on \"%s\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")\n", what, arrayDisplayName(v).c_str());
            }
            return nullptr;
        }
        return root;
    }

    // The declaration of a resizable array, executed each time it is reached: `rareset a 1`, then `raresize a n` for `T a[n]`
    class CResizableDeclaration : public CExpression {
        public:
            CResizableDeclaration(CVariable *v, CExpression *n) : CExpression(SLC_NONE | SLC_UNIFORM), var(v), length(n != nullptr ? getConversion(SLC_FLOAT | SLC_UNIFORM, n) : nullptr), where(rslo->currentLocation()) {}
            ~CResizableDeclaration() override { delete length; }

            void getCode(FILE *out, CVariable * /*dest*/) override {
                var->declDepth = rslo->varyingDepth;
                refuseInDefault(reported, where, "a resizable array");
                emit(out, "%s\t%s 1\n", opcodeRAReset, var->codeName());
                if (length != nullptr) {
                    CVariable *n = evaluateOperand(out, SLC_FLOAT | SLC_UNIFORM, length);
                    emit(out, "%s\t%s %s\n", opcodeRAResize, var->codeName(), n->codeName());
                    if (n->type & SLC_LOCKED)
                        rslo->releaseRegister(n);
                }
            }

            CVariable *var;
            CExpression *length;
            CSourceLocation where;
            bool reported = false;
    };

    // push(a, v): rapush a v. The value is evaluated first (a register), then the array changes
    class CResizablePush : public CExpression {
        public:
            CResizablePush(CVariable *a, CExpression *v) : CExpression(SLC_NONE | SLC_UNIFORM), array(a), where(rslo->currentLocation()) {
                if ((a->type & SLC_UNIFORM) && !(v->type & SLC_UNIFORM))
                    rslo->error("Can not assign varying to uniform %s\n", a->symbolName);
                value = getConversion(a->type & (SLC_TYPE_MASK | SLC_UNIFORM), v);
            }
            ~CResizablePush() override { delete value; }

            void getCode(FILE *out, CVariable * /*dest*/) override {
                refuseInDefault(reportedDefault, where, "\"push\"");
                CVariable *root = lengthChangeTarget("push", array, where, reported);
                if (root == nullptr)
                    return;
                CVariable *v = evaluateOperand(out, root->type, value);
                emit(out, "%s\t%s %s\n", familyOpcode(root->type, opcodeRAPushF, opcodeRAPushV, opcodeRAPushM, opcodeRAPushS), array->codeName(), v->codeName());
                if (v->type & SLC_LOCKED)
                    rslo->releaseRegister(v);
            }

            CVariable *array;
            CExpression *value;
            CSourceLocation where;
            bool reported = false;
            bool reportedDefault = false;
    };

    // pop(a): rapop dest a
    class CResizablePop : public CExpression {
        public:
            explicit CResizablePop(CVariable *a) : CExpression(a->type & (SLC_TYPE_MASK | SLC_SUB_TYPE_MASK | SLC_UNIFORM)), array(a), where(rslo->currentLocation()) {}

            void getCode(FILE *out, CVariable *dest) override {
                refuseInDefault(reportedDefault, where, "\"pop\"");
                CVariable *root = lengthChangeTarget("pop", array, where, reported);
                if (root == nullptr)
                    return;
                CVariable *target = dest;
                CVariable *temp = nullptr;
                if (target == nullptr) {
                    temp = rslo->lockRegister(type);
                    target = temp;
                }
                emit(out, "%s\t%s %s\n", familyOpcode(root->type, opcodeRAPopF, opcodeRAPopV, opcodeRAPopM, opcodeRAPopS), target->codeName(), array->codeName());
                if (temp != nullptr)
                    rslo->releaseRegister(temp);
            }

            CVariable *array;
            CSourceLocation where;
            bool reported = false;
            bool reportedDefault = false;
    };

    // resize(a, n) and reserve(a, n): raresize a n, rareserve a n
    class CResizableLength : public CExpression {
        public:
            CResizableLength(const char *n, CVariable *a, CExpression *len) : CExpression(SLC_NONE | SLC_UNIFORM), name(n), array(a), where(rslo->currentLocation()) {
                if (!(len->type & SLC_UNIFORM)) {
                    rslo->error("the length of \"%s\" must be uniform\n", a->symbolName);
                    delete len;
                    return;
                }
                double v = 0;
                if (name == "resize" && constantNumber(len, v)) {
                    if (std::floor(v) < 0)
                        rslo->error("the length %d given to \"resize\" is below 0\n", (int)std::floor(v));
                }
                length = getConversion(SLC_FLOAT | SLC_UNIFORM, len);
            }
            ~CResizableLength() override { delete length; }

            void getCode(FILE *out, CVariable * /*dest*/) override {
                refuseInDefault(reportedDefault, where, ("\"" + name + "\"").c_str());
                CVariable *root = lengthChangeTarget(name.c_str(), array, where, reported);
                if (root == nullptr || length == nullptr)
                    return;
                CVariable *n = evaluateOperand(out, SLC_FLOAT | SLC_UNIFORM, length);
                emit(out, "%s\t%s %s\n", name == "resize" ? opcodeRAResize : opcodeRAReserve, array->codeName(), n->codeName());
                if (n->type & SLC_LOCKED)
                    rslo->releaseRegister(n);
            }

            std::string name;
            CVariable *array;
            CExpression *length = nullptr;
            CSourceLocation where;
            bool reported = false;
            bool reportedDefault = false;
    };

    // `b = a` of two arrays: acopy b a n of two fixed ones; with a resizable side (Phase 9) racopy (both resizable), rafill (a fixed array into a resizable one)
    // or radrain (a resizable array into a fixed one, the lengths compared at run time)
    class CArrayCopyExpression : public CExpression {
        public:
            // `quiet`: one leaf of a whole array of structs after the first, whose errors are the first leaf's (all leaves say the same thing)
            CArrayCopyExpression(CVariable *d, CVariable *s, bool quiet = false) : CExpression(d->type & (SLC_TYPE_MASK | SLC_SUB_TYPE_MASK | SLC_UNIFORM)), dst(d), src(s), where(rslo->currentLocation()), reported(quiet), reportedChange(quiet) {}

            void getCode(FILE *out, CVariable *dest) override {
                refuseInDefault(reported, where, "a whole-array assignment");
                if (dest != nullptr) {
                    rslo->error("Nested array assignments are not supported yet\n");
                    return;
                }
                CVariable *rd = arrayRoot(dst);
                CVariable *rs = arrayRoot(src);
                const bool dr = rd != nullptr && rd->resizable;
                const bool sr = rs != nullptr && rs->resizable;
                if (!dr && !sr) {
                    emit(out, "%s\t%s %s %d\n", copyOpcode(dst->type), dst->codeName(), src->codeName(), resolvedArrayLength(dst));
                    return;
                }
                if (dr && lengthChangeTarget("=", dst, where, reportedChange) == nullptr)
                    return;
                if (dr && sr)
                    emit(out, "%s\t%s %s\n", familyOpcode(dst->type, opcodeRACopyF, opcodeRACopyV, opcodeRACopyM, opcodeRACopyS), dst->codeName(), src->codeName());
                else if (dr)
                    emit(out, "%s\t%s %s %d\n", familyOpcode(dst->type, opcodeRAFillF, opcodeRAFillV, opcodeRAFillM, opcodeRAFillS), dst->codeName(), src->codeName(), fixedElements(src, rd));
                else
                    emit(out, "%s\t%s %d %s\n", familyOpcode(dst->type, opcodeRADrainF, opcodeRADrainV, opcodeRADrainM, opcodeRADrainS), dst->codeName(), fixedElements(dst, rs), src->codeName());
            }

            CVariable *dst;
            CVariable *src;
            CSourceLocation where;
            bool reported;
            bool reportedChange;
    };

    // `a == b` (or `a != b`) of two fixed arrays of one length: acmp dest a b n, and a comparison with 0 for the second
    class CArrayCompareExpression : public CExpression {
        public:
            CArrayCompareExpression(CVariable *x, CVariable *y, bool ne) : CExpression(SLC_FLOAT | (x->type & y->type & SLC_UNIFORM)), a(x), b(y), notEqual(ne), where(rslo->currentLocation()) {}

            // The comparison of the two arrays into `into`: acmp of two fixed arrays of one length, racmp (a length operand each: -1 for a header) with a resizable side
            void compare(FILE *out, CVariable *into) {
                CVariable *ra = arrayRoot(a);
                CVariable *rb = arrayRoot(b);
                const bool resizable = (ra != nullptr && ra->resizable) || (rb != nullptr && rb->resizable);
                if (!resizable) {
                    // Arrays of different lengths are not equal (a formal's length is known now): a constant
                    if (resolvedArrayLength(a) != resolvedArrayLength(b)) {
                        emit(out, "%s\t%s 0\n", (into->type & SLC_UNIFORM) ? opcodeMoveFloatFloat : opcodeVUFloat, into->codeName());
                        return;
                    }
                    emit(out, "%s\t%s %s %s %d\n", compareOpcode(a->type), into->codeName(), a->codeName(), b->codeName(), resolvedArrayLength(a));
                    return;
                }
                emit(out, "%s\t%s %s %s %d %d\n", familyOpcode(a->type, opcodeRACmpF, opcodeRACmpV, opcodeRACmpM, opcodeRACmpS), into->codeName(), a->codeName(), b->codeName(),
                     (ra != nullptr && ra->resizable) ? -1 : fixedElements(a, rb), (rb != nullptr && rb->resizable) ? -1 : fixedElements(b, ra));
            }

            void getCode(FILE *out, CVariable *dest) override {
                refuseInDefault(reported, where, "a whole-array comparison");
                if (dest == nullptr) {
                    rslo->warning("Useless array comparison\n");
                    return;
                }
                if (!notEqual) {
                    compare(out, dest);
                    return;
                }
                CVariable *tmp = rslo->lockRegister(dest->type);
                compare(out, tmp);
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
                if (isResizableArray(array)) {
                    emit(out, "%s\t%s %s\n", name == "capacity" ? opcodeRACapacity : opcodeRALength, dest->codeName(), array->codeName());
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
        for (int i = 0; i < parameters->numItems; i++)
            delete (*parameters)[i];
        delete parameters;
    }

} // namespace

bool constantNumberOf(CExpression *e, double &v) {
    return constantNumber(e, v);
}

bool refuseLayer1InDefault(bool &reported, const CSourceLocation &where, const char *what) {
    const bool before = reported;
    refuseInDefault(reported, where, what);
    return reported && !before;
}

int itemsPerElement(const CVariable *root) {
    if (root == nullptr || !root->resizable || root->leafOfStruct == nullptr || root->leafIndex < 0 || (size_t)root->leafIndex >= root->leafOfStruct->leaves.size())
        return 1;
    return std::max(1, root->leafOfStruct->leaves[(size_t)root->leafIndex].count);
}

std::string arrayDisplayName(const CVariable *v) {
    // a leaf of an array of structs is named `a[]->x` (so that a source spelling `a->x` cannot find it): a message names the array, `a`
    std::string name = v->symbolName != nullptr ? v->symbolName : "";
    const size_t at = name.find("[]->");
    return at == std::string::npos ? name : name.substr(0, at);
}

int fixedElements(const CVariable *fixed, const CVariable *resizableRoot) {
    const int n = resolvedArrayLength(fixed);
    const int items = itemsPerElement(resizableRoot);
    return items > 1 ? n / items : n;
}

int resolvedArrayLength(const CVariable *v) {
    // Only a CParameter maps (a function's formal while the function is inlined; a shader parameter never does)
    while (const auto *p = dynamic_cast<const CParameter *>(v)) {
        if (p->mapping == nullptr)
            break;
        v = p->mapping;
    }
    return v != nullptr ? v->numItems : 0;
}

CVariable *arrayRoot(CVariable *v) {
    for (int guard = 0; v != nullptr && guard < 256; ++guard) {
        if (const auto *p = dynamic_cast<const CParameter *>(v)) {
            if (p->mapping != nullptr) {
                v = p->mapping;
                continue;
            }
        }
        if (v->externTarget != nullptr) {
            v = v->externTarget;
            continue;
        }
        break;
    }
    return v;
}

bool isResizableArray(CVariable *v) {
    const CVariable *r = arrayRoot(v);
    return r != nullptr && r->resizable && (r->type & SLC_ARRAY) != 0;
}

CExpression *declareLocalArray(const char *name, CExpression *length) {
    const int desired = rslo->desired();
    int len = 0;
    bool resizable = false;

    if (length != nullptr) {
        double v = 0;
        if (!(length->type & SLC_FLOAT)) {
            rslo->error("Expecting a float argument\n");
        }
        else if (constantNumber(length, v)) {
            len = (int)(float)v;
        }
        else if (atRsl2() && (desired & SLC_EXTERN) == 0) {
            resizable = true; // a computed length: the run-time length of a resizable array
        }
        else {
            rslo->error("Expecting a simple float argument\n");
        }
    }
    else if (atRsl2()) {
        resizable = true; // `[]`
    }
    else {
        len = 1; // RSL 1: the syntax error is reported; the variable stands so that nothing follows from it
    }

    if (!resizable) {
        CVariable *cVar = rslo->newVariable(name, desired | SLC_ARRAY, len);
        rslo->variableList->push(cVar);
        delete length;
        return nullptr;
    }

    rslo->layer1Used = true;

    // An extern array takes what the variable it names is (a fixed or a resizable array), when the call is generated
    if (desired & SLC_EXTERN) {
        CVariable *cVar = rslo->newVariable(name, desired | SLC_ARRAY, 1);
        cVar->unsized = true;
        rslo->variableList->push(cVar);
        delete length;
        return nullptr;
    }

    CVariable *cVar = rslo->newVariable(name, desired | SLC_ARRAY, 1);
    cVar->resizable = true;
    rslo->variableList->push(cVar);

    if (length != nullptr && !(length->type & SLC_UNIFORM)) {
        rslo->error("the length of \"%s\" must be uniform\n", name);
        delete length;
        return nullptr;
    }
    return new CResizableDeclaration(cVar, length);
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

CExpression *makeArrayAssignment(CVariable *dst, CExpression *rhs, bool quiet) {
    if (!(dst->type & SLC_ARRAY) || !isWholeArray(rhs))
        return nullptr;

    CVariable *src = rhs->getVariable();

    // From here the statement is a use beyond RISpec 3.2 (the object says 2.0), whether or not it is accepted. It is the same at every level (GitHub #405)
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
    if (!openKind(dst) && !openKind(src) && dst->numItems != src->numItems) {
        rslo->error("cannot assign array \"%s\" of length %d to \"%s\" of length %d\n", src->symbolName, src->numItems, dst->symbolName, dst->numItems);
        delete rhs;
        return new CNullExpression;
    }
    if ((dst->type & SLC_UNIFORM) && !(src->type & SLC_UNIFORM)) {
        rslo->error("Can not assign varying to uniform %s\n", dst->symbolName);
        delete rhs;
        return new CNullExpression;
    }

    CExpression *copy = new CArrayCopyExpression(dst, src, quiet);
    delete rhs;
    return copy;
}

bool refuseArrayScalarAssignment(CVariable *dst, CExpression *rhs) {
    if (dst == nullptr || rhs == nullptr || dynamic_cast<CNullExpression *>(rhs) != nullptr)
        return false;
    const bool dstArray = (dst->type & SLC_ARRAY) != 0 && (dst->type & SLC_STRUCT) == 0;
    const bool rhsArray = isWholeArray(rhs);
    if (dstArray && !rhsArray) {
        rslo->error("a whole array cannot be assigned a non-array: \"%s\"\n", dst->symbolName);
        return true;
    }
    if (!(dst->type & SLC_ARRAY) && (dst->type & SLC_STRUCT) == 0 && rhsArray) {
        rslo->error("a whole array cannot be assigned to the non-array \"%s\": \"%s\"\n", dst->symbolName, rhs->getVariable()->symbolName);
        return true;
    }
    return false;
}

CExpression *makeArrayComparison(CExpression *a, CExpression *b, bool notEqual) {
    const bool wa = isWholeArray(a);
    const bool wb = isWholeArray(b);
    if (!wa && !wb)
        return nullptr;

    CVariable *va = wa ? a->getVariable() : nullptr;
    CVariable *vb = wb ? b->getVariable() : nullptr;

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
        return new CConstantTerminalExpression(SLC_FLOAT, strdup("0")); // the statement goes on with a value: no second error for the result
    }

    // Arrays of different lengths are not equal: folded, nothing is emitted (a resizable array or an unsized formal is compared when the code is generated)
    if (!openKind(va) && !openKind(vb) && va->numItems != vb->numItems) {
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

bool refuseWholeArrayValue(CExpression *e, const char *what) {
    return e != nullptr && refuseWholeArrayOperand(e, nullptr, what);
}

CExpression *refusedWholeArrayOperands(CExpression *a, CExpression *b, const char *op) {
    if (!refuseWholeArrayOperand(a, b, op))
        return nullptr;
    delete a;
    delete b;
    return new CNullExpression;
}

void refuseArgumentShape(const CVariable *parameter, CExpression *argument, const char *name) {
    if (!(parameter->type & SLC_ARRAY)) {
        refuseWholeArrayValue(argument, name);
        return;
    }
    if (isWholeArray(argument) || dynamic_cast<CNullExpression *>(argument) != nullptr)
        return;
    if (CVariable *named = argument->getVariable())
        rslo->error("a non-array cannot be used with \"%s\": \"%s\"\n", name, named->symbolName);
    else
        rslo->error("a non-array cannot be used with \"%s\"\n", name);
}

bool refuseWholeArrayUpdate(CVariable *dst, CExpression *rhs, const char *op) {
    if (dst != nullptr && (dst->type & SLC_ARRAY) && !(dst->type & SLC_STRUCT)) {
        rslo->error("a whole array cannot be used with \"%s\": \"%s\"\n", op, dst->symbolName);
        return true;
    }
    return refuseWholeArrayValue(rhs, op);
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

bool refuseResizableArguments(const char *name, CList<CExpression *> *arguments, const CSourceLocation &where) {
    if (!atRsl2() || arguments == nullptr)
        return false;
    for (CExpression *e = arguments->first(); e != nullptr; e = arguments->next()) {
        CVariable *v = arrayArgument(e);
        if (v != nullptr && !v->resizable && isResizableArray(v)) {
            rslo->errorAt(where, "\"%s\" does not take a resizable array: \"%s\"\n", name, v->symbolName);
            return true;
        }
    }
    return false;
}

void checkBuiltinArrayArguments(const char *name, const char *prototype, CList<CExpression *> *arguments) {
    if (arguments == nullptr)
        return;
    for (CExpression *e = arguments->first(); e != nullptr; e = arguments->next()) {
        CVariable *v = arrayArgument(e);
        if (v != nullptr && v->resizable) {
            rslo->layer1Used = true;
            rslo->error("\"%s\" does not take a resizable array: \"%s\"\n", name, v->symbolName);
            return;
        }
    }
    if (prototype == nullptr || prototype[0] == '\0' || prototype[1] != '=')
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

    // A whole array of structs (Phase 11): structs.cpp lowers the six builtins, leaf by leaf
    if (CExpression *structArray = makeStructArrayBuiltin(name, parameters))
        return structArray;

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
        // A local array or a shader parameter that is not resizable is known now; a formal or an extern is checked when the call that inlines it is generated
        if (!openKind(v) && !deferredKind(v)) {
            rslo->error("\"%s\" needs a resizable array; \"%s\" has the fixed length %d\n", name, v->symbolName, v->numItems);
            deleteAll(parameters);
            return new CNullExpression;
        }
        const bool push = strcmp(name, "push") == 0;
        const bool pop = strcmp(name, "pop") == 0;
        const int want = pop ? 1 : 2;
        if (parameters->numItems != want) {
            rslo->error("Function \"%s\" is not found\n", name);
            deleteAll(parameters);
            return new CNullExpression;
        }
        CExpression *result;
        if (pop) {
            result = new CResizablePop(v);
        }
        else {
            CExpression *arg = (*parameters)[1];
            (*parameters)[1] = nullptr;
            result = push ? static_cast<CExpression *>(new CResizablePush(v, arg)) : static_cast<CExpression *>(new CResizableLength(name, v, arg));
        }
        deleteAll(parameters);
        return result;
    }
    rslo->error("Function \"%s\" is not found\n", name);
    deleteAll(parameters);
    return new CNullExpression;
}

void hintArrayBuiltin(const char *name) {
    rslo->error("\"%s\" is an RSL 2.0 builtin: compile with -std=rsl2\n", name);
}
