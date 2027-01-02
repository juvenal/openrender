/**
 * Project: openRender
 *
 * File: expression.cpp
 *
 * Description:
 *   This file implements the functionality for expression.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	expression.cpp
//  Classes				:	Expression classes
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#include <algorithm>
#include <cstdarg>
#include <string.h>

#include "api/frontObserver.h"
#include "arrays.h"
#include "structs.h"
#include "common/os.h"
#include "expression.h"
#include "opcodes.h"
#include "rslo.h"

// Max token size used in value() buffer sizing — matches pp.h TOKENSIZE
static constexpr int TOKENSIZE = 5100;

// `rslo` is declared extern thread_local in rslo.h (included above via rslo.h).

///////////////////////////////////////////////////////////////////////
// Function				:	the varying-region counter (spec 044, Phase 2; contracts/language.md section 7)
// Description			:	CScriptContext::varyingDepth is the number of regions the code being generated is in where the points of a batch may not all be active
//							together: the branches of an `if` or `?:` and the body of a loop whose condition is not uniform by its declared storage, a loop body
//							with a break or continue under a varying condition that leaves it, the body of illuminance, illuminate, solar and gather and its
//							else. The counter follows inlined calls on its own, since a call's code is generated where the call is. Nothing is reported from it
//							yet: FR-013's check (a resizable array in a varying region) is a later phase's.
// Comments				:	An exception (CCompileAbort) leaves the region through the destructor.
namespace {

    class CVaryingRegion {
        public:
            explicit CVaryingRegion(bool counted = true) : counted_(counted) {
                if (counted_)
                    ++rslo->varyingDepth;
            }
            ~CVaryingRegion() {
                if (counted_)
                    --rslo->varyingDepth;
            }
            CVaryingRegion(const CVaryingRegion &) = delete;
            CVaryingRegion &operator=(const CVaryingRegion &) = delete;

        private:
            bool counted_;
    };

    // True when `e` holds a break or continue that leaves the loop whose body it is part of, reached under a varying condition. `loops` is the number of loops
    // entered inside the body on the way (a break of count n leaves the n innermost loops, so it leaves the body's loop when n > loops); `varying` is whether
    // a varying condition or light construct has been passed. Only while, for and illuminance are loops (constantLoopName); a block `{}` is walked through.
    bool leavesLoopUnderVarying(CExpression *e, int loops, bool varying) {
        if (e == nullptr)
            return false;
        if (auto *exit = dynamic_cast<CLoopExitExpression *>(e))
            return varying && exit->count > loops;
        if (auto *two = dynamic_cast<CTwoExpressions *>(e))
            return leavesLoopUnderVarying(two->first, loops, varying) || leavesLoopUnderVarying(two->second, loops, varying);
        if (auto *branch = dynamic_cast<CIfThenElse *>(e)) {
            const bool inner = varying || !(branch->cond->type & SLC_UNIFORM);
            return leavesLoopUnderVarying(branch->first, loops, inner) || leavesLoopUnderVarying(branch->second, loops, inner);
        }
        if (auto *loop = dynamic_cast<CForLoop *>(e))
            return leavesLoopUnderVarying(loop->body, loops + 1, varying || !(loop->cond->type & SLC_UNIFORM));
        if (auto *gather = dynamic_cast<CGatherThenElse *>(e))
            return leavesLoopUnderVarying(gather->first, loops, true) || leavesLoopUnderVarying(gather->second, loops, true);
        if (auto *illuminance = dynamic_cast<CIlluminationLoop *>(e))
            return leavesLoopUnderVarying(illuminance->body, loops + 1, true);
        if (auto *illuminate = dynamic_cast<CIlluminateSolar *>(e))
            return leavesLoopUnderVarying(illuminate->body, loops, true); // not a loop: a break in it leaves the loop around it
        if (auto *call = dynamic_cast<CFuncallExpression *>(e)) {
            if (call->function != nullptr && strcmp(call->function->symbolName, constantBlockName) == 0)
                return leavesLoopUnderVarying(call->function->code, loops, varying);
        }
        return false;
    }

} // namespace

// No local re-declaration needed.

// Safe fprintf wrapper: only writes if out is non-null (replaces the former
// `#define fprintf if (out != NULL) fprintf` which was undefined behaviour).
static void out_printf(FILE *out, const char *fmt, ...) {
    if (out == nullptr)
        return;
    va_list args;
    va_start(args, fmt);
    vfprintf(out, fmt, args);
    va_end(args);
}

///////////////////////////////////////////////////////////////////////
// Function				:	getContainer
// Description			:	Generate uniform 2 varying conversion
// Return Value			:	-
// Comments				:
inline void getContainer(FILE *out, int type, CVariable *&dest, CExpression *src) {
    if (type & SLC_UNIFORM) {
        if (src->type & SLC_UNIFORM) {
            // No action required
            if (dest == nullptr) {
                dest = rslo->lockRegister(src->type);
                src->getCode(out, dest);
            }
        }
        else {
            // Varying to uniform assignment
            rslo->fatal("Varying to uniform assignment\n");
        }
    }
    else {
        if (src->type & SLC_UNIFORM) {
            // Uniform to varying assignment
            CVariable *nDest = rslo->lockRegister(src->type ^ SLC_UNIFORM);
            const char *opcode;

            if (dest == nullptr) {
                dest = rslo->lockRegister(src->type);
                src->getCode(out, dest);
            }

            // Uniform to varying assignment
            if (src->type & SLC_FLOAT) {
                opcode = opcodeVUFloat;
            }
            else if (src->type & SLC_VECTOR) {
                opcode = opcodeVUVector;
            }
            else if (src->type & SLC_MATRIX) {
                opcode = opcodeVUMatrix;
            }
            else if (src->type & SLC_STRING) {
                opcode = opcodeVUString;
            }
            else {
                rslo->fatal(constantBug);
            }

            out_printf(out, "%s %s %s\n", opcode, nDest->codeName(), dest->codeName());

            if (dest != nullptr) {
                rslo->releaseRegister(dest);
            }

            dest = nDest;
        }
        else {
            // No action required
            if (dest == nullptr) {
                dest = rslo->lockRegister(src->type);
                src->getCode(out, dest);
            }
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	getContainer
// Description			:	Generate uniform 2 varying conversion
// Return Value			:	-
// Comments				:
inline void getContainer(FILE *out, CVariable *dest, CVariable *src) {
    if (dest->type & SLC_UNIFORM) {
        if (src->type & SLC_UNIFORM) {
            rslo->fatal(constantBug);
        }
        else {
            // Varying to uniform assignment
            rslo->fatal("Varying to uniform assignment\n");
        }
    }
    else {
        if (src->type & SLC_UNIFORM) {
            // Uniform to varying assignment
            const char *opcode = nullptr;

            // Uniform to varying assignment
            if (src->type & SLC_FLOAT) {
                opcode = opcodeVUFloat;
            }
            else if (src->type & SLC_VECTOR) {
                opcode = opcodeVUVector;
            }
            else if (src->type & SLC_MATRIX) {
                opcode = opcodeVUMatrix;
            }
            else if (src->type & SLC_STRING) {
                opcode = opcodeVUString;
            }
            else {
            }

            out_printf(out, "%s %s %s\n", opcode, dest->codeName(), src->codeName());
        }
        else {
            rslo->fatal(constantBug);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	getContainer
// Description			:	Generate uniform 2 varying conversion
// Return Value			:	-
// Comments				:
// The name getConversion() prints for a type in "Unable to cast".
static const char *conversionTypeName(int type) {
    if (type & SLC_STRING)
        return "string";
    if (type & SLC_FLOAT)
        return "float";
    if (type & SLC_VECTOR)
        return "vector";
    if (type & SLC_MATRIX)
        return "matrix";
    return "none";
}

// True when getConversion(type, e) converts e rather than failing. A failing getConversion deletes e, which code generation's caller
// (an assignment, say) still owns: the fatal that follows would unwind into a destructor that deletes it again (spec 043, FR-019:
// a fatal error ends one compile, it no longer ends the process). A type with none of the four classes is the one silent failure
// and does not delete.
static bool conversionPossible(int type, const CExpression *e) {
    if (type & SLC_STRING)
        return (e->type & SLC_STRING) != 0;
    if (type & SLC_FLOAT)
        return (e->type & SLC_FLOAT) != 0;
    if (type & SLC_VECTOR)
        return (e->type & (SLC_VECTOR | SLC_FLOAT)) != 0;
    if (type & SLC_MATRIX)
        return (e->type & (SLC_MATRIX | SLC_FLOAT | SLC_VECTOR)) != 0;
    return true;
}

inline void getContainer(FILE *out, CVariable *dest, CExpression *src) {
    if (dest->type & SLC_UNIFORM) {
        if (src->type & SLC_UNIFORM) {
            getConversion(out, dest, src);
        }
        else {
            // Varying to uniform assignment
            rslo->fatal("Varying to uniform assignment\n");
        }
    }
    else {
        if (src->type & SLC_UNIFORM) {
            // Uniform to varying assignment
            const char *opcode = nullptr;
            CVariable *cVar;
            if (!conversionPossible(dest->type, src)) {
                // what getConversion() would print, without the delete (see conversionPossible)
                rslo->error("Unable to cast %s to %s\n", conversionTypeName(src->type), conversionTypeName(dest->type));
                rslo->fatalbailout();
            }
            CExpression *exp = getConversion(dest->type, src);
            int allocated = FALSE;

            cVar = exp->getVariable();
            if (cVar == nullptr) {
                cVar = rslo->lockRegister(exp->type);
                exp->getCode(out, cVar);
                allocated = TRUE;
            }

            // Uniform to varying assignment
            if (exp->type & SLC_FLOAT) {
                opcode = opcodeVUFloat;
            }
            else if (exp->type & SLC_VECTOR) {
                opcode = opcodeVUVector;
            }
            else if (exp->type & SLC_MATRIX) {
                opcode = opcodeVUMatrix;
            }
            else if (exp->type & SLC_STRING) {
                opcode = opcodeVUString;
            }
            else {
                rslo->fatalbailout();
            }

            out_printf(out, "%s %s %s\n", opcode, dest->codeName(), cVar->codeName());

            if (allocated) {
                rslo->releaseRegister(cVar);
            }
        }
        else {
            getConversion(out, dest, src);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	getContainer
// Description			:	Generate uniform 2 varying conversion
// Return Value			:	-
// Comments				:
inline CVariable *getContainer(FILE *out, int type, CExpression *src) {
    CVariable *dest;

    if (type & SLC_UNIFORM) {
        if (src->type & SLC_UNIFORM) {
            dest = src->getVariable();
            if (dest == nullptr) {
                dest = rslo->lockRegister(src->type);
                src->getCode(out, dest);
            }
        }
        else {
            // Varying to uniform assignment
            rslo->fatal("Varying to uniform assignment\n");
        }
    }
    else {
        if (src->type & SLC_UNIFORM) {
            // Uniform to varying assignment
            const char *opcode = nullptr;
            CVariable *cVar;
            int allocated = FALSE;

            dest = rslo->lockRegister(src->type & (~SLC_UNIFORM));
            cVar = src->getVariable();
            if (cVar == nullptr) {
                cVar = rslo->lockRegister(src->type);
                src->getCode(out, cVar);
                allocated = TRUE;
            }

            // Uniform to varying assignment
            if (src->type & SLC_FLOAT) {
                opcode = opcodeVUFloat;
            }
            else if (src->type & SLC_VECTOR) {
                opcode = opcodeVUVector;
            }
            else if (src->type & SLC_MATRIX) {
                opcode = opcodeVUMatrix;
            }
            else if (src->type & SLC_STRING) {
                opcode = opcodeVUString;
            }
            else {
                assert(FALSE);
            }

            out_printf(out, "%s %s %s\n", opcode, dest->codeName(), cVar->codeName());

            if (allocated) {
                rslo->releaseRegister(cVar);
            }
        }
        else {
            dest = src->getVariable();
            if (dest == nullptr) {
                dest = rslo->lockRegister(src->type);
                src->getCode(out, dest);
            }
        }
    }

    return dest;
}

// Lock a value into a character
#define lock(IIIdest, IIIexpression)                                             \
    {                                                                            \
        char *IIIdest = nullptr;                                                 \
        CVariable *IIIdest##Var = nullptr;                                       \
        if (IIIexpression != nullptr) {                                          \
            IIIdest##Var = IIIexpression->getVariable();                         \
            if (IIIdest##Var == nullptr) {                                       \
                getContainer(out, type, IIIdest##Var, IIIexpression);            \
                IIIdest = IIIdest##Var->codeName();                              \
            }                                                                    \
            else {                                                               \
                if ((IIIdest##Var->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) { \
                    getContainer(out, type, IIIdest##Var, IIIexpression);        \
                    IIIdest = IIIdest##Var->codeName();                          \
                }                                                                \
                else {                                                           \
                    IIIdest = IIIdest##Var->codeName();                          \
                    IIIdest##Var = nullptr;                                      \
                }                                                                \
            }                                                                    \
        }

#define release(IIIdest)                     \
    if (IIIdest##Var != nullptr)             \
        rslo->releaseRegister(IIIdest##Var); \
    }

// FIXME:	foolproof error checking

///////////////////////////////////////////////////////////////////////
// Class				:	CExpression
// Method				:	CExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CExpression::CExpression(int t) {
    type = t;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CExpression
// Method				:	~CExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CExpression::~CExpression() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CExpression
// Method				:	getCode
// Description			:	Generate code that stores the result in "dest"
// Return Value			:	-
// Comments				:
void CExpression::getCode(FILE *out, CVariable *dest) {
    (void)out;
    (void)dest;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CExpression
// Method				:	getVariable
// Description			:	If this is a variable, return the variable
// Return Value			:	-
// Comments				:
CVariable *CExpression::getVariable() {
    return nullptr;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CExpression
// Method				:	value
// Description			:	This is another form of the get variable
// Return Value			:	-
// Comments				:
int CExpression::value(char *) {
    return FALSE;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CNullExpression
// Method				:	CNullExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CNullExpression::CNullExpression() : CExpression(SLC_NONE) {
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CTwoExpressions
// Method				:	CTwoExpressions
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CTwoExpressions::CTwoExpressions(CExpression *f, CExpression *s) : CExpression(SLC_NONE) {
    first = f;
    second = s;

    // work out if the expression pair is varying
    if ((f->type & SLC_UNIFORM) && (s->type & SLC_UNIFORM)) {
        type |= SLC_UNIFORM;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTwoExpressions
// Method				:	~CTwoExpressions
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CTwoExpressions::~CTwoExpressions() {
    delete first;
    delete second;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTwoExpressions
// Method				:	getCode
// Description			:	If this is a variable, return the variable
// Return Value			:	-
// Comments				:
void CTwoExpressions::getCode(FILE *out, CVariable *dest) {
    if (dest != nullptr) {
        rslo->error("Can not assign to a variable\n");
        return;
    }

    first->getCode(out, nullptr);
    second->getCode(out, nullptr);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CVectorExpression
// Method				:	CVectorExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CVectorExpression::CVectorExpression(CExpression *xExpr, CExpression *yExpr, CExpression *zExpr) : CExpression(SLC_VECTOR | (xExpr->type & yExpr->type & zExpr->type & SLC_UNIFORM)) {
    // GitHub #499: a whole array is not a component
    refuseWholeArrayValue(xExpr, "(x, y, z)") || refuseWholeArrayValue(yExpr, "(x, y, z)") || refuseWholeArrayValue(zExpr, "(x, y, z)");
    this->x = getConversion(SLC_FLOAT, xExpr);
    this->y = getConversion(SLC_FLOAT, yExpr);
    this->z = getConversion(SLC_FLOAT, zExpr);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CVectorExpression
// Method				:	~CVextorExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CVectorExpression::~CVectorExpression() {
    if (x != nullptr)
        delete x;
    if (y != nullptr)
        delete y;
    if (z != nullptr)
        delete z;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CVectorExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CVectorExpression::getCode(FILE *out, CVariable *dest) {
    if (dest == nullptr) {
        rslo->warning("Useless vector expression\n");
        return;
    }

    assert(((dest->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) == 0);

    assert(x->type & SLC_FLOAT);
    assert(y->type & SLC_FLOAT);
    assert(z->type & SLC_FLOAT);

    lock(op1, x);
    lock(op2, y);
    lock(op3, z);

    out_printf(out, "%s\t%s %s %s %s\n", opcodeVectorFromFloat, dest->codeName(), op1, op2, op3);

    release(op3);
    release(op2);
    release(op1);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CVectorExpression
// Method				:	value
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
int CVectorExpression::value(char *dest) {
    char tmp1[128];
    char tmp2[128];
    char tmp3[128];

    if (x->value(tmp1) & y->value(tmp2) & z->value(tmp3)) {
        snprintf(dest, TOKENSIZE, " [ %s %s %s ]", tmp1, tmp2, tmp3);
        return TRUE;
    }

    return FALSE;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CMatrixExpression
// Method				:	CMatrixExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CMatrixExpression::CMatrixExpression(CExpression **e) : CExpression(SLC_MATRIX) {
    int i;
    int f = SLC_UNIFORM;

    for (i = 0; i < 16; i++) {
        refuseWholeArrayValue(e[i], "(m00, ..., m33)"); // GitHub #499: a whole array is not an element
        this->elements[i] = getConversion(SLC_FLOAT, e[i]);
        f &= this->elements[i]->type & SLC_UNIFORM;
    }

    type |= f;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CMatrixExpression
// Method				:	~CMatrixExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CMatrixExpression::~CMatrixExpression() {
    int i;

    for (i = 0; i < 16; i++) {
        if (elements[i] != nullptr)
            delete elements[i];
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CMatrixExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CMatrixExpression::getCode(FILE *out, CVariable *dest) {
    if (dest == nullptr) {
        rslo->warning("Useless matrix expression\n");
        return;
    }

    assert(((dest->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) == 0);

    lock(op0, elements[0]);
    assert(elements[0]->type & SLC_FLOAT);
    lock(op1, elements[1]);
    assert(elements[1]->type & SLC_FLOAT);
    lock(op2, elements[2]);
    assert(elements[2]->type & SLC_FLOAT);
    lock(op3, elements[3]);
    assert(elements[3]->type & SLC_FLOAT);
    lock(op4, elements[4]);
    assert(elements[4]->type & SLC_FLOAT);
    lock(op5, elements[5]);
    assert(elements[5]->type & SLC_FLOAT);
    lock(op6, elements[6]);
    assert(elements[6]->type & SLC_FLOAT);
    lock(op7, elements[7]);
    assert(elements[7]->type & SLC_FLOAT);
    lock(op8, elements[8]);
    assert(elements[8]->type & SLC_FLOAT);
    lock(op9, elements[9]);
    assert(elements[9]->type & SLC_FLOAT);
    lock(op10, elements[10]);
    assert(elements[10]->type & SLC_FLOAT);
    lock(op11, elements[11]);
    assert(elements[11]->type & SLC_FLOAT);
    lock(op12, elements[12]);
    assert(elements[12]->type & SLC_FLOAT);
    lock(op13, elements[13]);
    assert(elements[13]->type & SLC_FLOAT);
    lock(op14, elements[14]);
    assert(elements[14]->type & SLC_FLOAT);
    lock(op15, elements[15]);
    assert(elements[15]->type & SLC_FLOAT);

    out_printf(out, "%s\t%s %s %s %s %s %s %s %s %s %s %s %s %s %s %s %s %s\n",
               opcodeMatrixFromFloat,
               dest->codeName(),
               op0, op1, op2, op3,
               op4, op5, op6, op7,
               op8, op9, op10, op11,
               op12, op13, op14, op15);

    release(op15);
    release(op14);
    release(op13);
    release(op12);
    release(op11);
    release(op10);
    release(op9);
    release(op8);
    release(op7);
    release(op6);
    release(op5);
    release(op4);
    release(op3);
    release(op2);
    release(op1);
    release(op0);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CMatrixExpression
// Method				:	value
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
int CMatrixExpression::value(char *dest) {
    char tmp[128];
    int i;

    snprintf(dest, TOKENSIZE, "[ ");
    for (i = 0; i < 16; i++) {
        if (elements[i]->value(tmp)) {
            strcat(dest, tmp);
            strcat(dest, " ");
        }
        else {
            return FALSE;
        }
    }
    strcat(dest, " ]");

    return TRUE;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayExpression
// Method				:	CArrayExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CArrayExpression::CArrayExpression(CVariable *v, CExpression *i) : CExpression((v->type & (SLC_TYPE_MASK | SLC_SUB_TYPE_MASK)) | (v->type & i->type & SLC_UNIFORM)) {
    array = v;
    refuseWholeArrayValue(i, "[]"); // GitHub #499: an index is a float expression (RISpec 3.2 section 11.6)
    item = getConversion(SLC_FLOAT | (type & SLC_UNIFORM), i);

    if (v->type & SLC_ARRAY) {
    }
    else {
        rslo->fatal("%s needs to be array\n", v->symbolName);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayExpression
// Method				:	~CArrayExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CArrayExpression::~CArrayExpression() {
    delete item;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayExpression
// Method				:	getCode
// Description			:	Code generation
// Return Value			:	-
// Comments				:
void CArrayExpression::getCode(FILE *out, CVariable *dest) {
    const char *opcode = nullptr;

    if (dest == nullptr) {
        // We have to be assigned to something
        rslo->warning("Useles array expression\n");
        return;
    }

    assert(((dest->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) == 0);

    lock(op1, item);
    assert(item->type & SLC_FLOAT);

    // A resizable array (spec 044, Phase 9): the read is checked against the header's length at run time, whatever the element's storage and the index's
    const bool resizableArray = isResizableArray(array);

    // An RSL 2.0 object (R9): the read is checked against the array's length. Not in the code of a parameter's default (R19), where an
    // ordinary fixed-array access keeps the unchecked opcode
    const bool checked = rslo->layer1Used && !rslo->generatingInit;

    if (resizableArray) {
        if (array->type & SLC_FLOAT)
            opcode = opcodeRALoadF;
        else if (array->type & SLC_VECTOR)
            opcode = opcodeRALoadV;
        else if (array->type & SLC_MATRIX)
            opcode = opcodeRALoadM;
        else
            opcode = opcodeRALoadS;
    }
    else if (checked) {
        if (array->type & SLC_FLOAT)
            opcode = opcodeChkLoadF;
        else if (array->type & SLC_VECTOR)
            opcode = opcodeChkLoadV;
        else if (array->type & SLC_MATRIX)
            opcode = opcodeChkLoadM;
        else
            opcode = opcodeChkLoadS;
    }
    else if ((array->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) {
        if (array->type & SLC_FLOAT)
            opcode = opcodeUFFromArray;
        else if (array->type & SLC_VECTOR)
            opcode = opcodeUVFromArray;
        else if (array->type & SLC_MATRIX)
            opcode = opcodeUMFromArray;
        else if (array->type & SLC_STRING)
            opcode = opcodeUSFromArray;
        else {
            assert(FALSE);
        }
    }
    else {
        if (array->type & SLC_FLOAT)
            opcode = opcodeFFromArray;
        else if (array->type & SLC_VECTOR)
            opcode = opcodeVFromArray;
        else if (array->type & SLC_MATRIX)
            opcode = opcodeMFromArray;
        else if (array->type & SLC_STRING)
            opcode = opcodeSFromArray;
        else {
            assert(FALSE);
        }
    }

    if (resizableArray)
        out_printf(out, "%s\t%s %s %s\n", opcode, dest->codeName(), array->codeName(), op1);
    else if (checked)
        out_printf(out, "%s\t%s %s %s %d\n", opcode, dest->codeName(), array->codeName(), op1, resolvedArrayLength(array));
    else
        out_printf(out, "%s\t%s %s %s\n", opcode, dest->codeName(), array->codeName(), op1);

    release(op1);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CChkIndexExpression
// Method				:	CChkIndexExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CChkIndexExpression::CChkIndexExpression(CExpression *o, CExpression *i, int length) : CExpression(SLC_FLOAT | (o->type & i->type & SLC_UNIFORM)) {
    n = length;
    outer = getConversion(SLC_FLOAT | (type & SLC_UNIFORM), o);
    inner = getConversion(SLC_FLOAT | (type & SLC_UNIFORM), i);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CChkIndexExpression
// Method				:	~CChkIndexExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CChkIndexExpression::~CChkIndexExpression() {
    delete outer;
    delete inner;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CChkIndexExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CChkIndexExpression::getCode(FILE *out, CVariable *dest) {
    if (dest == nullptr)
        return;

    assert(((dest->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) == 0);

    lock(op1, outer);
    lock(op2, inner);

    out_printf(out, "%s\t%s %s %s %d\n", opcodeChkIndex, dest->codeName(), op1, op2, n);

    release(op2);
    release(op1);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTerminalExpression
// Method				:	CTerminalExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CTerminalExpression::CTerminalExpression(CVariable *v) : CExpression(v->type & (SLC_TYPE_MASK | SLC_SUB_TYPE_MASK | SLC_UNIFORM)) {
    variable = v;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTerminalExpression
// Method				:	~CTerminalExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CTerminalExpression::~CTerminalExpression() {
}

///////////////////////////////////////////////////////////////////////
// Class				:	CTerminalExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CTerminalExpression::getCode(FILE *out, CVariable *dest) {
    const char *opcode = nullptr;

    if (dest == nullptr) {
        rslo->warning("Useless assignment\n");
        return;
    }

    assert(((dest->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) == 0);

    if (type & SLC_FLOAT)
        opcode = opcodeMoveFloatFloat;
    else if (type & SLC_VECTOR)
        opcode = opcodeMoveVectorVector;
    else if (type & SLC_MATRIX)
        opcode = opcodeMoveMatrixMatrix;
    else if (type & SLC_STRING)
        opcode = opcodeMoveStringString;
    else {
        assert(FALSE);
    }

    out_printf(out, "%s\t%s %s\n", opcode, dest->codeName(), variable->codeName());
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CConstantTerminalExpression
// Method				:	CConstantTerminalExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CConstantTerminalExpression::CConstantTerminalExpression(int t, char *c) : CExpression(t | SLC_UNIFORM) {
    constant = c;
    dummy = new CVariable(c, t | SLC_UNIFORM, 1);
    dummy->cName = strdup(constant);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CConstantTerminalExpression
// Method				:	~CConstantTerminalExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CConstantTerminalExpression::~CConstantTerminalExpression() {
    free(constant);
    delete dummy;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CConstantTerminalExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CConstantTerminalExpression::getCode(FILE *out, CVariable *dest) {
    const char *opcode = nullptr;

    if (dest == nullptr) {
        rslo->warning("Useless constant expression\n");
        return;
    }

    assert(((dest->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) == 0);

    if (type & SLC_FLOAT)
        opcode = opcodeMoveFloatFloat;
    else if (type & SLC_VECTOR)
        opcode = opcodeMoveVectorVector;
    else if (type & SLC_MATRIX)
        opcode = opcodeMoveMatrixMatrix;
    else if (type & SLC_STRING)
        opcode = opcodeMoveStringString;
    else {
        assert(FALSE);
    }

    out_printf(out, "%s\t%s %s\n", opcode, dest->codeName(), constant);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CConstantTerminalExpression
// Method				:	value
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
int CConstantTerminalExpression::value(char *dest) {
    strcpy(dest, constant);
    return TRUE;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CBinaryExpression
// Method				:	CBinaryExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CBinaryExpression::CBinaryExpression(int t, const char *o, CExpression *f, CExpression *s) : CExpression(t | (f->type & s->type & SLC_UNIFORM)) {
    first = f;
    second = s;
    opcode = o;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CBinaryExpression
// Method				:	~CBinaryExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CBinaryExpression::~CBinaryExpression() {
    if (first != nullptr)
        delete first;
    if (second != nullptr)
        delete second;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CBinaryExpression
// Method				:	getVariable
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CBinaryExpression::getCode(FILE *out, CVariable *dest) {

    if (dest == nullptr) {
        rslo->warning("Useless binary expression\n");
        return;
    }

    assert(((dest->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) == 0);

    lock(op1, first);
    lock(op2, second);

    out_printf(out, "%s\t%s %s %s\n", opcode, dest->codeName(), op1, op2);

    release(op2);
    release(op1);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CUnaryExpression
// Method				:	CUnaryExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CUnaryExpression::CUnaryExpression(int t, const char *o, CExpression *f) : CExpression(t | (f->type & SLC_UNIFORM)) {
    first = f;
    opcode = o;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CUnaryExpression
// Method				:	~CUnaryExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CUnaryExpression::~CUnaryExpression() {
    if (first != nullptr)
        delete first;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CUnaryExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CUnaryExpression::getCode(FILE *out, CVariable *dest) {
    if (dest == nullptr) {
        rslo->warning("Useless unary expression\n");
        return;
    }

    assert(((dest->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) == 0);

    lock(op1, first);

    out_printf(out, "%s\t%s %s\n", opcode, dest->codeName(), op1);

    release(op1);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CSysConversionExpression
// Method				:	CSysConversionExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CSysConversionExpression::CSysConversionExpression(int t, const char *opcodeStr, const char *sysName, CExpression *ft) : CExpression(t | (ft->type & SLC_UNIFORM)) {
    this->opcode = opcodeStr;
    this->system = strdup(sysName);
    this->first = ft;
    this->normalFrom = false;
    this->normalFromTarget = "camera";
}

///////////////////////////////////////////////////////////////////////
// Class				:	CSysConversionExpression
// Method				:	~CSysConversionExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CSysConversionExpression::~CSysConversionExpression() {
    if (first != nullptr)
        delete first;
    free(const_cast<char *>(system));
}

///////////////////////////////////////////////////////////////////////
// Class				:	CSysConversionExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CSysConversionExpression::getCode(FILE *out, CVariable *dest) {
    if (dest == nullptr) {
        rslo->warning("Useless system conversion\n");
        return;
    }

    assert(((dest->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) == 0);

    lock(op1, first);

    if (normalFrom) {
        // A normal in a named space is not transformed as a vector (GitHub #125): it takes the inverse transpose,
        // the "to" matrix transposed, which ntransform's two-space form applies. The second space is "camera", the
        // identity at bind time and while shading; "current" is the instance's own transform at bind time (a
        // bind-time default would be transformed twice), so it is not used.
        out_printf(out, "\tntransform\t(\"n=SSn\")  %s  %s  \"%s\"  %s \n", dest->codeName(), system, normalFromTarget, op1);
    }
    else {
        out_printf(out, "%s\t%s %s %s\n", opcode, dest->codeName(), system, op1);
    }

    release(op1);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CSysConversionExpression
// Method				:	value
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
int CSysConversionExpression::value(char *dest) {
    char tmp[128];

    if (first->value(tmp)) {
        snprintf(dest, 2 * TOKENSIZE, "%s %s", system, tmp);
        return TRUE;
    }

    return FALSE;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////

// Spec 044 (Phase 7, D-d): an element of an array as the actual of an `output` formal, or as the output operand of a builtin (`fresnel(..., k[1], ...)`,
// `setcomp(c[2], ...)`). The element is copied into a register, the callee works on that, and the new value is stored back into the element
// with the same index, which is evaluated ONCE (before, the write was lost: the callee wrote a temporary nobody read). This holds at every level, for the actual
// of a function of the shader (GitHub #407; RISpec 3.2 passes parameters by reference, so the write is the caller's) and for the output operand of a builtin
// (GitHub #503: an array element is a writable lvalue, and no layer-1 construct is needed).
namespace {

    class CElementActual {
        public:
            // True when `actual` is such an element and the register `temp` now holds it. `varyingTemp`: the register is varying whatever the element's uniformity
            // (a gather() output, GitHub #511, is written for every shading point)
            bool begin(FILE *out, CExpression *actual, bool varyingTemp = false) {
                element = dynamic_cast<CArrayExpression *>(actual);
                if (element == nullptr)
                    return false;
                // the index register has the element's own uniformity: the read and the write of the element then take it as it is (a mismatch would make
                // lock() convert it and release the register)
                index = rslo->lockRegister(SLC_FLOAT | (element->type & SLC_UNIFORM));
                getContainer(out, index, element->item);
                temp = rslo->lockRegister(varyingTemp ? (element->type & ~SLC_UNIFORM) : element->type);
                reload(out);
                return true;
            }

            // The element's current value into the register again (gather() does it at the top of every pass)
            void reload(FILE *out) {
                if (element == nullptr)
                    return;
                CExpression *load = new CArrayExpression(element->array, new CTerminalExpression(index));
                load->getCode(out, temp);
                delete load;
            }

            void end(FILE *out) {
                if (element == nullptr || input)
                    return;
                CExpression *store = new CArrayAssignmentExpression(element->array, new CTerminalExpression(index), new CTerminalExpression(temp));
                store->getCode(out, nullptr);
                delete store;
            }

            // The registers go back after the caller's own release loop (which toggles the lock of an operand it holds): release what is still locked
            void giveBack() {
                if (element == nullptr)
                    return;
                if (temp->type & SLC_LOCKED)
                    rslo->releaseRegister(temp);
                if (index->type & SLC_LOCKED)
                    rslo->releaseRegister(index);
            }

            CArrayExpression *element = nullptr;
            CVariable *index = nullptr;
            CVariable *temp = nullptr;
            bool input = false; // the register is only read by the callee: nothing goes back into the element (GitHub #512)
    };

    // The operand of an output position that is such an element: no "Identifier expected" warning for it
    bool isElementActual(CExpression *e) {
        return dynamic_cast<CArrayExpression *>(e) != nullptr;
    }

    // GitHub #511: the elements given to a gather() as outputs. The gather header names a register for each, the engine writes it in every pass, and the register
    // goes back into the element at the top of the hit block and of the else block (the index was evaluated once, before the loop)
    class CGatherElements {
        public:
            // The register the header names for the output `value`, or nullptr when it is not an element of an array
            CVariable *bind(FILE *out, CExpression *value) {
                CElementActual element;
                if (!element.begin(out, value, true))
                    return nullptr;
                elements.push_back(element);
                return element.temp;
            }

            bool any() const { return !elements.empty(); }

            // At the top of each pass: the element's value into the register, so a point the pass does not write keeps it
            void reload(FILE *out) {
                for (CElementActual &element : elements)
                    element.reload(out);
            }

            // At the top of a block: the register into the element (under the points the block runs for)
            void store(FILE *out) {
                for (CElementActual &element : elements)
                    element.end(out);
            }

            void giveBack() {
                for (CElementActual &element : elements)
                    element.giveBack();
            }

        private:
            std::vector<CElementActual> elements;
    };

    // GitHub #512: the values of the parameter list of texture3d(), bake3d(), occlusion() and indirectdiffuse() that are elements of an array. A value is an option's
    // (the names the engine binds in CTexture3dLookup and COcclusionLookup, which take a varying or a uniform value) or a channel's (any other name: the engine reads
    // or writes it for every point, so it must be varying). bake3d() reads its channels, the others write them.
    enum ListChannels { LIST_NONE, LIST_READ, LIST_WRITTEN };

    ListChannels listChannels(const char *builtin) {
        if (strcmp(builtin, "bake3d") == 0)
            return LIST_READ;
        if (strcmp(builtin, "texture3d") == 0 || strcmp(builtin, "occlusion") == 0 || strcmp(builtin, "indirectdiffuse") == 0)
            return LIST_WRITTEN;
        return LIST_NONE;
    }

    // The index of the first item of the `!` list among the arguments of a prototype, -1 when it has none
    int listStart(const char *prototype) {
        const char *equals = strchr(prototype, '=');
        if (equals == nullptr)
            return -1;
        int n = 0;
        for (const char *c = equals + 1; *c != '\0'; ++c, ++n) {
            if (*c == '!')
                return n;
        }
        return -1;
    }

    // `name` is the (quoted) constant that names a value of the list; a name that is not a constant is a channel
    // The option names are those CTexture3dLookup::bind and COcclusionLookup::bind read (src/libshader/shading/shaderPl.cpp): an option added there must be added here
    bool listOptionName(const char *builtin, const CExpression *name) {
        const CConstantTerminalExpression *constant = dynamic_cast<const CConstantTerminalExpression *>(name);
        if (constant == nullptr)
            return false;
        std::string n = constant->constant;
        if (n.size() >= 2 && n.front() == '"')
            n = n.substr(1, n.size() - 2);
        static const char *const cloudOptions[] = {"coordsystem", "interpolate", "radius", "radiusscale", nullptr};
        static const char *const occlusionOptions[] = {"coordsystem", "maxdist",  "coneangle", "samplebase",    "label",         "bias",         "maxerror", "pointbased",
                                                       "environmentmap", "filename", "maxpixeldist", "maxsolidangle", "environmentcolor", "maxBrightness", "handle", "filemode", nullptr};
        const bool cloud = strcmp(builtin, "texture3d") == 0 || strcmp(builtin, "bake3d") == 0;
        for (const char *const *option = cloud ? cloudOptions : occlusionOptions; *option != nullptr; ++option) {
            if (n == *option)
                return true;
        }
        return false;
    }

    // At the parse of the call: an element of a uniform array that receives a channel makes the array varying, with a warning, as a gather() output does
    void checkListChannelOutputs(const char *builtin, const char *prototype, CList<CExpression *> *p) {
        if (listChannels(builtin) != LIST_WRITTEN)
            return;
        const int start = listStart(prototype);
        if (start < 0)
            return;
        std::vector<const CVariable *> warned; // one warning per array and call
        for (int i = start + 1; i < p->numItems; i += 2) {
            CArrayExpression *element = dynamic_cast<CArrayExpression *>(p->array[i]);
            if (element == nullptr || !(element->array->type & SLC_UNIFORM) || listOptionName(builtin, p->array[i - 1]))
                continue;
            if (std::find(warned.begin(), warned.end(), element->array) == warned.end()) {
                rslo->warning("%s() makes the uniform array \"%s\" varying: its elements are written for every shading point\n", builtin, element->array->symbolName);
                warned.push_back(element->array);
            }
            element->array->type &= ~SLC_UNIFORM;
        }
    }

    // At the code of the call: the elements among the values of the list go through a varying register (a channel; an option keeps the element's uniformity, and a
    // uniform option value is left to the code that compiled it before). The register of a written channel goes back into the element after the call, with the index
    // evaluated once; the others are only loaded. The operand becomes the register, as for an `output` operand.
    void bindListElements(FILE *out, const char *builtin, int plStart, int n, CExpression **expressions, std::vector<CElementActual> &elements,
                          std::vector<CExpression *> &operands) {
        const ListChannels channels = listChannels(builtin);
        if (channels == LIST_NONE)
            return;
        for (int i = plStart + 1; i < n; i += 2) {
            CArrayExpression *e = dynamic_cast<CArrayExpression *>(expressions[i]);
            if (e == nullptr)
                continue;
            const bool option = listOptionName(builtin, expressions[i - 1]);
            if (option && (e->type & SLC_UNIFORM))
                continue;
            CElementActual element;
            if (!element.begin(out, expressions[i], !option))
                continue;
            element.input = option || channels == LIST_READ;
            expressions[i] = new CTerminalExpression(element.temp);
            operands.push_back(expressions[i]);
            elements.push_back(element);
        }
    }

    // GitHub #543: the container of a value of the `!` list that is not a plain variable takes the value's own uniformity. The types of the list are given by the builtin
    // (RISpec 3.2 Tables 15.1 and 15.2 make "blur", "sblur", "tblur" and the shadow "bias" varying), so a varying expression or element goes into a varying register; a uniform
    // one is unchanged. A plain variable does not come here (its uniformity is converted by the branch that follows), and no other operand is touched.
    int listValueContainer(int type, bool listValue, const CExpression *value) {
        if (listValue && !(value->type & SLC_UNIFORM))
            return type & ~SLC_UNIFORM;
        return type;
    }

} // namespace

///////////////////////////////////////////////////////////////////////
// Class				:	CFuncallExpression
// Method				:	CFuncallExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CFuncallExpression::CFuncallExpression(CFunction *f, CList<CExpression *> *p) : CExpression(SLC_NONE) {
    if (f->returnValue != nullptr)
        type = f->returnValue->type;
    function = f;
    error = FALSE;
    line = rslo->lineNo;
    where = rslo->currentLocation();

    // take the container from subexpressions
    if (function->code)
        type |= function->code->type & SLC_UNIFORM;

    // handle the parameters
    if (p == nullptr) {
        // No arguments
        arguments = nullptr;

        if (function->parameters->numItems != 0) {
            rslo->error("Argument count mismatch for %s\n", function->symbolName);
            error = TRUE;
        }
    }
    else {
        // Make sure the parameters match
        CExpression *argument;
        CParameter *parameter;
        CList<CExpression *> *newArguments = new CList<CExpression *>;

        if (p->numItems != function->parameters->numItems) {
            rslo->fatal("Argument count mismatch for %s\n", function->symbolName);
            error = TRUE;
        }
        else {
            for (argument = p->first(), parameter = function->parameters->first(); (argument != nullptr) && (parameter != nullptr); argument = p->next(), parameter = function->parameters->next()) {
                const bool argumentUniform = (argument->type & SLC_UNIFORM) != 0; // read before the argument is replaced
                if (parameter->type & SLC_STRUCT) {
                    // Spec 044: a struct argument is kept as it is, as variables of the caller (a constructor or the value of a call is evaluated into hidden ones)
                    CExpression *pre = nullptr, *post = nullptr;
                    newArguments->push(prepareStructArgument(argument, pre, post, f->symbolName, !(parameter->type & SLC_RDONLY)));
                    if (pre != nullptr)
                        argumentPre = argumentPre == nullptr ? pre : new CTwoExpressions(argumentPre, pre);
                    if (post != nullptr)
                        argumentPost = argumentPost == nullptr ? post : new CTwoExpressions(argumentPost, post);
                }
                else {
                    refuseArgumentShape(parameter, argument, f->symbolName); // GitHub #499
                    CExpression *converted = getConversion(parameter->type & SLC_TYPE_MASK, argument);
                    // Spec 044 (D-e), at every level since GitHub #405/#408: an array of the formal's own element type but not its storage (uniform elements to a varying array) is copied element by element
                    if ((parameter->type & SLC_ARRAY) && !(parameter->type & SLC_UNIFORM) && isWholeArray(converted)) {
                        CVariable *source = converted->getVariable();
                        if (source != nullptr && (source->type & SLC_ARRAY) && (source->type & SLC_UNIFORM) && !(source->type & SLC_STRUCT) && !source->resizable && !source->unsized && !(source->type & SLC_EXTERN)) {
                            char name[48];
                            snprintf(name, sizeof(name), "__arr%d", rslo->hiddenCounter++);
                            CVariable *hidden = rslo->newVariable(name, (source->type & (SLC_TYPE_MASK | SLC_SUB_TYPE_MASK)) | SLC_ARRAY, std::max(1, resolvedArrayLength(source)));
                            const int length = resolvedArrayLength(source);
                            for (int k = 0; k < length; ++k) {
                                char number[16];
                                snprintf(number, sizeof(number), "%d", k);
                                CExpression *store = new CArrayAssignmentExpression(hidden, new CConstantTerminalExpression(SLC_FLOAT | SLC_UNIFORM, strdup(number)),
                                                                                    new CArrayExpression(source, new CConstantTerminalExpression(SLC_FLOAT | SLC_UNIFORM, strdup(number))));
                                arrayCopyCode = arrayCopyCode == nullptr ? store : new CTwoExpressions(arrayCopyCode, store);
                            }
                            delete converted;
                            converted = new CTerminalExpression(hidden);
                        }
                    }
                    newArguments->push(converted);
                }
                if (!argumentUniform) {
                    type &= ~SLC_UNIFORM;
                }
            }
        }

        delete p;
        arguments = newArguments;
    }

    // Spec 044: a function that returns a struct lands in hidden variables of the caller, which start at the defaults of the type
    if (f->returnValue != nullptr && (f->returnValue->type & SLC_STRUCT) && f->returnValue->structType != nullptr)
        makeStructReturnTarget(*f->returnValue->structType, returnLeaves, returnInit);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CFuncallExpression
// Method				:	~CFuncallExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CFuncallExpression::~CFuncallExpression() {
    CExpression *cExpression;

    if (arguments != nullptr) {
        while ((cExpression = arguments->pop()) != nullptr)
            delete cExpression;
        delete arguments;
    }
    delete argumentPre;
    delete argumentPost;
    delete returnInit;
    delete arrayCopyCode;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CFuncallExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CFuncallExpression::getCode(FILE *out, CVariable *dest) {
    CVariable **c = nullptr;
    int i, j;
    CExpression *cParameter;
    CParameter *cP;
    CVariable *cVariable;
    CVariable *temp = nullptr;
    std::vector<CElementActual> elements;

    if (error == TRUE)
        return;

    // FR-004, FR-005: the references the function made to scope-restricted globals (L, Cl, Ol, ...) while its
    // own shader type was unknown (see CScriptContext::getVariable) are checked now that it is inlined into a
    // shader: each one the shader's type does not have is reported once, at the reference's own file and line,
    // with the message of a direct reference. Once per function, however often it is called; nested calls
    // check themselves through their own getCode. A function that is never called is never checked.
    if (rslo->collectingVariables && !function->scopedReadsChecked) {
        function->scopedReadsChecked = true;
        for (const CScopedGlobalRead &read : function->scopedReads) {
            auto scope = rslo->globalVarScope.find(read.name);
            if (scope != rslo->globalVarScope.end() && !(scope->second & rslo->shaderType))
                rslo->errorAt(read.where, "Variable \"%s\" is not valid in this shader type\n", read.name.c_str());
        }
    }

    // the front-end observer (api/frontObserver.h, a test seam, null in production): a call of a function of the shader, seen once, in the traversal that
    // collects the variables; the blocks and loops the parser makes out of `{}` and `while` are not calls
    if (rslo->collectingVariables && strcmp(function->symbolName, constantBlockName) != 0 && strcmp(function->symbolName, constantLoopName) != 0) {
        if (rslcapi::IFrontObserver *observer = rslcapi::frontObserverSlot())
            observer->onCall(function->symbolName, rslo->varyingDepth, line);
    }

    const bool structReturn = function->returnValue != nullptr && (function->returnValue->type & SLC_STRUCT);

    // Spec 044: the code that makes the struct arguments variables of the caller, and the copies of uniform arrays that a varying array formal reads, run
    // in the caller, before the body
    if (argumentPre != nullptr)
        argumentPre->getCode(out, nullptr);
    if (arrayCopyCode != nullptr)
        arrayCopyCode->getCode(out, nullptr);

    // Check the return value
    if (structReturn) {
        // the value is the hidden variables of the caller, which start at the defaults of the type; nothing is written to dest
        if (returnInit != nullptr)
            returnInit->getCode(out, nullptr);
        for (size_t k = 0; k < function->returnValue->structLeaves.size() && k < returnLeaves.size(); ++k)
            function->returnValue->structLeaves[k]->mapping = returnLeaves[k];
    }
    else if (dest == nullptr) {
        if (function->returnValue != nullptr) {
            temp = rslo->lockRegister(type);
            dest = temp;
        }
    }
    else {
        if (function->returnValue == nullptr) {
            rslo->error("Function %s does not have a return value\n", function->funcName);
            return;
        }

        assert(((dest->type & SLC_UNIFORM) ^ (type & SLC_UNIFORM)) == 0);
    }

    // Set the return value to dest
    if (function->returnValue != nullptr && !structReturn)
        function->returnValue->mapping = dest;

    // Figure out which variables the extern variables refer to
    for (cVariable = function->variables->first(); cVariable != nullptr; cVariable = function->variables->next()) {
        if (cVariable->type & SLC_EXTERN) {
            CFunction *lFunction;

            // Spec 044: a leaf of an extern struct variable is found through its aggregate (the same struct type, or one error)
            if (externStructLeaf(cVariable))
                continue;

            for (lFunction = rslo->runtimeFunctionStack->last(); lFunction != nullptr; lFunction = rslo->runtimeFunctionStack->prev()) {
                CVariable *tVariable = lFunction->getVariable(cVariable->symbolName, TRUE);

                if (tVariable != nullptr) {
                    if (cVariable->cName != nullptr)
                        free(cVariable->cName);
                    cVariable->cName = strdup(tVariable->codeName());
                    cVariable->externTarget = (cVariable->type & SLC_ARRAY) ? tVariable : nullptr; // spec 044: an extern array is what the variable it names is
                    break;
                }
            }

            if (lFunction == nullptr) {
                rslo->error("Extern variable \"%s\" is not found\n", cVariable->symbolName);
            }
        }
        else {
            rslo->addVariable(cVariable);
        }
    }

    // Save the current function on the stack
    rslo->runtimeFunctionStack->push(function);

    i = 0;
    if (arguments != nullptr) {
        c = new CVariable *[arguments->numItems];

        // Go over the parameters and convert them as necessary
        for (cP = function->parameters->first(), cParameter = arguments->first(); cParameter != nullptr; cParameter = arguments->next(), cP = function->parameters->next()) {
            if (cP->type & SLC_STRUCT) {
                bindStructFormal(cP, cParameter); // the formal's leaves are the actual's
                continue;
            }

            CVariable *cVar = cParameter->getVariable();

            // Spec 044 (D-d): an element given to an `output` formal is copied in and, after the call, back
            if (cVar == nullptr && (cP->type & SLC_OUTPUT) && !(cP->type & SLC_RDONLY) && !((cParameter->type ^ cP->type) & SLC_UNIFORM)) {
                CElementActual element;
                if (element.begin(out, cParameter)) {
                    cP->mapping = element.temp;
                    elements.push_back(element);
                    continue;
                }
            }

            if (cVar == nullptr) {
                getContainer(out, cP->type, cVar, cParameter);
                c[i++] = cVar;
            }
            else if (((cVar->type & SLC_UNIFORM) ^ (cP->type & SLC_UNIFORM)) && !isResizableArray(cVar)) {
                getContainer(out, cP->type, cVar, cParameter);
                c[i++] = cVar;
            }

            assert(cVar != nullptr);
            cP->mapping = cVar;

            // Spec 044 (Phase 9): a resizable array to a formal that has a fixed length of its own is an error at the call; the formal remembers the call's place
            if (cP->type & SLC_ARRAY) {
                cP->boundAt = where;
                if (rslo->collectingVariables && !cP->unsized && !(cP->type & SLC_PARAMETER) && isResizableArray(cVar)) {
                    rslo->errorAt(where, "\"%s\" takes an array of fixed length; \"%s\" is resizable\n", function->symbolName, cVar->symbolName);
                }
            }
        }
    }
    else {
        c = nullptr;
    }

    // Go over the init code
    if (function->initExpression != nullptr)
        function->initExpression->getCode(out, nullptr);

    // Go over the code
    if (function->code != nullptr)
        function->code->getCode(out, nullptr);

    // Spec 044 (D-d): the new values of the elements given to `output` formals go back, in the opposite order
    for (size_t k = elements.size(); k-- > 0;)
        elements[k].end(out);
    for (CElementActual &element : elements)
        element.giveBack();

    // Spec 044 (Phase 8): an element of an array of structs given to an `output` struct formal goes back into the array
    if (argumentPost != nullptr)
        argumentPost->getCode(out, nullptr);

    // Release the locked registers
    for (j = 0; j < i; j++) {
        if (c[j]->type & SLC_LOCKED) {
            rslo->releaseRegister(c[j]);
        }
    }

    if (c != nullptr)
        delete[] c;

    if (temp != nullptr)
        rslo->releaseRegister(temp);

    // Restore the runtime function stack
    rslo->runtimeFunctionStack->pop();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CBuiltinExpression
// Method				:	CBuiltinExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CBuiltinExpression::CBuiltinExpression(CFunctionPrototype *f, CList<CExpression *> *p) : CExpression(f->functionType), where(rslo->currentLocation()) {
    int fa = SLC_UNIFORM;
    int i;
    CExpression *cEx;

    checkBuiltinArrayArguments(f->symbolName, f->prototype, p);
    checkListChannelOutputs(f->symbolName, f->prototype, p); // GitHub #512

    replacementPrototype = nullptr;

    if (f->nonuniform == TRUE) {
        fa = 0;
    }
    else {
        for (cEx = p->first(); cEx != nullptr; cEx = p->next()) {
            fa &= cEx->type & SLC_UNIFORM;
        }
    }

    if (strcmp(f->symbolName, "texture") == 0) {
        arguments = nullptr;

        if (strcmp(f->prototype, "c=SF!") == 0) {
            arguments = new CList<CExpression *>;
            arguments->push((*p)[0]);
            arguments->push((*p)[1]);
            arguments->push(new CTerminalExpression(rslo->getVariable("s")));
            arguments->push(new CTerminalExpression(rslo->getVariable("t")));
            for (i = 2; i < p->numItems; i++) {
                arguments->push((*p)[i]);
            }

            replacementPrototype = "c=SFff!";
        }
        else if (strcmp(f->prototype, "f=SF!") == 0) {
            arguments = new CList<CExpression *>;
            arguments->push((*p)[0]);
            arguments->push((*p)[1]);
            arguments->push(new CTerminalExpression(rslo->getVariable("s")));
            arguments->push(new CTerminalExpression(rslo->getVariable("t")));
            for (i = 2; i < p->numItems; i++) {
                arguments->push((*p)[i]);
            }

            replacementPrototype = "f=SFff!";
        }
        else if (strcmp(f->prototype, "f=SFfffffff!") == 0) {
            arguments = new CList<CExpression *>;
            arguments->push((*p)[0]);
            arguments->push(new CConstantTerminalExpression(SLC_FLOAT | SLC_UNIFORM, strdup("0")));
            arguments->push((*p)[1]);
            arguments->push((*p)[2]);
            arguments->push((*p)[3]);
            arguments->push((*p)[4]);
            arguments->push((*p)[5]);
            arguments->push((*p)[6]);
            arguments->push((*p)[7]);
            arguments->push((*p)[8]);
            for (i = 9; i < p->numItems; i++) {
                arguments->push((*p)[i]);
            }

            replacementPrototype = "f=SFffffffff!";
        }
        else if (strcmp(f->prototype, "c=SFfffffff!") == 0) {
            arguments = new CList<CExpression *>;
            arguments->push((*p)[0]);
            arguments->push(new CConstantTerminalExpression(SLC_FLOAT | SLC_UNIFORM, strdup("0")));
            arguments->push((*p)[1]);
            arguments->push((*p)[2]);
            arguments->push((*p)[3]);
            arguments->push((*p)[4]);
            arguments->push((*p)[5]);
            arguments->push((*p)[6]);
            arguments->push((*p)[7]);
            arguments->push((*p)[8]);
            for (i = 9; i < p->numItems; i++) {
                arguments->push((*p)[i]);
            }

            replacementPrototype = "c=SFffffffff!";
        }

        if (arguments != nullptr) {
            p = arguments;
        }
    }
    else if (strcmp(f->symbolName, "bump") == 0) {
        if (strcmp(f->prototype, "n=SFnvv!") == 0) {
            p->push(new CTerminalExpression(rslo->getVariable("s")));
            p->push(new CTerminalExpression(rslo->getVariable("t")));
            replacementPrototype = "n=SFvvff!";
        }
    }

    function = f;
    arguments = p;
    type |= fa;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CBuiltinExpression
// Method				:	~CBuiltinExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CBuiltinExpression::~CBuiltinExpression() {
    CExpression *cExpression;

    if (arguments != nullptr) {
        while ((cExpression = arguments->pop()) != nullptr)
            delete cExpression;
        delete arguments;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CBuiltinExpression
// Method				:	getVariable
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
static char getExpressionType(CExpression *e) {
    if (e->type & SLC_FLOAT)
        return 'f';
    else if (e->type & SLC_VECTOR) {
        if (e->type & SLC_VVECTOR)
            return 'v';
        if (e->type & SLC_VNORMAL)
            return 'n';
        if (e->type & SLC_VPOINT)
            return 'p';
        if (e->type & SLC_VCOLOR)
            return 'c';
        else
            return 'v';
    }
    else if (e->type & SLC_MATRIX)
        return 'm';
    else if (e->type & SLC_STRING)
        return 's';
    else
        return 'o';
}

void CBuiltinExpression::getCode(FILE *out, CVariable *dest) {
    // FR-023: a builtin whose shader-type mask excludes the shader's type is refused, once per call, at the
    // call's position. Code generation, variable-collection traversal only: a call inside a function that is
    // never called is never checked. A mask of 0 means no restriction (bake3d, texture3d, the DSO operands,
    // the message-passing builtins).
    if (rslo->collectingVariables && !contextReported && function->compatibleShaders != 0 && !(function->compatibleShaders & rslo->shaderType)) {
        contextReported = true;
        rslo->errorAt(where, "Function \"%s\" is valid only in %s shaders, not in %s shader\n", function->symbolName, shaderMaskText(function->compatibleShaders).c_str(), shaderTypeWithArticle(rslo->shaderType).c_str());
    }

    // FR-020, FR-021: a traced shadow() (a string literal "raytrace" or "shadow" for its name) in a shader that is not a light, outside every illuminance body on
    // the inlining path, answers 0: it has no light to trace toward. Warn once for the call, at its position; the compile succeeds and the object does not change.
    // A variable for the name never warns (the name is a run-time value), nor does a map name, nor a call inside illuminance or in a light.
    if (rslo->collectingVariables && !tracedReported && rslo->illuminanceDepth == 0 && rslo->shaderType != SLC_LIGHT && strcmp(function->symbolName, "shadow") == 0 &&
        arguments != nullptr && arguments->numItems > 0) {
        const CConstantTerminalExpression *name = dynamic_cast<const CConstantTerminalExpression *>((*arguments)[0]);
        if (name != nullptr && (name->type & SLC_STRING) && (strcmp(name->constant, "\"raytrace\"") == 0 || strcmp(name->constant, "\"shadow\"") == 0)) {
            tracedReported = true;
            rslo->warningAt(where, "shadow(%s) outside illuminance in %s shader answers 0: call it inside illuminance or from a light\n", name->constant,
                            shaderTypeWithArticle(rslo->shaderType).c_str());
        }
    }

    // Spec 044 (Phase 9): a formal or an extern that turned out to be a resizable array, given to a builtin that takes none
    if (rslo->collectingVariables && !resizableReported)
        resizableReported = refuseResizableArguments(function->symbolName, arguments, where);

    char **op;
    CVariable **c;
    int nParameters;
    int i;
    CExpression *cParameter;
    CExpression **expressions;
    int cPrototype;
    char usedPrototype[512];
    int uPrototype;
    CVariable *d;
    CVariable *temp = nullptr;
    const char *fprototype;
    int plStart = -1;

    if (replacementPrototype == nullptr) {
        fprototype = function->prototype;
    }
    else {
        fprototype = replacementPrototype;
    }

    if (dest == nullptr) {
        if (fprototype[0] == 'o') {
            d = nullptr;
        }
        else {
            temp = rslo->lockRegister(type);
            d = temp;
        }
    }
    else {
        if (fprototype[0] == 'o') {
            rslo->error("Function %s does not return anything\n", function->symbolName);
            return;
        }

        d = dest;
    }

    nParameters = arguments->numItems;

    op = new char *[nParameters];
    c = new CVariable *[nParameters];
    expressions = new CExpression *[nParameters];

    uPrototype = 2;
    cPrototype = 2;

    usedPrototype[0] = fprototype[0];
    usedPrototype[1] = '=';

    bool parameterList = false;
    for (i = 0, cParameter = arguments->first(); cParameter != nullptr;) {
        if (fprototype[cPrototype] == 'f') {
            expressions[i] = getConversion(SLC_FLOAT, cParameter);
            usedPrototype[uPrototype++] = 'f';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'v') {
            expressions[i] = getConversion(SLC_VECTOR | SLC_VVECTOR, cParameter);
            usedPrototype[uPrototype++] = 'v';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'n') {
            expressions[i] = getConversion(SLC_VECTOR | SLC_VNORMAL, cParameter);
            usedPrototype[uPrototype++] = 'n';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'p') {
            expressions[i] = getConversion(SLC_VECTOR | SLC_VPOINT, cParameter);
            usedPrototype[uPrototype++] = 'p';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'c') {
            expressions[i] = getConversion(SLC_VECTOR | SLC_VCOLOR, cParameter);
            usedPrototype[uPrototype++] = 'c';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'm') {
            expressions[i] = getConversion(SLC_MATRIX, cParameter);
            usedPrototype[uPrototype++] = 'm';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 's') {
            expressions[i] = getConversion(SLC_STRING, cParameter);
            usedPrototype[uPrototype++] = 's';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'F') {
            expressions[i] = getConversion(SLC_FLOAT, cParameter);
            if (expressions[i]->getVariable() == nullptr && !isElementActual(expressions[i]))
                rslo->warning("Identifier expected as return value\n");
            usedPrototype[uPrototype++] = 'F';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'V') {
            expressions[i] = getConversion(SLC_VECTOR | SLC_VVECTOR, cParameter);
            if (expressions[i]->getVariable() == nullptr && !isElementActual(expressions[i]))
                rslo->warning("Identifier expected as return value\n");
            usedPrototype[uPrototype++] = 'V';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'N') {
            expressions[i] = getConversion(SLC_VECTOR | SLC_VNORMAL, cParameter);
            if (expressions[i]->getVariable() == nullptr && !isElementActual(expressions[i]))
                rslo->warning("Identifier expected as return value\n");
            usedPrototype[uPrototype++] = 'N';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'P') {
            expressions[i] = getConversion(SLC_VECTOR | SLC_VPOINT, cParameter);
            if (expressions[i]->getVariable() == nullptr && !isElementActual(expressions[i]))
                rslo->warning("Identifier expected as return value\n");
            usedPrototype[uPrototype++] = 'P';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'C') {
            expressions[i] = getConversion(SLC_VECTOR | SLC_VCOLOR, cParameter);
            if (expressions[i]->getVariable() == nullptr && !isElementActual(expressions[i]))
                rslo->warning("Identifier expected as return value\n");
            usedPrototype[uPrototype++] = 'C';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'M') {
            expressions[i] = getConversion(SLC_MATRIX, cParameter);
            if (expressions[i]->getVariable() == nullptr && !isElementActual(expressions[i]))
                rslo->warning("Identifier expected as return value\n");
            usedPrototype[uPrototype++] = 'M';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if (fprototype[cPrototype] == 'S') {
            expressions[i] = getConversion(SLC_STRING, cParameter);
            if (expressions[i]->getVariable() == nullptr && !isElementActual(expressions[i]))
                rslo->warning("Identifier expected as return value\n");
            usedPrototype[uPrototype++] = 'S';
            cPrototype++;
            i++;
            cParameter = arguments->next();
        }
        else if ((fprototype[cPrototype] == '+') || (fprototype[cPrototype] == '*')) {
            cPrototype--;
        }
        else if (fprototype[cPrototype] == '.') {
            expressions[i] = cParameter;
            usedPrototype[uPrototype++] = getExpressionType(cParameter);
            cPrototype++;
            i++;
            cParameter = arguments->next();

            if (usedPrototype[uPrototype - 1] == 'o') {
                assert(FALSE);
            }
        }
        else if (fprototype[cPrototype] == '!') {
            if (plStart == -1)
                plStart = i;

            if (parameterList == false) {
                parameterList = true;
                expressions[i] = getConversion(SLC_STRING, cParameter);
                usedPrototype[uPrototype++] = 'S';
            }
            else {
                expressions[i] = cParameter;
                usedPrototype[uPrototype++] = getExpressionType(cParameter);
            }

            i++;
            cParameter = arguments->next();
        }
    }

    usedPrototype[uPrototype] = '\0';

    if (plStart == -1)
        plStart = nParameters;

    // Spec 044 (D-d): an element given to an output operand is copied into a register and back; the operand is then that register
    std::vector<CElementActual> elements;
    std::vector<CExpression *> elementOperands;
    for (i = 0; i < nParameters; i++) {
        if (i < plStart && usedPrototype[i + 2] >= 'A' && usedPrototype[i + 2] <= 'Z' && isElementActual(expressions[i])) {
            CElementActual element;
            if (element.begin(out, expressions[i])) {
                expressions[i] = new CTerminalExpression(element.temp);
                elementOperands.push_back(expressions[i]);
                elements.push_back(element);
            }
        }
    }

    bindListElements(out, function->symbolName, plStart, nParameters, expressions, elements, elementOperands); // GitHub #512

    for (i = 0; i < nParameters; i++) {
        int dt = type;

        c[i] = expressions[i]->getVariable();
        op[i] = nullptr;

        if ((i >= plStart) || ((usedPrototype[i + 2] >= 'A') && (usedPrototype[i + 2] <= 'Z'))) {
            dt &= ~SLC_VARYING;
            dt |= SLC_UNIFORM;
        }

        if (c[i] == nullptr) {
            getContainer(out, listValueContainer(dt, i >= plStart, expressions[i]), c[i], expressions[i]);
            op[i] = c[i]->codeName();
        }
        else if ((c[i]->type & SLC_UNIFORM) ^ (dt & SLC_UNIFORM)) {
            getContainer(out, type, c[i], expressions[i]);
            op[i] = c[i]->codeName();
        }
        else {
            op[i] = c[i]->codeName();
            c[i] = nullptr;
        }
    }

    if (function->dso == FALSE) {
        out_printf(out, "\t%s\t(\"%s\") ", function->symbolName, usedPrototype);
    }
    else {
        out_printf(out, "\tDSO %s\t(\"%s\") ", function->symbolName, usedPrototype);
    }

    if (d != nullptr) {
        out_printf(out, " %s ", d->codeName());
    }

    for (i = 0; i < nParameters; i++) {
        out_printf(out, " %s ", op[i]);
    }

    out_printf(out, "\n");

    for (size_t k = elements.size(); k-- > 0;)
        elements[k].end(out);
    // Release the locked registers
    for (i = 0; i < arguments->numItems; i++) {
        if (c[i] != nullptr) {
            rslo->releaseRegister(c[i]);
        }
        else {
        }
    }

    for (CElementActual &element : elements)
        element.giveBack();
    for (CExpression *e : elementOperands)
        delete e;

    if (d != dest) {
        rslo->releaseRegister(temp);
    }

    delete[] expressions;
    delete[] op;
    delete[] c;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CConditionalExpression
// Method				:	CConditionalExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CConditionalExpression::CConditionalExpression(int exprType, CExpression *condExpr, CExpression *first, CExpression *second) : CExpression(exprType) {
    this->condition = getConversion(SLC_FLOAT, condExpr);
    this->trueExpression = getConversion(exprType, first);
    this->falseExpression = getConversion(exprType, second);

    if (!(condExpr->type & SLC_UNIFORM))
        this->type &= ~SLC_UNIFORM;
    if (!(trueExpression->type & SLC_UNIFORM))
        this->type &= ~SLC_UNIFORM;
    if (!(falseExpression->type & SLC_UNIFORM))
        this->type &= ~SLC_UNIFORM;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CConditionalExpression
// Method				:	~CConditionalExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CConditionalExpression::~CConditionalExpression() {
    delete condition;
    delete trueExpression;
    delete falseExpression;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CConditionalExpression
// Method				:	getCode
// Description			:	(see expression)
// Return Value			:	-
// Comments				:
void CConditionalExpression::getCode(FILE *out, CVariable *dest) {
    char elseLabel[32];
    char endLabel[32];

    rslo->newLabel(elseLabel);
    rslo->newLabel(endLabel);

    // Note condition variables must always be varying
    // so we use a HACK to force varying conditions (or else behaves badly, acting as ifever)
    const bool varyingBranches = !(condition->type & SLC_UNIFORM); // the declared storage of the condition, before the hack below changes the type
    int typeSave = type;
    type &= ~SLC_UNIFORM;
    lock(cond, condition);
    type = typeSave;

    out_printf(out, "%s\t%s %s\n", opcodeIf, cond, elseLabel);

    release(cond);

    {
        CVaryingRegion region(varyingBranches);
        getContainer(out, dest, trueExpression);
    }

    out_printf(out, "%s:\n", elseLabel);
    out_printf(out, "%s\t%s\n", opcodeElse, endLabel);

    {
        CVaryingRegion region(varyingBranches);
        getContainer(out, dest, falseExpression);
    }

    out_printf(out, "%s:\n", endLabel);
    out_printf(out, "%s\n", opcodeEndif);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CAssignmentExpression
// Method				:	CAssignmentExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CAssignmentExpression::CAssignmentExpression(CVariable *f, CExpression *s) : CExpression(f->type) {
    if (f->type & SLC_RDONLY) {
        rslo->error("Can not assign to rdonly %s\n", f->symbolName);
    }

    if (f->type & SLC_UNIFORM) {
        if (!(s->type & SLC_UNIFORM)) {
            rslo->error("Can not assign varying to uniform %s\n", f->symbolName);
        }
    }

    first = f;
    second = s;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAssignmentExpression
// Method				:	~CAssignmentExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CAssignmentExpression::~CAssignmentExpression() {
    if (second != nullptr)
        delete second;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAssignmentExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CAssignmentExpression::getCode(FILE *out, CVariable *dest) {
    getContainer(out, first, second);

    if (dest != nullptr) {
        CExpression *t = new CTerminalExpression(first);

        getContainer(out, dest, t);

        delete t;
    }
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayAssignmentExpression
// Method				:	CArrayAssignmentExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CArrayAssignmentExpression::CArrayAssignmentExpression(CVariable *f, CExpression *i, CExpression *s) : CExpression(f->type) {
    if (f->type & SLC_RDONLY) {
        rslo->error("Can not assign to rdonly %s\n", f->symbolName);
    }

    if (f->type & SLC_UNIFORM) {
        if (!(s->type & SLC_UNIFORM)) {
            rslo->error("Can not assign varying to uniform %s\n", f->symbolName);
        }
    }

    first = f;
    refuseWholeArrayValue(i, "[]") || refuseWholeArrayValue(s, "[]="); // GitHub #499
    index = getConversion(SLC_FLOAT | (type & SLC_UNIFORM), i);
    second = getConversion((first->type & SLC_TYPE_MASK) | (type & SLC_UNIFORM), s);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAssignmentExpression
// Method				:	~CAssignmentExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CArrayAssignmentExpression::~CArrayAssignmentExpression() {
    if (second != nullptr)
        delete second;
    if (index != nullptr)
        delete index;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayAssignmentExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CArrayAssignmentExpression::getCode(FILE *out, CVariable *dest) {
    const char *opcode = nullptr;

    // GitHub #512: the array became varying after this store was read (a channel of texture3d() and the like): store with a varying index and value
    if ((type & SLC_UNIFORM) && !(first->type & SLC_UNIFORM)) {
        type &= ~SLC_UNIFORM;
        index = getConversion(SLC_FLOAT, index);
        second = getConversion(first->type & SLC_TYPE_MASK, second);
    }

    lock(opi, index); // Get float index
    lock(op, second); // Get the second code

    if (first->type & SLC_FLOAT) {
        opcode = opcodeFToArray;
    }
    else if (first->type & SLC_VECTOR) {
        opcode = opcodeVToArray;
    }
    else if (first->type & SLC_MATRIX) {
        opcode = opcodeMToArray;
    }
    else if (first->type & SLC_STRING) {
        opcode = opcodeSToArray;
    }
    else {
        assert(FALSE);
    }

    if (isResizableArray(first)) {
        // A resizable array (spec 044, Phase 9): the write is checked against the header's length at run time
        if (first->type & SLC_FLOAT)
            opcode = opcodeRAStoreF;
        else if (first->type & SLC_VECTOR)
            opcode = opcodeRAStoreV;
        else if (first->type & SLC_MATRIX)
            opcode = opcodeRAStoreM;
        else
            opcode = opcodeRAStoreS;

        out_printf(out, "%s\t%s %s %s\n", opcode, first->codeName(), opi, op);
    }
    else if (rslo->layer1Used && !rslo->generatingInit) {
        // An RSL 2.0 object (R9): the write is checked against the array's length (see CArrayExpression::getCode)
        if (first->type & SLC_FLOAT)
            opcode = opcodeChkStoreF;
        else if (first->type & SLC_VECTOR)
            opcode = opcodeChkStoreV;
        else if (first->type & SLC_MATRIX)
            opcode = opcodeChkStoreM;
        else
            opcode = opcodeChkStoreS;

        out_printf(out, "%s\t%s %s %s %d\n", opcode, first->codeName(), opi, op, resolvedArrayLength(first));
    }
    else {
        out_printf(out, "%s\t%s %s %s\n", opcode, first->codeName(), opi, op);
    }

    if (dest != nullptr) {
        assert((dest->type & SLC_ARRAY) == 0);
        getConversion(out, dest, second);
    }

    release(op);
    release(opi);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayUpdateExpression
// Method				:	CArrayUpdateExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CArrayUpdateExpression::CArrayUpdateExpression(CVariable *f, CExpression *i, CExpression *s, const char *opcodeFloat, const char *opcodeVector, const char *opcodeMatrix) : CExpression(f->type) {
    first = f;
    arrayAssigner = nullptr;

    // Ensure index is float
    refuseWholeArrayValue(i, "[]") || refuseWholeArrayValue(s, "[]="); // GitHub #499
    index = getConversion(SLC_FLOAT | (type & SLC_UNIFORM), i);

    // pre-reseve the register (needs 1 register for index for both load and store)
    indexVar = rslo->lockRegister(SLC_FLOAT | (type & SLC_UNIFORM));

    // Create Accessor
    if (CExpression *arrayAccessor = new CArrayExpression(first, new CTerminalExpression(indexVar))) {
        // Create update expression
        if (CExpression *second = getOperation(arrayAccessor, s, opcodeFloat, opcodeVector, opcodeMatrix, nullptr, 0)) {
            // Create expression to store it again
            arrayAssigner = new CArrayAssignmentExpression(first, new CTerminalExpression(indexVar), second);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CAssignmentExpression
// Method				:	~CAssignmentExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CArrayUpdateExpression::~CArrayUpdateExpression() {
    if (index != nullptr)
        delete index;
    if (arrayAssigner != nullptr)
        delete arrayAssigner;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayAssignmentExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CArrayUpdateExpression::getCode(FILE *out, CVariable *dest) {
    // generate the u->v conversion if needed of index
    getContainer(out, indexVar, index);
    // previous getContainer() unlocks indexVar, relock it
    indexVar->type |= SLC_LOCKED;
    // generate the load, arithmetic and final store
    arrayAssigner->getCode(out, dest);
    // release indexVar
    rslo->releaseRegister(indexVar);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayMove
// Method				:	CArrayMove
// Description			:	Ctor
// Return Value			:	-
// Comments				:	Note that e array holds the last item first
CArrayMove::CArrayMove(CVariable *f, CList<CExpression *> *e) : CExpression(f->type & (~SLC_ARRAY)) {
    CExpression *cExpression;
    int numItems = 0;

    first = f;
    items = new CList<CExpression *>;

    while ((cExpression = e->pop()) != nullptr) {

        refuseWholeArrayValue(cExpression, "{}"); // GitHub #499: an initialiser item is a value
        items->push(getConversion(f->type & (SLC_TYPE_MASK | SLC_UNIFORM), cExpression));

        numItems++;
    }

    if (f->type & SLC_ARRAY) {
        if (f->numItems == numItems || f->resizable || f->unsized || (f->type & SLC_EXTERN)) {
            // a resizable array takes the items it is given; an unsized formal or an extern is checked when the call is generated
        }
        else {
            rslo->error("Number of items mismatch for %s\n", f->symbolName);
        }
    }
    else {
        rslo->error("Array expected in assignment to %s\n", f->symbolName);
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayMove
// Method				:	~CArrayMove
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CArrayMove::~CArrayMove() {
    CExpression *cExpression;

    while ((cExpression = items->pop()) != nullptr) {
        delete cExpression;
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayMove
// Method				:	CArrayMove
// Description			:	Ctor
// Return Value			:	-
// Comments				:
void CArrayMove::getCode(FILE *out, CVariable *dest) {
    int i;
    CExpression *cExpression;
    char tmp[32];
    const char *opcode = nullptr;

    type = first->type & (~SLC_ARRAY); // GitHub #512: the array may have become varying since the ctor (a channel of texture3d() and the like): the indices follow it

    if (dest != nullptr) {
        rslo->error("Nested array assignments are not supported yet\n");
        return;
    }

    if (first->type & SLC_FLOAT) {
        opcode = opcodeFToArray;
    }
    else if (first->type & SLC_VECTOR) {
        opcode = opcodeVToArray;
    }
    else if (first->type & SLC_MATRIX) {
        opcode = opcodeMToArray;
    }
    else if (first->type & SLC_STRING) {
        opcode = opcodeSToArray;
    }
    else {
        assert(FALSE);
    }

    // A resizable array takes its items by push (the declaration made it empty)
    if (isResizableArray(first)) {
        if (first->type & SLC_FLOAT)
            opcode = opcodeRAPushF;
        else if (first->type & SLC_VECTOR)
            opcode = opcodeRAPushV;
        else if (first->type & SLC_MATRIX)
            opcode = opcodeRAPushM;
        else
            opcode = opcodeRAPushS;

        for (cExpression = items->first(); cExpression != nullptr; cExpression = items->next()) {
            CVariable *cVariable = getContainer(out, first->type & (SLC_TYPE_MASK | SLC_UNIFORM), cExpression);

            out_printf(out, "%s %s %s\n", opcode, first->codeName(), cVariable->codeName());

            if (cVariable->type & SLC_LOCKED) {
                rslo->releaseRegister(cVariable);
            }
        }
        return;
    }

    // An unsized formal or an extern that stands for a fixed array: the count is checked now that the array is known
    if (first->unsized || (first->type & SLC_EXTERN)) {
        if (resolvedArrayLength(first) != items->numItems) {
            if (rslo->collectingVariables)
                rslo->error("Number of items mismatch for %s\n", first->symbolName);
            return;
        }
    }

    // An RSL 2.0 object (R9): the initialiser's stores are the checked ones too (their indices are constants inside the array); not in the
    // code of a parameter's default (R19)
    const bool checked = rslo->layer1Used && !rslo->generatingInit;
    if (checked) {
        if (first->type & SLC_FLOAT)
            opcode = opcodeChkStoreF;
        else if (first->type & SLC_VECTOR)
            opcode = opcodeChkStoreV;
        else if (first->type & SLC_MATRIX)
            opcode = opcodeChkStoreM;
        else
            opcode = opcodeChkStoreS;
    }

    for (i = 0, cExpression = items->first(); cExpression != nullptr; cExpression = items->next(), i++) {
        CVariable *cVariable = getContainer(out, first->type & (SLC_TYPE_MASK | SLC_UNIFORM), cExpression);

        snprintf(tmp, sizeof(tmp), "%d", i);

        CExpression *iVariable = new CConstantTerminalExpression(SLC_UNIFORM | SLC_FLOAT, tmp);

        lock(iname, iVariable);

        if (checked)
            out_printf(out, "%s %s %s %s %d\n", opcode, first->codeName(), iname, cVariable->codeName(), resolvedArrayLength(first));
        else
            out_printf(out, "%s %s %s %s\n", opcode, first->codeName(), iname, cVariable->codeName());

        release(iname);

        if (cVariable->type & SLC_LOCKED) {
            rslo->releaseRegister(cVariable);
        }
    }
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CUpdateExpression
// Method				:	CUpdateExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CUpdateExpression::CUpdateExpression(CVariable *f, const char *floatOpcode, const char *vectorOpcode, int isPre, CExpression *s) : CExpression(f->type) {
    first = f;
    second = getConversion(f->type & SLC_TYPE_MASK, s);

    if (f->type & SLC_RDONLY) {
        rslo->error("Can not assign to rdonly %s\n", f->symbolName);
    }

    if (f->type & SLC_UNIFORM) {
        if (!(s->type & SLC_UNIFORM)) {
            rslo->error("Can not assign varying to uniform %s\n", f->symbolName);
        }
    }

    this->opcodeFloat = floatOpcode;
    this->opcodeVector = vectorOpcode;
    this->pre = isPre;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CUpdateExpression
// Method				:	~CUpdateExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CUpdateExpression::~CUpdateExpression() {
    if (second != nullptr)
        delete second;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CUpdateExpression
// Method				:	getCode
// Description			:	(see CExpression)
// Return Value			:	-
// Comments				:
void CUpdateExpression::getCode(FILE *out, CVariable *dest) {
    const char *opcode = nullptr, *opcodeM = nullptr;

    lock(op, second);

    if (first->type & SLC_FLOAT) {
        opcode = opcodeFloat;
        opcodeM = opcodeMoveFloatFloat;
    }
    else if (first->type & SLC_VECTOR) {
        opcode = opcodeVector;
        opcodeM = opcodeMoveVectorVector;
    }
    else if (first->type & SLC_MATRIX) {
        rslo->error("Bad matrix operator\n");
        opcode = "";
        opcodeM = "";
    }
    else if (first->type & SLC_STRING) {
        rslo->error("Bad string operator");
        opcode = "";
        opcodeM = "";
    }
    else {
        assert(FALSE);
    }

    if (pre) {
        out_printf(out, "%s\t%s %s %s\n", opcode, first->codeName(), first->codeName(), op);

        if (dest != nullptr) {
            assert((dest->type & SLC_ARRAY) == 0);
            out_printf(out, "%s\t%s %s\n", opcodeM, dest->codeName(), first->codeName());
        }
    }
    else {
        out_printf(out, "%s\t%s %s %s\n", opcode, first->codeName(), first->codeName(), op);

        if (dest != nullptr) {
            assert((dest->type & SLC_ARRAY) == 0);
            out_printf(out, "%s\t%s %s\n", opcodeM, dest->codeName(), op);
        }
    }

    release(op);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CIfThenElse
// Method				:	CIfThenElse
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CIfThenElse::CIfThenElse(CExpression *c, CExpression *f, CExpression *s) : CExpression(SLC_NONE) {
    cond = getConversion(SLC_FLOAT, c);
    first = f;
    second = s;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CIfThenElse
// Method				:	~CIfThenElse
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CIfThenElse::~CIfThenElse() {
    delete cond;
    delete first;
    if (second != nullptr)
        delete second;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CIfThenElse
// Method				:	getCode
// Description			:	-
// Return Value			:	-
// Comments				:
void CIfThenElse::getCode(FILE *out, CVariable *dest) {
    char elseLabel[32];
    char endLabel[32];

    if (dest != nullptr) {
        rslo->error("Conditional assignment to a variable\n");
        return;
    }

    // Allocate end label
    rslo->newLabel(endLabel);
    rslo->newLabel(elseLabel);

    lock(condition, cond);

    out_printf(out, "%s\t%s ", opcodeIf, condition);
    if (second != nullptr) {
        out_printf(out, "%s\n", elseLabel);
    }
    else {
        out_printf(out, "%s\n", endLabel);
    }

    {
        CVaryingRegion region(!(cond->type & SLC_UNIFORM));

        first->getCode(out, nullptr);

        if (second != nullptr) {
            out_printf(out, "%s:\n", elseLabel);
            out_printf(out, "%s\t%s\n", opcodeElse, endLabel);

            second->getCode(out, nullptr);
        }
    }

    out_printf(out, "%s:\n", endLabel);
    out_printf(out, "%s\n", opcodeEndif);

    release(condition);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Function				:	checkGatherOutputs
// Description			:	GitHub #511. Called when the header of a gather() has been read (before its blocks, so they see the arrays as they will be): the output
//							of a "name:X", value pair cannot be a whole array (an error, as for every other use of a whole array as one value), and an element
//							of a uniform array makes the array varying, as a plain output variable does (the ctor of CGatherThenElse), with a warning; a uniform
//							plain variable gets the same warning (the ctor makes it varying)
// Return Value			:	-
// Comments				:
void checkGatherOutputs(CList<CExpression *> *pl) {
    std::vector<const CVariable *> warned; // one warning per variable and header
    for (int i = 5; i + 1 < pl->numItems; i += 2) {
        CExpression *value = pl->array[i + 1];
        if (refuseWholeArrayValue(value, "gather"))
            continue;
        CArrayExpression *element = dynamic_cast<CArrayExpression *>(value);
        if (element != nullptr) {
            if (element->array->type & SLC_UNIFORM) {
                rslo->warning("gather() makes the uniform array \"%s\" varying: its elements are written for every shading point\n", element->array->symbolName);
                element->array->type &= ~SLC_UNIFORM;
            }
            continue;
        }
        // a plain variable: the ctor of CGatherThenElse makes it varying (silently until now); only the warning is new, and only for an output
        // ("surface:Ci", "ray:length", ...), not for the variable of an optional parameter ("maxdist", ...)
        const CConstantTerminalExpression *name = dynamic_cast<CConstantTerminalExpression *>(pl->array[i]);
        const CVariable *v = value->getVariable();
        if (v != nullptr && (v->type & SLC_UNIFORM) && name != nullptr && strchr(name->constant, ':') != nullptr && std::find(warned.begin(), warned.end(), v) == warned.end()) {
            rslo->warning("gather() makes the uniform variable \"%s\" varying: it is written for every shading point\n", v->symbolName);
            warned.push_back(v);
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherThenElse
// Method				:	CGatherThenElse
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CGatherThenElse::CGatherThenElse(CList<CExpression *> *pl, CExpression *f, CExpression *s) : CExpression(0) {
    parameterList = pl;
    first = f;
    second = s;

    // Each "name:X", value pair after the fixed operands binds an
    // output written per-shading-point by the gather loop (surface:Ci,
    // ray:origin, ...). The value operand's own declaration (e.g. a
    // "color Csum = 0;" local) may have been inferred uniform, since
    // nothing else in the shader visibly assigns to it. Clear SLC_UNIFORM
    // here, at parse time and before CIRBuilder::build() snapshots the
    // variable table, so the JIT backend allocates full per-shading-point
    // storage for it instead of a single-element uniform slot. (SLC_VARYING
    // is a parse-time-only marker consumed by rsloShaderParameter in
    // rslo.y — it has no effect on an already-built CVariable, so it is
    // not set here.)
    CExpression **parameters = pl->array;
    int numParameters = pl->numItems;
    for (int i = 5; i < numParameters; i += 2) {
        CVariable *v = parameters[i + 1]->getVariable();
        if (v != nullptr) {
            v->type &= ~SLC_UNIFORM;
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherThenElse
// Method				:	~CGatherThenElse
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CGatherThenElse::~CGatherThenElse() {
    delete first;
    if (second)
        delete second;
    parameterList->destroy();
}

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherThenElse
// Method				:	getCode
// Description			:	-
// Return Value			:	-
// Comments				:
void CGatherThenElse::getCode(FILE *out, CVariable *dest) {
    char beginLabel[32];
    char elseLabel[32];
    char endLabel[32];
    CExpression **parameters;
    int numParameters;
    char str[256];
    char *cstr = str;
    int i;
    CVariable **vars;
    char **varNames;
    CGatherElements elements;

    if (dest != nullptr) {
        rslo->error("Gather assignment to a variable\n");
        return;
    }

    // Get the parameters
    parameters = parameterList->array;
    numParameters = parameterList->numItems;

    vars = new CVariable *[numParameters];
    varNames = new char *[numParameters];

    lock(category, getConversion(SLC_STRING, parameters[0]));
    lock(P, getConversion(SLC_VECTOR | SLC_VPOINT, parameters[1]));
    lock(N, getConversion(SLC_VECTOR | SLC_VECTOR, parameters[2]));
    lock(sampleCone, getConversion(SLC_FLOAT, parameters[3]));
    lock(samples, getConversion(SLC_FLOAT, parameters[4]));

    *cstr++ = 's';
    *cstr++ = 'p';
    *cstr++ = 'n';
    *cstr++ = 'f';
    *cstr++ = 'f';

    for (i = 5; i < numParameters; i += 2) {
        parameters[i] = getConversion(SLC_STRING | SLC_UNIFORM, parameters[i]);
        vars[i] = parameters[i]->getVariable();
        if (vars[i] == nullptr) {
            varNames[i] = new char[32];
            if (parameters[i]->value(varNames[i]) == FALSE) {
                rslo->error("Gather was expecting a variable in the parameter list\n");
            }
            return;
        }
        *cstr++ = 's';

        parameters[i + 1] = parameters[i + 1];
        vars[i + 1] = parameters[i + 1]->getVariable();
        if (vars[i + 1] == nullptr)
            vars[i + 1] = elements.bind(out, parameters[i + 1]); // GitHub #511: an element of an array
        if (vars[i + 1] == nullptr) {
            varNames[i + 1] = new char[32];
            if (parameters[i + 1]->value(varNames[i + 1]) == FALSE) {
                rslo->error("Gather was expecting a variable in the parameter list\n");
            }
            return;
        }
        if (parameters[i + 1]->type & SLC_FLOAT) {
            *cstr++ = 'f';
        }
        else if (parameters[i + 1]->type & SLC_VECTOR) {
            if (parameters[i + 1]->type & SLC_VVECTOR) {
                *cstr++ = 'v';
            }
            else if (parameters[i + 1]->type & SLC_VNORMAL) {
                *cstr++ = 'n';
            }
            else if (parameters[i + 1]->type & SLC_VPOINT) {
                *cstr++ = 'p';
            }
            else if (parameters[i + 1]->type & SLC_VCOLOR) {
                *cstr++ = 'c';
            }
            else {
                *cstr++ = 'v';
            }
        }
        else if (parameters[i + 1]->type & SLC_MATRIX) {
            *cstr++ = 'm';
        }
        else if (parameters[i + 1]->type & SLC_STRING) {
            *cstr++ = 's';
        }
        else {
            rslo->error("Unexpected parameter type in gather statement\n");
            return;
        }
    }
    *cstr = '\0';

    // Allocate end label
    rslo->newLabel(beginLabel);
    rslo->newLabel(endLabel);
    rslo->newLabel(elseLabel);

    out_printf(out, "%s (\"o=%s\") %s %s %s %s %s ", opcodeGatherHeader, str, category, P, N, sampleCone, samples);
    for (i = 5; i < numParameters; i++) {
        if (vars[i] == nullptr) {
            out_printf(out, "%s ", varNames[i]);
        }
        else {
            out_printf(out, "%s ", vars[i]->codeName());
        }
    }
    out_printf(out, "\n");

    out_printf(out, "%s:\n", beginLabel);
    elements.reload(out);

    if (second != nullptr || elements.any()) {
        out_printf(out, "%s %s\n", opcodeGather, elseLabel);
    }
    else {
        out_printf(out, "%s %s\n", opcodeGather, endLabel);
    }

    {
        CVaryingRegion region; // each ray's hit runs the body for its own points (language.md section 7)
        elements.store(out);
        first->getCode(out, nullptr);
    }

    if (second != nullptr || elements.any()) {
        out_printf(out, "%s:\n", elseLabel);
        out_printf(out, "%s\t%s\n", opcodeGatherElse, endLabel);

        CVaryingRegion region;
        elements.store(out);
        if (second != nullptr)
            second->getCode(out, nullptr);
    }

    out_printf(out, "%s:\n", endLabel);
    out_printf(out, "%s %s\n", opcodeGatherEnd, beginLabel);

    delete[] varNames;
    delete[] vars;
    elements.giveBack();

    release(samples);
    release(sampleCone);
    release(N);
    release(P);
    release(category);
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Class				:	CForLoop
// Method				:	CForLoop
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CForLoop::CForLoop(CExpression *s, CExpression *c, CExpression *u, CExpression *b) : CExpression(0) {
    start = s;
    refuseWholeArrayValue(c, s == nullptr ? "while" : "for"); // GitHub #499 (a `while` has no start)
    cond = getConversion(SLC_FLOAT, c);
    update = u;
    body = b;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CForLoop
// Method				:	~CForLoop
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CForLoop::~CForLoop() {
    if (start != nullptr)
        delete start;
    if (cond != nullptr)
        delete cond;
    if (update != nullptr)
        delete update;
    if (body != nullptr)
        delete body;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CForLoop
// Method				:	getCode
// Description			:	-
// Return Value			:	-
// Comments				:
void nameLoopVariables(CFunction *scope) {
    if (scope == nullptr)
        return;
    for (CVariable *v = scope->variables->first(); v != nullptr; v = scope->variables->next())
        if (!(v->type & SLC_EXTERN))
            rslo->addVariable(v);
}

void CForLoop::getCode(FILE *out, CVariable *dest) {
    (void)dest;
    nameLoopVariables(scope);
    char bodyLabel[32];
    char contLabel[32];
    char endLabel[32];

    rslo->newLabel(bodyLabel);
    rslo->newLabel(contLabel);
    rslo->newLabel(endLabel);

    if (start != nullptr) {
        start->getCode(out, nullptr);
    }

    out_printf(out, "%s\t%s %s %s\n", opcodeBeginfor, bodyLabel, contLabel, endLabel);

    out_printf(out, "%s:\n", bodyLabel);

    // a loop whose condition is not uniform runs the condition, the body and the update for the points still active; a loop with a uniform condition
    // is varying from the first statement of its body when a break or continue under a varying condition leaves it (not in its update)
    const bool varyingCondition = !(cond->type & SLC_UNIFORM);
    const bool varyingBody = varyingCondition || leavesLoopUnderVarying(body, 0, false);

    if (varyingCondition)
        ++rslo->varyingDepth; // lock() evaluates the condition; its braces open here and close in release(), so the region is counted by hand
    lock(condition, cond);
    if (varyingCondition)
        --rslo->varyingDepth;

    out_printf(out, "%s\t%s\n", opcodeFor, condition);

    release(condition);

    if (body != nullptr) {
        CVaryingRegion region(varyingBody);
        body->getCode(out, nullptr);
    }

    out_printf(out, "%s:\n", contLabel);

    if (update != nullptr) {
        CVaryingRegion region(varyingCondition);
        update->getCode(out, nullptr);
    }

    out_printf(out, "%s:\n", endLabel);

    out_printf(out, "%s\n", opcodeEndfor);
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
// Function				:	checkConstructShaderType
// Description			:	Refuse a light construct in a shader type that does not have it (spec 059, FR-001)
// Return Value			:	-
// Comments				:	Made at code generation, during the variable-collection traversal only, so that code which
//							does not reach the shader (a function that is never called) is never checked, and once per
//							construct however many times the function holding it is inlined. The error is at the
//							keyword's own file and line. The shader type that is not in the mask is named, with the
//							types that are: "illuminate" is a light shader's construct; "illuminance" belongs to
//							surface shaders and, as an extension beyond RISpec 3.2 section 12.3, to volume shaders
//							(Interior, Exterior and Atmosphere gather the light that reaches a point, spec 056).
static void checkConstructShaderType(const char *keyword, int allowed, const CSourceLocation &where, bool &reported) {
    if (!rslo->collectingVariables || reported || (allowed & rslo->shaderType))
        return;

    reported = true;
    rslo->errorAt(where, "\"%s\" is valid only in %s shaders, not in %s shader\n", keyword, shaderMaskText(allowed).c_str(), shaderTypeWithArticle(rslo->shaderType).c_str());
}

///////////////////////////////////////////////////////////////////////
// Class				:	CIlluminationLoop
// Method				:	CIlluminationLoop
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CIlluminationLoop::CIlluminationLoop(CList<CExpression *> *p, CExpression *b, const CSourceLocation &w) : CExpression(0), category(nullptr), P(nullptr), N(nullptr), angle(nullptr), body(b), where(w) {
    // Note that p is reverse

    // Figure out the number of core items
    int numCore;
    for (numCore = 1; numCore < p->numItems; ++numCore) {
        if (p->array[p->numItems - numCore - 1]->type & SLC_STRING)
            break;
    }

    // Get the parameters
    switch (numCore) {
        case 1:
            this->P = getConversion(SLC_VECTOR, p->array[p->numItems - 1 - 0]);
            break;
        case 2:
            this->category = getConversion(SLC_STRING, p->array[p->numItems - 1 - 0]);
            this->P = getConversion(SLC_VECTOR, p->array[p->numItems - 1 - 1]);
            break;
        case 3:
            this->P = getConversion(SLC_VECTOR, p->array[p->numItems - 1 - 0]);
            this->N = getConversion(SLC_VECTOR, p->array[p->numItems - 1 - 1]);
            this->angle = getConversion(SLC_FLOAT, p->array[p->numItems - 1 - 2]);
            break;
        case 4:
            this->category = getConversion(SLC_STRING, p->array[p->numItems - 1 - 0]);
            this->P = getConversion(SLC_VECTOR, p->array[p->numItems - 1 - 1]);
            this->N = getConversion(SLC_VECTOR, p->array[p->numItems - 1 - 2]);
            this->angle = getConversion(SLC_FLOAT, p->array[p->numItems - 1 - 3]);
            break;
        default:
            rslo->error("Invalid number of parameters to the illumination loop");
            break;
    }

    // We're done with the list
    delete p;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CIlluminationLoop
// Method				:	~CIlluminationLoop
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CIlluminationLoop::~CIlluminationLoop() {
    if (category != nullptr)
        delete category;
    if (P != nullptr)
        delete P;
    if (N != nullptr)
        delete N;
    if (angle != nullptr)
        delete angle;
    if (body != nullptr)
        delete body;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CIlluminationLoop
// Method				:	getCode
// Description			:	-
// Return Value			:	-
// Comments				:
void CIlluminationLoop::getCode(FILE *out, CVariable *dest) {
    (void)dest;
    nameLoopVariables(scope);
    char beginLabel[32];
    char endLabel[32];

    checkConstructShaderType("illuminance", SLC_SURFACE | SLC_VOLUME, where, contextReported);

    rslo->newLabel(beginLabel);
    rslo->newLabel(endLabel);

    lock(op1, P);
    lock(op2, N);
    lock(op3, angle);
    lock(op4, category);

    out_printf(out, "%s\t", opcodeIlluminance);

    if (op1 != nullptr) {
        out_printf(out, " %s ", op1);
    }

    if (op2 != nullptr) {
        out_printf(out, " %s ", op2);
    }

    if (op3 != nullptr) {
        out_printf(out, " %s ", op3);
    }

    //	out_printf(out," %s %s\n",beginLabel,endLabel);
    out_printf(out, " %s %s", beginLabel, endLabel);
    if (op4 != nullptr) {
        out_printf(out, " %s ", op4);
    }
    out_printf(out, "\n");

    out_printf(out, "%s:\n", beginLabel);

    if (body != nullptr) {
        ++rslo->illuminanceDepth; // spec 060, FR-021: a traced shadow() inside the body has a light to trace toward
        {
            CVaryingRegion region; // each light's pass is for the points that light reaches
            body->getCode(out, nullptr);
        }
        --rslo->illuminanceDepth;
    }

    out_printf(out, "%s:\n", endLabel);

    out_printf(out, "%s\n", opcodeEndIlluminance);

    if (op4 != nullptr)
        release(op4);
    if (op3 != nullptr)
        release(op3);
    if (op2 != nullptr)
        release(op2);
    if (op1 != nullptr)
        release(op1);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CIlluminateSolar
// Method				:	CIlluminateSolar
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CIlluminateSolar::CIlluminateSolar(const char *op1, const char *op2, CExpression *p, CExpression *n, CExpression *a, CExpression *b, const CSourceLocation &w) : CExpression(0), where(w) {
    beginOpcode = strdup(op1);
    endOpcode = strdup(op2);
    this->P = (p != nullptr ? getConversion(SLC_VECTOR, p) : nullptr);
    this->N = (n != nullptr ? getConversion(SLC_VECTOR, n) : nullptr);
    this->angle = (a != nullptr ? getConversion(SLC_FLOAT, a) : nullptr);
    this->body = b;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CIlluminateSolar
// Method				:	~CIlluminateSolar
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CIlluminateSolar::~CIlluminateSolar() {
    if (P != nullptr)
        delete P;
    if (N != nullptr)
        delete N;
    if (angle != nullptr)
        delete angle;
    if (body != nullptr)
        delete body;
}

///////////////////////////////////////////////////////////////////////
// Class				:	CIlluminateSolar
// Method				:	getCode
// Description			:	-
// Return Value			:	-
// Comments				:
void CIlluminateSolar::getCode(FILE *out, CVariable *dest) {
    (void)dest;
    char endLabel[32];

    checkConstructShaderType(strcmp(beginOpcode, opcodeSolar) == 0 ? "solar" : "illuminate", SLC_LIGHT, where, contextReported);

    // Allocate end label
    rslo->newLabel(endLabel);

    // Each operand keeps its own uniformity. The construct itself is varying,
    // and lock() would broadcast a uniform operand into a varying temporary
    // with a tag-masked "vu*" move, leaving the inactive points of that
    // temporary unwritten. With the illumination hook on, the hider is handed
    // the operand itself, so a uniform parameter must reach it unbroadcast
    // (GitHub #68); the opcodes step each operand by its own varyingStep.
    CVariable *op1Var = nullptr, *op2Var = nullptr, *op3Var = nullptr;
    auto lockOwn = [&](CExpression *e, CVariable *&reg) -> const char * {
        if (e == nullptr)
            return nullptr;
        CVariable *v = e->getVariable();
        if (v != nullptr)
            return v->codeName();
        getContainer(out, e->type, reg, e);
        return reg->codeName();
    };
    const char *op1 = lockOwn(P, op1Var);
    const char *op2 = lockOwn(N, op2Var);
    const char *op3 = lockOwn(angle, op3Var);

    out_printf(out, "%s\t", beginOpcode);

    if (op1 != nullptr) {
        out_printf(out, " %s ", op1);
    }

    if (op2 != nullptr) {
        out_printf(out, " %s ", op2);
    }

    if (op3 != nullptr) {
        out_printf(out, " %s ", op3);
    }

    out_printf(out, " %s\n", endLabel);

    if (body != nullptr) {
        CVaryingRegion region; // only the points inside the cone or the light's reach run the body
        body->getCode(out, nullptr);
    }

    out_printf(out, "%s:\n", endLabel);

    out_printf(out, "%s\n", endOpcode);

    if (op3Var != nullptr)
        rslo->releaseRegister(op3Var);
    if (op2Var != nullptr)
        rslo->releaseRegister(op2Var);
    if (op1Var != nullptr)
        rslo->releaseRegister(op1Var);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CFixedExpression
// Method				:	CFixedExpression
// Description			:	Ctor
// Return Value			:	-
// Comments				:
CFixedExpression::CFixedExpression(const char *f) : CExpression(SLC_NONE) {
    fixed = strdup(f);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CFixedExpression
// Method				:	~CFixedExpression
// Description			:	Dtor
// Return Value			:	-
// Comments				:
CFixedExpression::~CFixedExpression() {
    free(fixed);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CFixedExpression
// Method				:	getCode
// Description			:	-
// Return Value			:	-
// Comments				:
void CFixedExpression::getCode(FILE *out, CVariable *dest) {
    if (dest != nullptr) {
        rslo->error("Destination variable \"%s\" was not expected\n", dest->symbolName);
        return;
    }

    out_printf(out, fixed);
}

///////////////////////////////////////////////////////////////////////
// Class				:	CDeclarationMarker
// Method				:	CDeclarationMarker
// Description			:	Ctor
// Return Value			:	-
// Comments				:	The type is the following declarations', so a statement list's type is what it was without the marker
CDeclarationMarker::CDeclarationMarker(const char *n, CExpression *following) : CExpression(following->type), name(n), line(rslo->lineNo), next(following) {
}

CDeclarationMarker::~CDeclarationMarker() {
    delete next;
}

CVariable *CDeclarationMarker::getVariable() {
    return next->getVariable();
}

void CDeclarationMarker::getCode(FILE *out, CVariable *dest) {
    if (rslo->collectingVariables) {
        if (rslcapi::IFrontObserver *observer = rslcapi::frontObserverSlot())
            observer->onArrayDeclaration(name.c_str(), rslo->varyingDepth, line);
    }
    next->getCode(out, dest);
}

///////////////////////////////////////////////////////////////////////
// Function				:	getOperation
// Description			:	Generate code for a binary operation
// Return Value			:	The generated expression
// Comments				:
CExpression *getOperation(CExpression *first, CExpression *second, const char *opcodeFloat, const char *opcodeVector, const char *opcodeMatrix, const char *opcodeString, int typeOverwrite) {
    if ((first->type | second->type) & SLC_ARRAY) {
        delete first;
        delete second;
        rslo->error("Direct operations on arrays is not possible\n");
        return new CNullExpression;
    }

    // RSL 2.0: a whole array is not an operand (language.md section 6); at the RSL 1 level it stays its first element
    if (refuseWholeArrayOperand(first, second, operatorSpelling(opcodeFloat))) {
        delete first;
        delete second;
        return new CNullExpression;
    }

    // Do the types match
    if ((first->type & SLC_TYPE_MASK) == (second->type & SLC_TYPE_MASK)) {
        // Yesss

        if (first->type & SLC_FLOAT) {
            if (opcodeFloat == nullptr) {
                rslo->error("This operation is not defined on floats\n");
            }
            else {
                return new CBinaryExpression((typeOverwrite ? typeOverwrite : SLC_FLOAT), opcodeFloat, first, second);
            }
        }
        else if (first->type & SLC_VECTOR) {
            if (opcodeVector == nullptr) {
                rslo->error("This operation is not defined on vectors\n");
            }
            else {
                int subtype = (first->type | second->type) & SLC_SUB_TYPE_MASK;
                return new CBinaryExpression((typeOverwrite ? typeOverwrite : (SLC_VECTOR | subtype)), opcodeVector, first, second);
            }
        }
        else if (first->type & SLC_MATRIX) {
            if (opcodeMatrix == nullptr) {
                rslo->error("This operation is not defined on matrices\n");
            }
            else {
                return new CBinaryExpression((typeOverwrite ? typeOverwrite : SLC_MATRIX), opcodeMatrix, first, second);
            }
        }
        else if (first->type & SLC_STRING) {
            if (opcodeString == nullptr) {
                rslo->error("This operation is not defined on strings\n");
            }
            else {
                return new CBinaryExpression((typeOverwrite ? typeOverwrite : SLC_STRING), opcodeString, first, second);
            }
        }
        else {
            rslo->fatalbailout();
        }
    }
    else {
        // Nop, try converting to the most general type
        if ((first->type | second->type) & SLC_STRING) {
            if (opcodeString == nullptr) {
                rslo->error("This operation is not defined on strings\n");
            }
            else {
                return new CBinaryExpression((typeOverwrite ? typeOverwrite : SLC_STRING), opcodeString, getConversion(SLC_STRING, first), getConversion(SLC_STRING, second));
            }
        }
        else if ((first->type | second->type) & SLC_MATRIX) {
            if (opcodeMatrix == nullptr) {
                rslo->error("This operation is not defined on matrices\n");
            }
            else {
                return new CBinaryExpression((typeOverwrite ? typeOverwrite : SLC_MATRIX), opcodeMatrix, getConversion(SLC_MATRIX, first), getConversion(SLC_MATRIX, second));
            }
        }
        else if ((first->type | second->type) & SLC_VECTOR) {
            if (opcodeVector == nullptr) {
                rslo->error("This operation is not defined on vectors\n");
            }
            else {
                int subtype = (first->type | second->type) & SLC_SUB_TYPE_MASK;
                return new CBinaryExpression((typeOverwrite ? typeOverwrite : (SLC_VECTOR | subtype)), opcodeVector, getConversion(SLC_VECTOR, first), getConversion(SLC_VECTOR, second));
            }
        }
        else if ((first->type | second->type) & SLC_FLOAT) {
            if (opcodeFloat == nullptr) {
                rslo->error("This operation is not defined on floats\n");
            }
            else {
                return new CBinaryExpression(SLC_FLOAT, opcodeFloat, getConversion((typeOverwrite ? typeOverwrite : SLC_FLOAT), first), getConversion(SLC_FLOAT, second));
            }
        }
        else {
            rslo->fatalbailout();
        }
    }

    delete first;
    delete second;
    assert(FALSE);
    return new CNullExpression();
}

///////////////////////////////////////////////////////////////////////
// Function				:	getOperation
// Description			:	Generate a unary operation
// Return Value			:	The generated expression
// Comments				:
CExpression *getOperation(CExpression *first, const char *opcodeFloat, const char *opcodeVector, const char *opcodeMatrix, const char *opcodeString, int typeOverwrite) {
    if (first->type & SLC_ARRAY) {
        delete first;
        rslo->error("Direct operations on arrays is not possible\n");
        return new CNullExpression();
    }

    if (refuseWholeArrayOperand(first, nullptr, operatorSpelling(opcodeFloat))) {
        delete first;
        return new CNullExpression();
    }

    if (first->type & SLC_FLOAT)
        return new CUnaryExpression((typeOverwrite ? typeOverwrite : SLC_FLOAT), opcodeFloat, first);
    else if (first->type & SLC_VECTOR)
        return new CUnaryExpression((typeOverwrite ? typeOverwrite : (SLC_VECTOR | (first->type & SLC_SUB_TYPE_MASK))), opcodeVector, first);
    else if (first->type & SLC_MATRIX)
        return new CUnaryExpression((typeOverwrite ? typeOverwrite : SLC_MATRIX), opcodeMatrix, first);
    else if (first->type & SLC_STRING)
        return new CUnaryExpression((typeOverwrite ? typeOverwrite : SLC_STRING), opcodeString, first);
    else {
        assert(FALSE);
    }

    return new CNullExpression;
}

///////////////////////////////////////////////////////////////////////
// Function				:	evaluateOperand
// Description			:	The variable that holds an expression's value in the storage `type` asks for (uniform or varying): the expression's own variable, or a
//							register it was evaluated into (locked: the caller releases it when `type & SLC_LOCKED`). Spec 044 (Phase 9), for the expressions of arrays.cpp
// Return Value			:	-
// Comments				:
CVariable *evaluateOperand(FILE *out, int type, CExpression *src) {
    return getContainer(out, type, src);
}

///////////////////////////////////////////////////////////////////////
// Function				:	getConversion
// Description			:	Convert an expression to a desired type
// Return Value			:	The converted expression
// Comments				:
CExpression *getConversion(int type, CExpression *first) {

    const char *firsttype = "none";
    if (first->type & SLC_STRING)
        firsttype = "string";
    else if (first->type & SLC_FLOAT)
        firsttype = "float";
    else if (first->type & SLC_VECTOR)
        firsttype = "vector";
    else if (first->type & SLC_MATRIX)
        firsttype = "matrix";

    const char *desttype = "none";
    if (type & SLC_STRING)
        desttype = "string";
    else if (type & SLC_FLOAT)
        desttype = "float";
    else if (type & SLC_VECTOR)
        desttype = "vector";
    else if (type & SLC_MATRIX)
        desttype = "matrix";

    const char *unabletocast = "Unable to cast %s to %s\n";
    if (type & SLC_STRING) {
        if (first->type & SLC_STRING)
            return first;
        else {
            rslo->error(unabletocast, firsttype, desttype);
            delete first;
        }
    }
    else if (type & SLC_FLOAT) {
        if (first->type & SLC_FLOAT)
            return first;
        else {
            rslo->error(unabletocast, firsttype, desttype);
            delete first;
        }
    }
    else if (type & SLC_VECTOR) {
        if (first->type & SLC_VECTOR) {
            first->type |= (type & SLC_SUB_TYPE_MASK);
            return first;
        }
        else if (first->type & SLC_FLOAT)
            return new CUnaryExpression(SLC_VECTOR | (first->type & SLC_UNIFORM) | (type & SLC_SUB_TYPE_MASK), opcodeVectorFromFloat, first);
        else {
            rslo->error(unabletocast, firsttype, desttype);
            delete first;
        }
    }
    else if (type & SLC_MATRIX) {
        if (first->type & SLC_MATRIX)
            return first;
        else if (first->type & SLC_FLOAT)
            return new CUnaryExpression(SLC_MATRIX | (first->type & SLC_UNIFORM), opcodeMatrixFromFloat, first);
        else if (first->type & SLC_VECTOR)
            return new CUnaryExpression(SLC_MATRIX | (first->type & SLC_UNIFORM), opcodeMatrixFromVector, first);
        else {
            rslo->error(unabletocast, firsttype, desttype);
            delete first;
        }
    }

    return new CNullExpression();
}

///////////////////////////////////////////////////////////////////////
// Function				:	getConversion
// Description			:	Convert an expression to a desired type
// Return Value			:	The converted expression
// Comments				:
void getConversion(FILE *out, CVariable *dest, CExpression *first) {
    CVariable *cVar;

    if ((dest->type & SLC_UNIFORM) ^ (first->type & SLC_UNIFORM)) {
        getContainer(out, dest, first);
        return;
    }

    const char *firsttype = "none";
    if (first->type & SLC_STRING)
        firsttype = "string";
    else if (first->type & SLC_FLOAT)
        firsttype = "float";
    else if (first->type & SLC_VECTOR)
        firsttype = "vector";
    else if (first->type & SLC_MATRIX)
        firsttype = "matrix";

    const char *desttype = "none";
    if (dest->type & SLC_STRING)
        desttype = "string";
    else if (dest->type & SLC_FLOAT)
        desttype = "float";
    else if (dest->type & SLC_VECTOR)
        desttype = "vector";
    else if (dest->type & SLC_MATRIX)
        desttype = "matrix";

    const char *unabletocast = "Unable to cast %s to %s\n";

    cVar = first->getVariable();

    if (cVar == nullptr) {
        if ((first->type & dest->type & SLC_TYPE_MASK & (~SLC_NONE)) == 0) {
            // We need one more intermediate variable
            CVariable *tVar = rslo->lockRegister(first->type);

            first->getCode(out, tVar);

            if (dest->type & SLC_STRING) {
                rslo->error(unabletocast, firsttype, desttype);
            }
            else if (dest->type & SLC_FLOAT) {
                rslo->error(unabletocast, firsttype, desttype);
            }
            else if (dest->type & SLC_VECTOR) {
                if (first->type & SLC_FLOAT) {
                    out_printf(out, "%s\t%s %s\n", opcodeVectorFromFloat, dest->codeName(), tVar->codeName());
                }
                else {
                    rslo->error(unabletocast, firsttype, desttype);
                }
            }
            else if (dest->type & SLC_MATRIX) {
                if (first->type & SLC_FLOAT) {
                    out_printf(out, "%s\t%s %s\n", opcodeMatrixFromFloat, dest->codeName(), tVar->codeName());
                }
                else if (first->type & SLC_VECTOR) {
                    out_printf(out, "%s\t%s %s\n", opcodeMatrixFromVector, dest->codeName(), tVar->codeName());
                }
                else {
                    rslo->error(unabletocast, firsttype, desttype);
                }
            }

            rslo->releaseRegister(tVar);
        }
        else {
            // Types agree, no intermediate conversion is necessary
            first->getCode(out, dest);
        }
    }
    else {
        if (dest->type & SLC_STRING) {
            if (first->type & SLC_STRING) {
                out_printf(out, "%s\t%s %s\n", opcodeMoveStringString, dest->codeName(), cVar->codeName());
            }
            else {
                rslo->error(unabletocast, firsttype, desttype);
            }
        }
        else if (dest->type & SLC_FLOAT) {
            if (first->type & SLC_FLOAT) {
                out_printf(out, "%s\t%s %s\n", opcodeMoveFloatFloat, dest->codeName(), cVar->codeName());
            }
            else {
                rslo->error(unabletocast, firsttype, desttype);
            }
        }
        else if (dest->type & SLC_VECTOR) {
            if (first->type & SLC_VECTOR) {
                out_printf(out, "%s\t%s %s\n", opcodeMoveVectorVector, dest->codeName(), cVar->codeName());
            }
            else if (first->type & SLC_FLOAT) {
                out_printf(out, "%s\t%s %s\n", opcodeVectorFromFloat, dest->codeName(), cVar->codeName());
            }
            else {
                rslo->error(unabletocast, firsttype, desttype);
            }
        }
        else if (dest->type & SLC_MATRIX) {
            if (first->type & SLC_MATRIX) {
                out_printf(out, "%s\t%s %s\n", opcodeMoveMatrixMatrix, dest->codeName(), cVar->codeName());
            }
            else if (first->type & SLC_FLOAT) {
                out_printf(out, "%s\t%s %s\n", opcodeMatrixFromFloat, dest->codeName(), cVar->codeName());
            }
            else if (first->type & SLC_VECTOR) {
                out_printf(out, "%s\t%s %s\n", opcodeMatrixFromVector, dest->codeName(), cVar->codeName());
            }
            else {
                rslo->error(unabletocast, firsttype, desttype);
            }
        }
    }
}

///////////////////////////////////////////////////////////////////////
// Function				:	getConversion
// Description			:	Generates a coordinate system conversion code
// Return Value			:	The generated expression
// Comments				:
CExpression *getConversion(int type, const char *system, CExpression *first) {
    if (type & SLC_VECTOR) {
        if (type & SLC_VNORMAL) {
            CSysConversionExpression *e = new CSysConversionExpression(type, opcodeVectorFrom, system, getConversion(SLC_VECTOR | (type & SLC_SUB_TYPE_MASK) | (first->type & SLC_UNIFORM), first));
            e->normalFrom = true;
            return e;
        }
        else if (type & SLC_VVECTOR)
            return new CSysConversionExpression(type, opcodeVectorFrom, system, getConversion(SLC_VECTOR | (type & SLC_SUB_TYPE_MASK) | (first->type & SLC_UNIFORM), first));
        else if (type & SLC_VPOINT)
            return new CSysConversionExpression(type, opcodePointFrom, system, getConversion(SLC_VECTOR | (type & SLC_SUB_TYPE_MASK) | (first->type & SLC_UNIFORM), first));
        else if (type & SLC_VCOLOR)
            return new CSysConversionExpression(type, opcodeColorFrom, system, getConversion(SLC_VECTOR | (type & SLC_SUB_TYPE_MASK) | (first->type & SLC_UNIFORM), first));
        else {
            delete first;
            rslo->error("Invalid type for system conversion\n");
        }
    }
    else if (type & SLC_MATRIX) {
        return new CSysConversionExpression(type, opcodeMatrixFrom, system, getConversion(SLC_MATRIX | (first->type & SLC_UNIFORM), first));
    }
    else {
        delete first;
        rslo->error("Invalid type for system conversion\n");
    }

    return new CNullExpression();
}

///////////////////////////////////////////////////////////////////////
// Function				:	getAssignment
// Description			:	Generates an assignment code
// Return Value			:	The generated expression
// Comments				:
CExpression *getAssignment(CList<CVariable *> *variables, CExpression *expression) {
    CVariable *cVar;
    CExpression *cExpression = expression;
    CExpression *arrayInitCode = nullptr;
    char tmp[256];

    for (cVar = variables->pop(); cVar != nullptr; cVar = variables->pop()) {

        if (cVar->type & SLC_ARRAY) {
            // `float b[2] = a;` copies every element, as `b = a` does (GitHub #405). The right side is taken by the copy, so it is made again for each variable
            if (isWholeArray(expression)) {
                CExpression *copy = makeArrayAssignment(cVar, new CTerminalExpression(expression->getVariable()), false);
                if (copy != nullptr) {
                    arrayInitCode = arrayInitCode == nullptr ? copy : new CTwoExpressions(arrayInitCode, copy);
                    continue;
                }
            }
            rslo->error("Can not assign to whole array %s\n", cVar->symbolName);
            continue;
        }

        if (refuseArrayScalarAssignment(cVar, expression)) // `float x = a;` of a whole array (GitHub #405)
            continue;

        if (cVar->type & SLC_UNIFORM)
            if (!(expression->type & SLC_UNIFORM)) {
                rslo->error("Can not assign to uniform variable %s\n", cVar->symbolName);
                continue;
            }

        if ((cVar->type & SLC_PARAMETER) && (expression->value(tmp))) {
            CParameter *cPar = (CParameter *)cVar;

            if ((cVar->type & expression->type & SLC_TYPE_MASK) ||
                ((cVar->type & SLC_VECTOR) && (expression->type & SLC_FLOAT)) ||
                ((cVar->type & SLC_MATRIX) && (expression->type & SLC_FLOAT)) ||
                ((cVar->type & SLC_MATRIX) && (expression->type & SLC_VECTOR))) {

                cPar->defaultValue = strdup(tmp);

                if (cVar->type & SLC_STRING)
                    continue;
                if (tmp[0] != '"')
                    continue;
            }
            else {
                rslo->error("Parameter initializer for \"%s\" is incompatible\n", cVar->symbolName);
            }
        }

        cExpression = new CAssignmentExpression(cVar, cExpression);
    }

    if (cExpression == expression) {
        delete expression;
        return arrayInitCode != nullptr ? arrayInitCode : new CNullExpression;
    }

    return arrayInitCode != nullptr ? new CTwoExpressions(arrayInitCode, cExpression) : cExpression;
}

///////////////////////////////////////////////////////////////////////
// Function				:	getAssignment
// Description			:	Generates an assignment code
// Return Value			:	The generated expression
// Comments				:
CExpression *getAssignment(CList<CVariable *> *variables, CList<CExpression *> *expressions) {
    CVariable *cVar;
    CExpression *pExpression = nullptr;
    int i, hasNamedSpace, hasComplexRef;
    char tmp[128], *tmp2;

#define NEWARRAYPARSE
#ifdef NEWARRAYPARSE

    while ((cVar = variables->pop()) != nullptr) {
        hasNamedSpace = FALSE;
        hasComplexRef = FALSE;

        if (cVar->type & SLC_PARAMETER) {
            CParameter *cPar = (CParameter *)cVar;

            // Do we have the right number of arguments
            if (expressions->numItems == cPar->numItems) {

                for (i = 0; i < expressions->numItems; i++) {

                    if (!((cVar->type & (*expressions)[i]->type & SLC_TYPE_MASK) ||
                          ((cVar->type & SLC_VECTOR) && ((*expressions)[i]->type & SLC_FLOAT)) ||
                          ((cVar->type & SLC_MATRIX) && ((*expressions)[i]->type & SLC_FLOAT)) ||
                          ((cVar->type & SLC_MATRIX) && ((*expressions)[i]->type & SLC_VECTOR)))) {
                        rslo->error("Parameter initializer for \"%s\" is incompatible\n", cVar->symbolName);
                        break;
                    }
                }

                tmp2 = (char *)malloc(expressions->numItems * 128);
                snprintf(tmp2, expressions->numItems * 128, "[ ");
                for (i = expressions->numItems - 1; i >= 0; i--) {
                    if ((*expressions)[i]->value(tmp)) {
                        strcat(tmp2, tmp);
                        strcat(tmp2, " ");
                        // Don't emit defaults for items with space specifier
                        if ((tmp[0] == '"') && !(cVar->type & SLC_STRING)) {
                            hasNamedSpace = TRUE;
                            break;
                        }
                    }
                    else {
                        hasComplexRef = TRUE;
                        break;
                    }
                }
                strcat(tmp2, " ]");

                if (!hasNamedSpace && !hasComplexRef) {
                    cPar->defaultValue = strdup(tmp2);
                }
                free(tmp2);
            }
            else { // item count mismatch
                rslo->error("Parameter initializer for \"%s\" has wrong number of items\n", cVar->symbolName);
            }
        }

        CExpression *cExpression = new CArrayMove(cVar, expressions);

        if (pExpression == nullptr)
            pExpression = cExpression;
        else
            pExpression = new CTwoExpressions(cExpression, pExpression);
    }

    if (pExpression == nullptr) {
        delete expressions;
        return new CNullExpression;
    }

    return pExpression;

#else
    while ((cVar = variables->pop()) != nullptr) {

        CExpression *cExpression = new CArrayMove(cVar, expressions);

        if (pExpression == nullptr)
            pExpression = cExpression;
        else
            pExpression = new CTwoExpressions(cExpression, pExpression);
    }

    return pExpression;
#endif
}
