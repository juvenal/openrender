/**
 * Project: openRender
 *
 * File: scriptOpcodes.h
 *
 * Description:
 *   This file defines the interface for scriptOpcodes.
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
//  File				:	scriptOpcodes.h
//  Classes				:	-
//  Description			:	Script opcodes
//
//
//
//
//
////////////////////////////////////////////////////////////////////////

#define NULL_EXPR

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
//
//
//
//
//
//
//	CONDITIONAL EXECUTION
//
//
//	!!!	This part is quite complicated !!!
//
//
//
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//	if <boolean> <endIf>
#define IF2EXPR_PRE                                       \
    float *op;                                            \
    operand(0, op, float *);                              \
    for (int i = 0; i < numVertices; ++i, ++op, ++tags) { \
        if (*tags) {                                      \
            (*tags)++;                                    \
        }                                                 \
        else {                                            \
            if ((int)(*op)) {                             \
                *tags = 0;                                \
            }                                             \
            else {                                        \
                *tags = 1;                                \
                --numActive;                              \
                ++numPassive;                             \
            }                                             \
        }                                                 \
    }

#define IF2EXPR_POST      \
    if (numActive == 0) { \
        jmp(argument(1)); \
    }

DEFOPCODE(If2, "if", 2, IF2EXPR_PRE, NULL_EXPR, NULL_EXPR, IF2EXPR_POST, 0)

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//	elseif

#define ELSEIFEXPR_PRE                              \
    for (int i = 0; i < numVertices; ++i, ++tags) { \
        if (*tags <= 1) {                           \
            if (*tags == 1) {                       \
                *tags = 0;                          \
                ++numActive;                        \
                --numPassive;                       \
            }                                       \
            else {                                  \
                *tags = 1;                          \
                --numActive;                        \
                ++numPassive;                       \
            }                                       \
        }                                           \
    }

#define ELSEIFEXPR_POST   \
    if (numActive == 0) { \
        jmp(argument(0)); \
    }

DEFOPCODE(Else, "else", 1, ELSEIFEXPR_PRE, NULL_EXPR, NULL_EXPR, ELSEIFEXPR_POST, 0)

#undef ELSEIFEXPR_PRE
#undef ELSEIFEXPR_POST

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//	endif

///////////////	Single
#define ENDIFEXPR_PRE                               \
    for (int i = 0; i < numVertices; ++i, ++tags) { \
        if (*tags) {                                \
            (*tags)--;                              \
                                                    \
            if (*tags == 0) {                       \
                ++numActive;                        \
                --numPassive;                       \
            }                                       \
        }                                           \
    }

#define ENDIFEXPR_POST

DEFOPCODE(Endif, "endif", 0, ENDIFEXPR_PRE, NULL_EXPR, NULL_EXPR, ENDIFEXPR_POST, 0)

#undef ENDIFEXPR_PRE
#undef ENDIFEXPR_POST

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//	forbegin <body> <continue> <end>
// GitHub #437, #438: only the interpreter proper (execute.cpp) defines OR_CONT_HOOK. A loop whose body holds a `continue` or a `break` is armed
// there: it gets a record of what each lane keeps through the loop (forBase) and a hook at its continue label, where the lanes are normalised from
// that record. A loop with neither, and every loop of the init code, is exactly what it was.
#undef FORBEGIN3_ARM
#undef CONT_NOTE_LEFT
#ifdef OR_CONT_HOOK
#define FORBEGIN3_ARM                                                                                    \
    {                                                                                                    \
        bool hasExit = false;                                                                            \
        for (const TCode *c = payload->codeArea + bodyIndex; c < payload->codeArea + continueIndex; ++c) \
            if (c->opcode == OPCODE_Continue1 || c->opcode == OPCODE_Break1) {                           \
                hasExit = true;                                                                          \
                break;                                                                                   \
            }                                                                                            \
        if (hasExit) {                                                                                   \
            int *base = (int *)ralloc(numVertices * sizeof(int), threadMemory);                          \
            for (int i = 0; i < numVertices; ++i)                                                        \
                base[i] = tagStart[i] != 0 ? tagStart[i] : -1;                                           \
            lastConditional->forBase = base;                                                             \
            lastConditional->forHook = payload->codeArea + continueIndex;                                \
            contHook = lastConditional->forHook;                                                         \
        }                                                                                                \
    }
// a lane that stops running in this loop (break, a failed condition) keeps the tag 0 + the execution count
#define CONT_NOTE_LEFT(i)         \
    if (lastConditional->forBase) \
    lastConditional->forBase[i] = 0
#else
#define FORBEGIN3_ARM
#define CONT_NOTE_LEFT(i)
#endif

#define FORBEGIN3EXPR_PRE                         \
    const int bodyIndex = argument(0);            \
    const int continueIndex = argument(1);        \
    const int endIndex = argument(2);             \
    beginConditional();                           \
    lastConditional->forStart = bodyIndex;        \
    lastConditional->forContinue = continueIndex; \
    lastConditional->forEnd = endIndex;           \
    lastConditional->forExecCount = 0;            \
    FORBEGIN3_ARM

DEFOPCODE(Forbegin3, "forbegin", 3, FORBEGIN3EXPR_PRE, NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//	for <cond>
#define FOR3EXPR_PRE                                      \
    float *op;                                            \
    operand(0, op, float *);                              \
    lastConditional->forExecCount++;                      \
    for (int i = numVertices; i > 0; --i, ++op, ++tags) { \
        if (*tags) {                                      \
            (*tags)++;                                    \
        }                                                 \
        else {                                            \
            if ((int)(*op)) {                             \
            }                                             \
            else {                                        \
                *tags = lastConditional->forExecCount;    \
                CONT_NOTE_LEFT(numVertices - i);          \
                --numActive;                              \
                ++numPassive;                             \
            }                                             \
        }                                                 \
    }

#define FOR3EXPR_POST                 \
    if (numActive == 0) {             \
        jmp(lastConditional->forEnd); \
    }

DEFOPCODE(For3, "for", 1, FOR3EXPR_PRE, NULL_EXPR, NULL_EXPR, FOR3EXPR_POST, 0)

#undef FOR3EXPR_PRE
#undef FOR3EXPR_POST

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//	forend
#undef FOREND3_ARMED
#undef FOREND3_DISARM
#ifdef OR_CONT_HOOK
#define FOREND3_ARMED const bool contArmed = lastConditional->forBase != NULL;
#define FOREND3_DISARM \
    if (contArmed)     \
        contHook = lastConditional != NULL ? lastConditional->forHook : NULL;
#else
#define FOREND3_ARMED
#define FOREND3_DISARM
#endif

#define FOREND3EXPR_PRE                                                                \
    FOREND3_ARMED                                                                      \
    if (numActive > 0)                                                                 \
        jmp(lastConditional->forStart);                                                \
    log_debug("[RSLO-forend] ec={} n={}", lastConditional->forExecCount, numVertices); \
    numActive = 0;                                                                     \
    numPassive = numVertices;                                                          \
    for (int i = numVertices; i > 0; --i, ++tags) {                                    \
        if (*tags) {                                                                   \
            *tags -= lastConditional->forExecCount;                                    \
            if (*tags <= 0) {                                                          \
                *tags = 0;                                                             \
                ++numActive;                                                           \
                --numPassive;                                                          \
            }                                                                          \
        }                                                                              \
    }                                                                                  \
    endConditional();                                                                  \
    FOREND3_DISARM
DEFOPCODE(Forend3, "forend", 0, FOREND3EXPR_PRE, NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

#undef FOREND3EXPR_PRE

#undef LEVELS_PRE
#undef LEVELS_POST
#ifdef OR_CONT_HOOK
// GitHub #433: `break N` and `continue N` with N > 1 (the operand is the count). The N innermost conditionals must be armed loops: op_for_levels marks
// the lanes and the records of the loops they leave and answers where the code goes (rslOps.h); POST pops the inner loops and jumps.
#define LEVELS_PRE(isContinue)                                                                                               \
    {                                                                                                                        \
        int **lvBases = (int **)ralloc(levelCount * 2 * sizeof(int *), threadMemory);                                        \
        const int **lvEcs = (const int **)(lvBases + levelCount);                                                            \
        CConditional *lvC = lastConditional;                                                                                 \
        for (int k = 0; k < levelCount; ++k, lvC = lvC->prev) {                                                              \
            if (lvC == NULL || lvC->forBase == NULL)                                                                         \
                scripterror("break or continue count reaches past a construct that is not a for or while loop");             \
            lvBases[k] = lvC->forBase;                                                                                       \
            lvEcs[k] = &lvC->forExecCount;                                                                                   \
        }                                                                                                                    \
        levelTarget = op_for_levels(isContinue, levelCount, lvBases, lvEcs, tagStart, numVertices, &numActive, &numPassive); \
    }

#define LEVELS_POST                                   \
    for (int k = 1; k < (levelTarget + 1) / 2; ++k) { \
        endConditional();                             \
    }                                                 \
    contHook = lastConditional->forHook;              \
    if (levelTarget & 1) {                            \
        jmp(lastConditional->forContinue);            \
    }                                                 \
    else {                                            \
        jmp(lastConditional->forEnd);                 \
    }
#endif

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//	break
// GitHub #438: in an armed loop (FORBEGIN3_ARM) a lane that breaks gets the tag of a lane that continued, which the enclosing endifs cannot bring
// back to 0 (the old tag, the execution count, was cleared by the endifs of an `if` in the first iterations: a break in iteration 1 woke the lane),
// and the loop's record says it has left. When no lane is left waiting at an enclosing `if` to run the rest of the body the code leaves the loop at
// once: at the continue label when a lane has taken a continue (it runs the next iteration), at the loop's end otherwise, with every lane's tag set
// as the loop's failed condition leaves it. Any other conditional (an illuminance, a loop of the init code) keeps the old tag.
#ifdef OR_CONT_HOOK
#define BREAK1EXPR_PRE                                  \
    int levelTarget = 0;                                \
    const float *levelOperand;                          \
    operand(0, levelOperand, const float *);            \
    const int levelCount = (int)*levelOperand;          \
    if (levelCount > 1) {                               \
        LEVELS_PRE(0)                                   \
    }                                                   \
    else if (lastConditional->forBase) {                \
        for (int i = 0; i < numVertices; ++i) {         \
            if (tagStart[i] == 0) {                     \
                tagStart[i] = 1 << 24;                  \
                lastConditional->forBase[i] = 0;        \
                ++numPassive;                           \
                --numActive;                            \
            }                                           \
        }                                               \
    }                                                   \
    else {                                              \
        for (int i = 0; i < numVertices; ++i, ++tags) { \
            if (*tags == 0) {                           \
                *tags = lastConditional->forExecCount;  \
                ++numPassive;                           \
                --numActive;                            \
            }                                           \
        }                                               \
    }

#define BREAK1EXPR_POST                                                                        \
    if (levelTarget != 0) {                                                                    \
        LEVELS_POST                                                                            \
    }                                                                                          \
    else if (levelCount > 1) {                                                                 \
    }                                                                                          \
    else if (lastConditional->forBase) {                                                       \
        bool waiting = false, continued = false;                                               \
        for (int i = 0; i < numVertices && !waiting; ++i) {                                    \
            if (lastConditional->forBase[i] < 0) {                                             \
                if (tagStart[i] < (1 << 23))                                                   \
                    waiting = true;                                                            \
                else                                                                           \
                    continued = true;                                                          \
            }                                                                                  \
        }                                                                                      \
        if (!waiting) {                                                                        \
            if (continued) {                                                                   \
                jmp(lastConditional->forContinue);                                             \
            }                                                                                  \
            else {                                                                             \
                for (int i = 0; i < numVertices; ++i)                                          \
                    tagStart[i] = lastConditional->forBase[i] + lastConditional->forExecCount; \
                numActive = 0;                                                                 \
                numPassive = numVertices;                                                      \
                jmp(lastConditional->forEnd);                                                  \
            }                                                                                  \
        }                                                                                      \
    }
#else
#define BREAK1EXPR_PRE                              \
    for (int i = 0; i < numVertices; ++i, ++tags) { \
        if (*tags == 0) {                           \
            *tags = lastConditional->forExecCount;  \
            ++numPassive;                           \
            --numActive;                            \
        }                                           \
    }

#define BREAK1EXPR_POST
#endif

// FIXME: this optmization 'breaks' varying breaks! because they need to exit the conditional
// in which they are defined.  No easy fix
//							if (numActive == 0) {
//								jmp(lastConditional->forEnd);
//							}

DEFOPCODE(Break1, "break", 1, BREAK1EXPR_PRE, NULL_EXPR, NULL_EXPR, BREAK1EXPR_POST, 0)

#undef BREAK1EXPR_PRE
#undef BREAK1EXPR_POST

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//	continue
//  FIXME: check this, I don't think it works inside a varying conditional

// GitHub #437: in an armed loop (OR_CONT_HOOK, FORBEGIN3_ARM) the lanes that are running switch off with a tag far above any count an `if` or a
// loop adds, which the enclosing endifs cannot bring back to 0, and the hook at the continue label sets every lane's tag from the loop's record.
// When every lane that runs in the loop has taken a continue (none is waiting at an enclosing `if` to run the rest of the body) everything up to
// the label is dead for every lane, uniform statements included, and the code goes to the label at once. Any other conditional (an
// illuminance, a loop of the init code) keeps the old jump.
#ifdef OR_CONT_HOOK
#define CONTINUE1EXPR_PRE                       \
    int levelTarget = 0;                        \
    const float *levelOperand;                  \
    operand(0, levelOperand, const float *);    \
    const int levelCount = (int)*levelOperand;  \
    if (levelCount > 1) {                       \
        LEVELS_PRE(1)                           \
    }                                           \
    else if (lastConditional->forBase) {        \
        for (int i = 0; i < numVertices; ++i) { \
            if (tagStart[i] == 0) {             \
                tagStart[i] = 1 << 24;          \
                --numActive;                    \
                ++numPassive;                   \
            }                                   \
        }                                       \
    }

#define CONTINUE1EXPR_POST                                                        \
    if (levelTarget != 0) {                                                       \
        LEVELS_POST                                                               \
    }                                                                             \
    else if (levelCount > 1) {                                                    \
    }                                                                             \
    else if (lastConditional->forBase) {                                          \
        bool waiting = false;                                                     \
        for (int i = 0; i < numVertices && !waiting; ++i)                         \
            waiting = lastConditional->forBase[i] < 0 && tagStart[i] < (1 << 23); \
        if (!waiting) {                                                           \
            jmp(lastConditional->forContinue);                                    \
        }                                                                         \
    }                                                                             \
    else if (numPassive != 0) {                                                   \
        jmp(lastConditional->forContinue);                                        \
    }
#else
#define CONTINUE1EXPR_PRE NULL_EXPR
#define CONTINUE1EXPR_POST                 \
    if (numPassive != 0) {                 \
        jmp(lastConditional->forContinue); \
    }
#endif

DEFOPCODE(Continue1, "continue", 1, CONTINUE1EXPR_PRE, NULL_EXPR, NULL_EXPR, CONTINUE1EXPR_POST, 0)

#undef CONTINUE1EXPR_PRE
#undef CONTINUE1EXPR_POST

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
//
//
//
//
//
//
//	BOOLEAN OPERATIONS
//
//
//
//
//
//
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define OPERANDS3EXPR_PRE(_rt, _op1t, _op2t) \
    _rt res;                                 \
    _op1t op1;                               \
    _op2t op2;                               \
    operand(0, res, _rt);                    \
    operand(1, op1, _op1t);                  \
    operand(2, op2, _op2t);

#define OPERANDS3EXPR_UPDATE(__rs, __op1s, __op2s) \
    res += __rs;                                   \
    op1 += __op1s;                                 \
    op2 += __op2s;

#define OPERANDS2EXPR_PRE(_rt, _opt) \
    _rt res;                         \
    _opt op;                         \
    operand(0, res, _rt);            \
    operand(1, op, _opt);

#define OPERANDS2EXPR_UPDATE(__rs, __ops) \
    res += __rs;                          \
    op += __ops;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// fcmp

#define FCMPEXPR                 \
    if (op1[0] OPERATION op2[0]) \
        res[0] = 1.0f;           \
    else                         \
        res[0] = 0;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// vcmp
#define VCMPEXPR                     \
    if ((op1[0] OPERATION op2[0]) && \
        (op1[1] OPERATION op2[1]) && \
        (op1[2] OPERATION op2[2]))   \
        res[0] = 1.0f;               \
    else                             \
        res[0] = 0;

#define VNCMPEXPR                    \
    if ((op1[0] OPERATION op2[0]) || \
        (op1[1] OPERATION op2[1]) || \
        (op1[2] OPERATION op2[2]))   \
        res[0] = 1.0f;               \
    else                             \
        res[0] = 0;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// mcmp
#define MCMPEXPR                                \
    *res = 1.0f;                                \
    for (int index = 0; index < 16; ++index)    \
        if (!(op1[index] OPERATION op2[index])) \
            *res = 0;

#define MNCMPEXPR                               \
    *res = 0;                                   \
    for (int index = 0; index < 16; ++index)    \
        if (!(op1[index] OPERATION op2[index])) \
            *res = 1.0f;

#define SEQLEXPR                     \
    if (strcmp(op1[0], op2[0]) == 0) \
        res[0] = 1.0f;               \
    else                             \
        res[0] = 0;

#define SNEQLEXPR                    \
    if (strcmp(op1[0], op2[0]) != 0) \
        res[0] = 1.0f;               \
    else                             \
        res[0] = 0;

#define OPERATION ==
DEFOPCODE(Feql2, "feql", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), FCMPEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
DEFOPCODE(Veql2, "veql", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), VCMPEXPR, OPERANDS3EXPR_UPDATE(1, 3, 3), NULL_EXPR, 0)
DEFOPCODE(Meql2, "meql", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MCMPEXPR, OPERANDS3EXPR_UPDATE(1, 16, 16), NULL_EXPR, 0)
DEFOPCODE(Seql2, "seql", 3, OPERANDS3EXPR_PRE(float *, const char **, const char **), SEQLEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION !=
DEFOPCODE(Fneql2, "fneql", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), FCMPEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
DEFOPCODE(Vneql2, "vneql", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), VNCMPEXPR, OPERANDS3EXPR_UPDATE(1, 3, 3), NULL_EXPR, 0)
DEFOPCODE(Mneql2, "mneql", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MNCMPEXPR, OPERANDS3EXPR_UPDATE(1, 16, 16), NULL_EXPR, 0)
DEFOPCODE(Sneql2, "sneql", 3, OPERANDS3EXPR_PRE(float *, const char **, const char **), SNEQLEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION >
DEFOPCODE(Fgt2, "fgt", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), FCMPEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
DEFOPCODE(Vgt2, "vgt", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), VCMPEXPR, OPERANDS3EXPR_UPDATE(1, 3, 3), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION <
DEFOPCODE(Flt2, "flt", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), FCMPEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
DEFOPCODE(Vlt2, "vlt", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), VCMPEXPR, OPERANDS3EXPR_UPDATE(1, 3, 3), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION >=
DEFOPCODE(Fgte2, "fegt", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), FCMPEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
DEFOPCODE(Vgte2, "vegt", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), VCMPEXPR, OPERANDS3EXPR_UPDATE(1, 3, 3), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION <=
DEFOPCODE(Flte2, "felt", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), FCMPEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
DEFOPCODE(Vlte2, "velt", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), VCMPEXPR, OPERANDS3EXPR_UPDATE(1, 3, 3), NULL_EXPR, 0)
#undef OPERATION

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
//
//
//
//
//
//
//	LOGIC OPERATIONS
//
//
//
//
//
//
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// logic
#define LOGICEXPR *res = (float)((int)(*op1)OPERATION(int)(*op2));

#define OPERATION &
DEFOPCODE(And0, "and", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), LOGICEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION |
DEFOPCODE(Or0, "or", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), LOGICEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION ^
DEFOPCODE(Xor0, "xor", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), LOGICEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
#undef OPERATION

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// nxor
#define NXOREXPR *res = (float)~((int)(*op1) ^ (int)(*op2));

DEFOPCODE(Nxor, "nxor", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), NXOREXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// not
#define NOTEXPR *res = (float)~((int)(*op));

DEFOPCODE(Not, "not", 2, OPERANDS2EXPR_PRE(float *, const float *), NOTEXPR, OPERANDS2EXPR_UPDATE(1, 1), NULL_EXPR, 0)

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
//
//
//
//
//
//
//	ARITMETIC OPERATIONS
//
//
//
//
//
//
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FARITMETICEXPR *res = *op1 OPERATION * op2;

#define VARITMETICEXPR                \
    res[0] = op1[0] OPERATION op2[0]; \
    res[1] = op1[1] OPERATION op2[1]; \
    res[2] = op1[2] OPERATION op2[2];

#define MARITMETICEXPR                   \
    res[0] = op1[0] OPERATION op2[0];    \
    res[1] = op1[1] OPERATION op2[1];    \
    res[2] = op1[2] OPERATION op2[2];    \
    res[3] = op1[3] OPERATION op2[3];    \
    res[4] = op1[4] OPERATION op2[4];    \
    res[5] = op1[5] OPERATION op2[5];    \
    res[6] = op1[6] OPERATION op2[6];    \
    res[7] = op1[7] OPERATION op2[7];    \
    res[8] = op1[8] OPERATION op2[8];    \
    res[9] = op1[9] OPERATION op2[9];    \
    res[10] = op1[10] OPERATION op2[10]; \
    res[11] = op1[11] OPERATION op2[11]; \
    res[12] = op1[12] OPERATION op2[12]; \
    res[13] = op1[13] OPERATION op2[13]; \
    res[14] = op1[14] OPERATION op2[14]; \
    res[15] = op1[15] OPERATION op2[15];

#define OPERATION +
DEFOPCODE(Fadd, "addff", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), FARITMETICEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
#undef OPERATION
#define OPERATION -
DEFOPCODE(Fsub, "subff", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), FARITMETICEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
#undef OPERATION
#define OPERATION *
DEFOPCODE(Fmul, "mulff", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), FARITMETICEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
#undef OPERATION
#define OPERATION /
DEFOPCODE(Fdiv, "divff", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), FARITMETICEXPR, OPERANDS3EXPR_UPDATE(1, 1, 1), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION +
DEFOPCODE(Vadd, "addvv", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), VARITMETICEXPR, OPERANDS3EXPR_UPDATE(3, 3, 3), NULL_EXPR, 0)
#undef OPERATION
#define OPERATION -
DEFOPCODE(Vsub, "subvv", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), VARITMETICEXPR, OPERANDS3EXPR_UPDATE(3, 3, 3), NULL_EXPR, 0)
#undef OPERATION
#define OPERATION *
DEFOPCODE(Vmul, "mulvv", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), VARITMETICEXPR, OPERANDS3EXPR_UPDATE(3, 3, 3), NULL_EXPR, 0)
#undef OPERATION
#define OPERATION /
DEFOPCODE(Vdiv, "divvv", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), VARITMETICEXPR, OPERANDS3EXPR_UPDATE(3, 3, 3), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION +
DEFOPCODE(Madd, "addmm", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MARITMETICEXPR, OPERANDS3EXPR_UPDATE(16, 16, 16), NULL_EXPR, 0)
#undef OPERATION
#define OPERATION -
DEFOPCODE(Msub, "submm", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MARITMETICEXPR, OPERANDS3EXPR_UPDATE(16, 16, 16), NULL_EXPR, 0)
#undef OPERATION

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// mulmm
#define MULMMEXPR              \
    {                          \
        matrix mtmp;           \
        mulmm(mtmp, op1, op2); \
        movmm(res, mtmp);      \
    }

DEFOPCODE(Mmul, "mulmm", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MULMMEXPR, OPERANDS3EXPR_UPDATE(16, 16, 16), NULL_EXPR, 0)

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// divmm
#define DIVMMEXPR             \
    {                         \
        matrix inv;           \
        invertm(inv, op2);    \
        mulmm(res, op1, inv); \
    }

DEFOPCODE(Mdiv, "divmm", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), DIVMMEXPR, OPERANDS3EXPR_UPDATE(16, 16, 16), NULL_EXPR, 0)

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// mulmp
#define MULMPEXPR mulmp(res, op1, op2);
#define MULPMEXPR mulpm(res, op1, op2);

DEFOPCODE(Mmulp, "mulmp", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MULMVEXPR, OPERANDS3EXPR_UPDATE(3, 16, 3), NULL_EXPR, 0)
DEFOPCODE(Pmulm, "mulpm", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MULVMEXPR, OPERANDS3EXPR_UPDATE(3, 3, 16), NULL_EXPR, 0)

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// mulmv
#define MULMVEXPR mulmv(res, op1, op2);
#define MULVMEXPR mulvm(res, op1, op2);

DEFOPCODE(Mmulv, "mulmv", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MULMVEXPR, OPERANDS3EXPR_UPDATE(3, 16, 3), NULL_EXPR, 0)
DEFOPCODE(Vmulm, "mulvm", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MULVMEXPR, OPERANDS3EXPR_UPDATE(3, 3, 16), NULL_EXPR, 0)

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// mulmn
#define MULMNEXPR              \
    {                          \
        matrix mtmp;           \
        invertm(mtmp, op1);    \
        mulmn(res, mtmp, op2); \
    }

#define MULNMEXPR              \
    {                          \
        matrix mtmp;           \
        invertm(mtmp, op2);    \
        mulmn(res, op1, mtmp); \
    }

DEFOPCODE(Mmuln, "mulmn", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MULMNEXPR, OPERANDS3EXPR_UPDATE(3, 16, 3), NULL_EXPR, 0)
DEFOPCODE(Nmulm, "mulnm", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), MULNMEXPR, OPERANDS3EXPR_UPDATE(3, 3, 16), NULL_EXPR, 0)

#define DOTEXPR *res = dotvv(op1, op2);
#define CROSSEXPR crossvv(res, op1, op2);

DEFOPCODE(Dot, "dot", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), DOTEXPR, OPERANDS3EXPR_UPDATE(1, 3, 3), NULL_EXPR, 0)
DEFOPCODE(Cross, "cross", 3, OPERANDS3EXPR_PRE(float *, const float *, const float *), CROSSEXPR, OPERANDS3EXPR_UPDATE(3, 3, 3), NULL_EXPR, 0)

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
//
//
//
//
//
//
//	FORMAT CONVERSION OPERATIONS
//
//
//
//
//
//
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define VFROMFEXPR  \
    res[0] = op[0]; \
    res[1] = op[0]; \
    res[2] = op[0];

#define MFROMVEXPR   \
    res[0] = op[0];  \
    res[1] = 0;      \
    res[2] = 0;      \
    res[3] = 0;      \
    res[4] = 0;      \
    res[5] = op[1];  \
    res[6] = 0;      \
    res[7] = 0;      \
    res[8] = 0;      \
    res[9] = 0;      \
    res[10] = op[2]; \
    res[11] = 0;     \
    res[12] = 0;     \
    res[13] = 0;     \
    res[14] = 0;     \
    res[15] = 1;

#define MFROMFEXPR   \
    res[0] = op[0];  \
    res[1] = 0;      \
    res[2] = 0;      \
    res[3] = 0;      \
    res[4] = 0;      \
    res[5] = op[0];  \
    res[6] = 0;      \
    res[7] = 0;      \
    res[8] = 0;      \
    res[9] = 0;      \
    res[10] = op[0]; \
    res[11] = 0;     \
    res[12] = 0;     \
    res[13] = 0;     \
    res[14] = 0;     \
    res[15] = 1;

DEFOPCODE(Vfromf, "vfromf", 2, OPERANDS2EXPR_PRE(float *, const float *), VFROMFEXPR, OPERANDS2EXPR_UPDATE(3, 1), NULL_EXPR, 0)
DEFOPCODE(Mfromv, "mfromv", 2, OPERANDS2EXPR_PRE(float *, const float *), MFROMVEXPR, OPERANDS2EXPR_UPDATE(16, 3), NULL_EXPR, 0)
DEFOPCODE(Mfromf, "mfromf", 2, OPERANDS2EXPR_PRE(float *, const float *), MFROMFEXPR, OPERANDS2EXPR_UPDATE(16, 1), NULL_EXPR, 0)

#define VFROMF3EXPR_PRE           \
    float *res;                   \
    const float *x, *y, *z;       \
    operand(0, res, float *);     \
    operand(1, x, const float *); \
    operand(2, y, const float *); \
    operand(3, z, const float *);

#define VFROMF3EXPR \
    res[0] = *x;    \
    res[1] = *y;    \
    res[2] = *z;

#define VFROMF3EXPR_UPDATE \
    res += 3;              \
    ++x;                   \
    ++y;                   \
    ++z;

#define VFROMF3EXPR_POST

DEFOPCODE(Vfromf3, "vfromf", 4, VFROMF3EXPR_PRE, VFROMF3EXPR, VFROMF3EXPR_UPDATE, VFROMF3EXPR_POST, 0)

#define MFROMF17EXPR_PRE                     \
    float *res;                              \
    const float *e[16];                      \
    operand(0, res, float *);                \
    for (int i = 0; i < 16; ++i) {           \
        operand(i + 1, e[i], const float *); \
    }

#define MFROMF17EXPR             \
    for (int i = 0; i < 16; ++i) \
        res[i] = *e[i];

#define MFROMF17EXPR_UPDATE      \
    for (int i = 0; i < 16; ++i) \
        e[i]++;                  \
    res += 16;

#define MFROMF17EXPR_POST

DEFOPCODE(Mfromf17, "mfromf", 17, MFROMF17EXPR_PRE, MFROMF17EXPR, MFROMF17EXPR_UPDATE, MFROMF17EXPR_POST, 0)

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
//
//
//
//
//
//
//	UNARY OPERATIONS
//
//
//
//
//
//
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// unary operate
#define FUNARYEXPR *res = OPERATION * op;

#define VUNARYEXPR            \
    res[0] = OPERATION op[0]; \
    res[1] = OPERATION op[1]; \
    res[2] = OPERATION op[2];

#define MUNARYEXPR              \
    res[0] = OPERATION op[0];   \
    res[1] = OPERATION op[1];   \
    res[2] = OPERATION op[2];   \
    res[3] = OPERATION op[3];   \
    res[4] = OPERATION op[4];   \
    res[5] = OPERATION op[5];   \
    res[6] = OPERATION op[6];   \
    res[7] = OPERATION op[7];   \
    res[8] = OPERATION op[8];   \
    res[9] = OPERATION op[9];   \
    res[10] = OPERATION op[10]; \
    res[11] = OPERATION op[11]; \
    res[12] = OPERATION op[12]; \
    res[13] = OPERATION op[13]; \
    res[14] = OPERATION op[14]; \
    res[15] = OPERATION op[15];

#define SUNARYEXPR *res = OPERATION * op;

#define OPERATION -
DEFOPCODE(Negf, "negf", 2, OPERANDS2EXPR_PRE(float *, const float *), FUNARYEXPR, OPERANDS2EXPR_UPDATE(1, 1), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION -
DEFOPCODE(Negv, "negv", 2, OPERANDS2EXPR_PRE(float *, const float *), VUNARYEXPR, OPERANDS2EXPR_UPDATE(3, 3), NULL_EXPR, 0)
#undef OPERATION

#define OPERATION -
DEFOPCODE(Negm, "negm", 2, OPERANDS2EXPR_PRE(float *, const float *), MUNARYEXPR, OPERANDS2EXPR_UPDATE(16, 16), NULL_EXPR, 0)
#undef OPERATION

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
//
//
//
//
//
//
//	DATA MOVEMENT OPERATIONS
//
//
//
//
//
//
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define OPERATION
DEFOPCODE(Moveff, "moveff", 2, OPERANDS2EXPR_PRE(float *, const float *), FUNARYEXPR, OPERANDS2EXPR_UPDATE(1, 1), NULL_EXPR, 0)
DEFOPCODE(Movevv, "movevv", 2, OPERANDS2EXPR_PRE(float *, const float *), VUNARYEXPR, OPERANDS2EXPR_UPDATE(3, 3), NULL_EXPR, 0)
DEFOPCODE(Movemm, "movemm", 2, OPERANDS2EXPR_PRE(float *, const float *), MUNARYEXPR, OPERANDS2EXPR_UPDATE(16, 16), NULL_EXPR, 0)
DEFOPCODE(Movess, "movess", 2, OPERANDS2EXPR_PRE(char **, char **), SUNARYEXPR, OPERANDS2EXPR_UPDATE(1, 1), NULL_EXPR, 0)
DEFOPCODE(VUFloat, "vufloat", 2, OPERANDS2EXPR_PRE(float *, const float *), FUNARYEXPR, OPERANDS2EXPR_UPDATE(1, 0), NULL_EXPR, 0)
DEFOPCODE(VUVector, "vuvector", 2, OPERANDS2EXPR_PRE(float *, const float *), VUNARYEXPR, OPERANDS2EXPR_UPDATE(3, 0), NULL_EXPR, 0)
DEFOPCODE(VUMatrix, "vumatrix", 2, OPERANDS2EXPR_PRE(float *, const float *), MUNARYEXPR, OPERANDS2EXPR_UPDATE(16, 0), NULL_EXPR, 0)
DEFOPCODE(VUString, "vustring", 2, OPERANDS2EXPR_PRE(char **, char **), SUNARYEXPR, OPERANDS2EXPR_UPDATE(1, 0), NULL_EXPR, 0)
#undef OPERATION

/////////////////////////////////////////////////////////////////
//
//	Array opcodes
//
/////////////////////////////////////////////////////////////////
#define ARRAY_PRE(_t)                 \
    _t res;                           \
    _t op1;                           \
    const float *op2;                 \
    int op1Step;                      \
    operand(0, res, _t);              \
    operandSize(1, op1, op1Step, _t); \
    operand(2, op2, const float *);   \
    (void)op1Step;

#define ARRAY_UPDATE(__rs) \
    res += __rs;           \
    op1 += op1Step;        \
    op2++;

#define UARRAY_UPDATE(__rs) \
    res += __rs;            \
    op2++;

#define FFROMAEXPR *res = op1[(int)(*op2)];
#define VFROMAEXPR movvv(res, &op1[((int)(*op2)) * 3]);
#define MFROMAEXPR movmm(res, &op1[((int)(*op2)) * 16]);
#define SFROMAEXPR *res = op1[(int)(*op2)];

DEFOPCODE(FFromA, "ffroma", 3, ARRAY_PRE(float *), FFROMAEXPR, ARRAY_UPDATE(1), NULL_EXPR, 0)
DEFOPCODE(VFromA, "vfroma", 3, ARRAY_PRE(float *), VFROMAEXPR, ARRAY_UPDATE(3), NULL_EXPR, 0)
DEFOPCODE(MFromA, "mfroma", 3, ARRAY_PRE(float *), MFROMAEXPR, ARRAY_UPDATE(16), NULL_EXPR, 0)
DEFOPCODE(SFromA, "sfroma", 3, ARRAY_PRE(char **), SFROMAEXPR, ARRAY_UPDATE(1), NULL_EXPR, 0)

DEFOPCODE(UFFromA, "uffroma", 3, ARRAY_PRE(float *), FFROMAEXPR, UARRAY_UPDATE(1), NULL_EXPR, 0)
DEFOPCODE(UVFromA, "uvfroma", 3, ARRAY_PRE(float *), VFROMAEXPR, UARRAY_UPDATE(3), NULL_EXPR, 0)
DEFOPCODE(UMFromA, "umfroma", 3, ARRAY_PRE(float *), MFROMAEXPR, UARRAY_UPDATE(16), NULL_EXPR, 0)
DEFOPCODE(USFromA, "usfroma", 3, ARRAY_PRE(char **), SFROMAEXPR, UARRAY_UPDATE(1), NULL_EXPR, 0)

#undef ARRAY_PRE
#undef ARRAY_UPDATE

#define ARRAY_PRE(_t)                 \
    _t res;                           \
    const float *op1;                 \
    _t op2;                           \
    int resStep;                      \
    operandSize(0, res, resStep, _t); \
    operand(1, op1, const float *);   \
    operand(2, op2, _t);              \
    (void)resStep;

#define ARRAY_UPDATE(__os) \
    res += resStep;        \
    ++op1;                 \
    op2 += __os;

#define FTOAEXPR res[(int)(*op1)] = *op2;
#define VTOAEXPR movvv(res + ((int)(*op1)) * 3, op2);
#define MTOAEXPR movmm(res + ((int)(*op1)) * 16, op2);
#define STOAEXPR res[(int)(*op1)] = *op2;

DEFOPCODE(FToA, "ftoa", 3, ARRAY_PRE(float *), FTOAEXPR, ARRAY_UPDATE(1), NULL_EXPR, 0)
DEFOPCODE(VToA, "vtoa", 3, ARRAY_PRE(float *), VTOAEXPR, ARRAY_UPDATE(3), NULL_EXPR, 0)
DEFOPCODE(MToA, "mtoa", 3, ARRAY_PRE(float *), MTOAEXPR, ARRAY_UPDATE(16), NULL_EXPR, 0)
DEFOPCODE(SToA, "stoa", 3, ARRAY_PRE(char **), STOAEXPR, ARRAY_UPDATE(1), NULL_EXPR, 0)

#undef ARRAY_PRE
#undef ARRAY_UPDATE

/////////////////////////////////////////////////////////////////
//
//	Whole-array and checked-access opcodes (spec 044, RSL 2.0 layer 1; contracts/runtime-ops.md section 1)
//
//	Each is one batched call (arrayOps.h) made from the _PRE part; the per-point loop of DEFOPCODE has nothing to do. An operand's step
//	per point is its varyingStep (0 for a uniform one). The point count is 1 when every operand is uniform. Nothing runs when no point is
//	active.
//
/////////////////////////////////////////////////////////////////
// The init interpreter (rsloInit.cpp) runs the code of a parameter default and never a layer-1 opcode (R19): there they do nothing
#ifdef INIT_SHADING
#define ARRAYOP(_body)
#else
#define ARRAYOP(_body) _body
#endif
#define ARRAYOP_COUNT (code->uniform ? 1 : numVertices)
#define ARRAYOP_TAGS ((code->uniform || numPassive == 0) ? (const int *)NULL : (const int *)tags)

// chkload{f,v,m} dest array idx len
#define CHKLOAD_PRE(_comps)                                                                                                                                                                   \
    if (numActive > 0) {                                                                                                                                                                      \
        float *dst;                                                                                                                                                                           \
        const float *arr;                                                                                                                                                                     \
        const float *idx;                                                                                                                                                                     \
        const float *len;                                                                                                                                                                     \
        operand(0, dst, float *);                                                                                                                                                             \
        operand(1, arr, const float *);                                                                                                                                                       \
        operand(2, idx, const float *);                                                                                                                                                       \
        operand(3, len, const float *);                                                                                                                                                       \
        libshader::arrayCheckedLoad(dst, operandVaryingStep(0), arr, operandVaryingStep(1), idx, operandVaryingStep(2), (int)*len, _comps, ARRAYOP_COUNT, ARRAYOP_TAGS, currentShadingState); \
    }

#define CHKLOADS_PRE                                                                                                                                                                  \
    if (numActive > 0) {                                                                                                                                                              \
        char **dst;                                                                                                                                                                   \
        char *const *arr;                                                                                                                                                             \
        const float *idx;                                                                                                                                                             \
        const float *len;                                                                                                                                                             \
        operand(0, dst, char **);                                                                                                                                                     \
        operand(1, arr, char *const *);                                                                                                                                               \
        operand(2, idx, const float *);                                                                                                                                               \
        operand(3, len, const float *);                                                                                                                                               \
        libshader::arrayCheckedLoad(dst, operandVaryingStep(0), arr, operandVaryingStep(1), idx, operandVaryingStep(2), (int)*len, ARRAYOP_COUNT, ARRAYOP_TAGS, currentShadingState); \
    }

DEFOPCODE(ChkLoadF, "chkloadf", 4, ARRAYOP(CHKLOAD_PRE(1)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ChkLoadV, "chkloadv", 4, ARRAYOP(CHKLOAD_PRE(3)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ChkLoadM, "chkloadm", 4, ARRAYOP(CHKLOAD_PRE(16)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ChkLoadS, "chkloads", 4, ARRAYOP(CHKLOADS_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// chkstore{f,v,m} array idx src len
#define CHKSTORE_PRE(_comps)                                                                                                                                                                   \
    if (numActive > 0) {                                                                                                                                                                       \
        float *arr;                                                                                                                                                                            \
        const float *idx;                                                                                                                                                                      \
        const float *src;                                                                                                                                                                      \
        const float *len;                                                                                                                                                                      \
        operand(0, arr, float *);                                                                                                                                                              \
        operand(1, idx, const float *);                                                                                                                                                        \
        operand(2, src, const float *);                                                                                                                                                        \
        operand(3, len, const float *);                                                                                                                                                        \
        libshader::arrayCheckedStore(arr, operandVaryingStep(0), idx, operandVaryingStep(1), src, operandVaryingStep(2), (int)*len, _comps, ARRAYOP_COUNT, ARRAYOP_TAGS, currentShadingState); \
    }

#define CHKSTORES_PRE                                                                                                                                                                  \
    if (numActive > 0) {                                                                                                                                                               \
        char **arr;                                                                                                                                                                    \
        const float *idx;                                                                                                                                                              \
        char *const *src;                                                                                                                                                              \
        const float *len;                                                                                                                                                              \
        operand(0, arr, char **);                                                                                                                                                      \
        operand(1, idx, const float *);                                                                                                                                                \
        operand(2, src, char *const *);                                                                                                                                                \
        operand(3, len, const float *);                                                                                                                                                \
        libshader::arrayCheckedStore(arr, operandVaryingStep(0), idx, operandVaryingStep(1), src, operandVaryingStep(2), (int)*len, ARRAYOP_COUNT, ARRAYOP_TAGS, currentShadingState); \
    }

DEFOPCODE(ChkStoreF, "chkstoref", 4, ARRAYOP(CHKSTORE_PRE(1)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ChkStoreV, "chkstorev", 4, ARRAYOP(CHKSTORE_PRE(3)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ChkStoreM, "chkstorem", 4, ARRAYOP(CHKSTORE_PRE(16)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ChkStoreS, "chkstores", 4, ARRAYOP(CHKSTORES_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// chkindex dest i j n
#define CHKINDEX_PRE                                                                                                                                           \
    if (numActive > 0) {                                                                                                                                       \
        float *dst;                                                                                                                                            \
        const float *iv;                                                                                                                                       \
        const float *jv;                                                                                                                                       \
        const float *nv;                                                                                                                                       \
        operand(0, dst, float *);                                                                                                                              \
        operand(1, iv, const float *);                                                                                                                         \
        operand(2, jv, const float *);                                                                                                                         \
        operand(3, nv, const float *);                                                                                                                         \
        libshader::arrayCheckedIndex(dst, operandVaryingStep(0), iv, operandVaryingStep(1), jv, operandVaryingStep(2), (int)*nv, ARRAYOP_COUNT, ARRAYOP_TAGS); \
    }

DEFOPCODE(ChkIndex, "chkindex", 4, ARRAYOP(CHKINDEX_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// acopy{f,v,m,s} dest-array source-array len
#define ACOPY_PRE(_comps)                                                                                                             \
    if (numActive > 0) {                                                                                                              \
        float *dst;                                                                                                                   \
        const float *src;                                                                                                             \
        const float *len;                                                                                                             \
        operand(0, dst, float *);                                                                                                     \
        operand(1, src, const float *);                                                                                               \
        operand(2, len, const float *);                                                                                               \
        libshader::arrayCopy(dst, operandVaryingStep(0), src, operandVaryingStep(1), (int)*len, _comps, ARRAYOP_COUNT, ARRAYOP_TAGS); \
    }

#define ACOPYS_PRE                                                                                                            \
    if (numActive > 0) {                                                                                                      \
        char **dst;                                                                                                           \
        char *const *src;                                                                                                     \
        const float *len;                                                                                                     \
        operand(0, dst, char **);                                                                                             \
        operand(1, src, char *const *);                                                                                       \
        operand(2, len, const float *);                                                                                       \
        libshader::arrayCopy(dst, operandVaryingStep(0), src, operandVaryingStep(1), (int)*len, ARRAYOP_COUNT, ARRAYOP_TAGS); \
    }

DEFOPCODE(ACopyF, "acopyf", 3, ARRAYOP(ACOPY_PRE(1)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ACopyV, "acopyv", 3, ARRAYOP(ACOPY_PRE(3)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ACopyM, "acopym", 3, ARRAYOP(ACOPY_PRE(16)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ACopyS, "acopys", 3, ARRAYOP(ACOPYS_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// acmp{f,v,m,s} dest array array len
#define ACMP_PRE(_comps)                                                                                                                                         \
    if (numActive > 0) {                                                                                                                                         \
        float *dst;                                                                                                                                              \
        const float *a;                                                                                                                                          \
        const float *b;                                                                                                                                          \
        const float *len;                                                                                                                                        \
        operand(0, dst, float *);                                                                                                                                \
        operand(1, a, const float *);                                                                                                                            \
        operand(2, b, const float *);                                                                                                                            \
        operand(3, len, const float *);                                                                                                                          \
        libshader::arrayCompare(dst, operandVaryingStep(0), a, operandVaryingStep(1), b, operandVaryingStep(2), (int)*len, _comps, ARRAYOP_COUNT, ARRAYOP_TAGS); \
    }

#define ACMPS_PRE                                                                                                                                        \
    if (numActive > 0) {                                                                                                                                 \
        float *dst;                                                                                                                                      \
        char *const *a;                                                                                                                                  \
        char *const *b;                                                                                                                                  \
        const float *len;                                                                                                                                \
        operand(0, dst, float *);                                                                                                                        \
        operand(1, a, char *const *);                                                                                                                    \
        operand(2, b, char *const *);                                                                                                                    \
        operand(3, len, const float *);                                                                                                                  \
        libshader::arrayCompare(dst, operandVaryingStep(0), a, operandVaryingStep(1), b, operandVaryingStep(2), (int)*len, ARRAYOP_COUNT, ARRAYOP_TAGS); \
    }

DEFOPCODE(ACmpF, "acmpf", 4, ARRAYOP(ACMP_PRE(1)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ACmpV, "acmpv", 4, ARRAYOP(ACMP_PRE(3)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ACmpM, "acmpm", 4, ARRAYOP(ACMP_PRE(16)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(ACmpS, "acmps", 4, ARRAYOP(ACMPS_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)


/////////////////////////////////////////////////////////////////
//
//	The opcodes of the resizable array (spec 044, Phase 9; contracts/runtime-ops.md section 1)
//
//	An `arr` operand is the array's header slot (arrayOps.h: SArrayHeader). The loader gives that operand the element's own shape: numItems is the
//	element's components (1, 3 or 16), bytesPerItem the size of the element's unit (a string is a pointer) and varyingStep is non-zero when the
//	elements are varying, so the instruction is a varying one and runs over every point. The shape of the elements is read from there, never from
//	the opcode's family letter.
//
/////////////////////////////////////////////////////////////////
// the element of the header operand `_i`: strings (a pointer) and the floats of one item
#define RA_SHAPE(_i)                                                      \
    const bool strings = operandBytesPerItem(_i) == (int)sizeof(char *);  \
    const int comps = strings ? libshader::kStringComps : operandNumItems(_i);   \
    (void)strings;                                                        \
    (void)comps
// the step of an operand in floats: a string operand steps in pointers
#define RA_STEP(_i) (strings ? operandVaryingStep(_i) * libshader::kStringComps : operandVaryingStep(_i))
#define RA_ENV(_i) libshader::SArrayEnv env{threadMemory, operandVaryingStep(_i) != 0 ? numVertices : 1, currentShadingState, strings}

// rareset arr n
#define RARESET_PRE                                                \
    if (numActive > 0) {                                           \
        libshader::SArrayHeader *hdr;                              \
        const float *items;                                        \
        operand(0, hdr, libshader::SArrayHeader *);                \
        operand(1, items, const float *);                          \
        libshader::arrayReset(*hdr, (int)*items, ARRAYOP_COUNT, ARRAYOP_TAGS); \
    }
DEFOPCODE(RAReset, "rareset", 2, ARRAYOP(RARESET_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// raresize arr len, rareserve arr len
#define RARESIZE_PRE(_function)                                       \
    if (numActive > 0) {                                              \
        libshader::SArrayHeader *hdr;                                 \
        const float *len;                                             \
        operand(0, hdr, libshader::SArrayHeader *);                   \
        operand(1, len, const float *);                               \
        RA_SHAPE(0);                                                  \
        RA_ENV(0);                                                    \
        _function(*hdr, *len, comps, ARRAYOP_COUNT, ARRAYOP_TAGS, env); \
    }
DEFOPCODE(RAResize, "raresize", 2, ARRAYOP(RARESIZE_PRE(libshader::arrayResize)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAReserve, "rareserve", 2, ARRAYOP(RARESIZE_PRE(libshader::arrayReserve)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// raresizedef{f,v,m,s} arr len def: raresize, and each element gained takes the uniform `def` (the leaf's default: its `items` items) at every lane (Phase 11)
#define RARESIZEDEF_PRE                                                                           \
    if (numActive > 0) {                                                                          \
        libshader::SArrayHeader *hdr;                                                             \
        const float *len;                                                                         \
        const float *def;                                                                         \
        operand(0, hdr, libshader::SArrayHeader *);                                               \
        operand(1, len, const float *);                                                           \
        operand(2, def, const float *);                                                           \
        RA_SHAPE(0);                                                                              \
        RA_ENV(0);                                                                                \
        libshader::arrayResizeDefault(*hdr, *len, def, comps, ARRAYOP_COUNT, ARRAYOP_TAGS, env);  \
    }
DEFOPCODE(RAResizeDefF, "raresizedeff", 3, ARRAYOP(RARESIZEDEF_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAResizeDefV, "raresizedefv", 3, ARRAYOP(RARESIZEDEF_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAResizeDefM, "raresizedefm", 3, ARRAYOP(RARESIZEDEF_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAResizeDefS, "raresizedefs", 3, ARRAYOP(RARESIZEDEF_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// ralength dest arr, racapacity dest arr
#define RAQUERY_PRE(_capacity)                                                                           \
    if (numActive > 0) {                                                                                 \
        float *dst;                                                                                      \
        libshader::SArrayHeader *hdr;                                                                    \
        operand(0, dst, float *);                                                                        \
        operand(1, hdr, libshader::SArrayHeader *);                                                      \
        libshader::arrayQuery(dst, operandVaryingStep(0), *hdr, _capacity, ARRAYOP_COUNT, ARRAYOP_TAGS); \
    }
DEFOPCODE(RALength, "ralength", 2, ARRAYOP(RAQUERY_PRE(false)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RACapacity, "racapacity", 2, ARRAYOP(RAQUERY_PRE(true)), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// rapush{f,v,m,s} arr src
#define RAPUSH_PRE                                                                                  \
    if (numActive > 0) {                                                                            \
        libshader::SArrayHeader *hdr;                                                               \
        const float *src;                                                                           \
        operand(0, hdr, libshader::SArrayHeader *);                                                 \
        operand(1, src, const float *);                                                             \
        RA_SHAPE(0);                                                                                \
        RA_ENV(0);                                                                                  \
        libshader::arrayPush(*hdr, src, RA_STEP(1), comps, ARRAYOP_COUNT, ARRAYOP_TAGS, env);       \
    }
DEFOPCODE(RAPushF, "rapushf", 2, ARRAYOP(RAPUSH_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAPushV, "rapushv", 2, ARRAYOP(RAPUSH_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAPushM, "rapushm", 2, ARRAYOP(RAPUSH_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAPushS, "rapushs", 2, ARRAYOP(RAPUSH_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// rapop{f,v,m,s} dest arr
#define RAPOP_PRE                                                                                  \
    if (numActive > 0) {                                                                           \
        float *dst;                                                                                \
        libshader::SArrayHeader *hdr;                                                              \
        operand(0, dst, float *);                                                                  \
        operand(1, hdr, libshader::SArrayHeader *);                                                \
        RA_SHAPE(1);                                                                               \
        RA_ENV(1);                                                                                 \
        libshader::arrayPop(dst, RA_STEP(0), *hdr, comps, ARRAYOP_COUNT, ARRAYOP_TAGS, env);       \
    }
DEFOPCODE(RAPopF, "rapopf", 2, ARRAYOP(RAPOP_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAPopV, "rapopv", 2, ARRAYOP(RAPOP_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAPopM, "rapopm", 2, ARRAYOP(RAPOP_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAPopS, "rapops", 2, ARRAYOP(RAPOP_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// raload{f,v,m,s} dest arr idx
#define RALOAD_PRE                                                                                                          \
    if (numActive > 0) {                                                                                                    \
        float *dst;                                                                                                         \
        libshader::SArrayHeader *hdr;                                                                                       \
        const float *idx;                                                                                                   \
        operand(0, dst, float *);                                                                                           \
        operand(1, hdr, libshader::SArrayHeader *);                                                                         \
        operand(2, idx, const float *);                                                                                     \
        RA_SHAPE(1);                                                                                                        \
        libshader::arrayLoad(dst, RA_STEP(0), *hdr, idx, operandVaryingStep(2), comps, strings, ARRAYOP_COUNT, ARRAYOP_TAGS, currentShadingState); \
    }
DEFOPCODE(RALoadF, "raloadf", 3, ARRAYOP(RALOAD_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RALoadV, "raloadv", 3, ARRAYOP(RALOAD_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RALoadM, "raloadm", 3, ARRAYOP(RALOAD_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RALoadS, "raloads", 3, ARRAYOP(RALOAD_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// rastore{f,v,m,s} arr idx src
#define RASTORE_PRE                                                                                                         \
    if (numActive > 0) {                                                                                                    \
        libshader::SArrayHeader *hdr;                                                                                       \
        const float *idx;                                                                                                   \
        const float *src;                                                                                                   \
        operand(0, hdr, libshader::SArrayHeader *);                                                                         \
        operand(1, idx, const float *);                                                                                     \
        operand(2, src, const float *);                                                                                     \
        RA_SHAPE(0);                                                                                                        \
        libshader::arrayStore(*hdr, idx, operandVaryingStep(1), src, RA_STEP(2), comps, ARRAYOP_COUNT, ARRAYOP_TAGS, currentShadingState); \
    }
DEFOPCODE(RAStoreF, "rastoref", 3, ARRAYOP(RASTORE_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAStoreV, "rastorev", 3, ARRAYOP(RASTORE_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAStoreM, "rastorem", 3, ARRAYOP(RASTORE_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAStoreS, "rastores", 3, ARRAYOP(RASTORE_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// racopy{f,v,m,s} dst src: resizable to resizable
#define RACOPY_PRE                                                                           \
    if (numActive > 0) {                                                                     \
        libshader::SArrayHeader *dst;                                                        \
        libshader::SArrayHeader *src;                                                        \
        operand(0, dst, libshader::SArrayHeader *);                                          \
        operand(1, src, libshader::SArrayHeader *);                                          \
        RA_SHAPE(0);                                                                         \
        RA_ENV(0);                                                                           \
        libshader::arrayAssign(*dst, *src, comps, ARRAYOP_COUNT, ARRAYOP_TAGS, env);         \
    }
DEFOPCODE(RACopyF, "racopyf", 2, ARRAYOP(RACOPY_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RACopyV, "racopyv", 2, ARRAYOP(RACOPY_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RACopyM, "racopym", 2, ARRAYOP(RACOPY_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RACopyS, "racopys", 2, ARRAYOP(RACOPY_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// rafill{f,v,m,s} arr array len: a fixed array to a resizable one
#define RAFILL_PRE                                                                                     \
    if (numActive > 0) {                                                                               \
        libshader::SArrayHeader *dst;                                                                  \
        const float *src;                                                                              \
        const float *len;                                                                              \
        operand(0, dst, libshader::SArrayHeader *);                                                    \
        operand(1, src, const float *);                                                                \
        operand(2, len, const float *);                                                                \
        RA_SHAPE(0);                                                                                   \
        RA_ENV(0);                                                                                     \
        libshader::arrayFill(*dst, src, RA_STEP(1), (int)*len, comps, ARRAYOP_COUNT, ARRAYOP_TAGS, env); \
    }
DEFOPCODE(RAFillF, "rafillf", 3, ARRAYOP(RAFILL_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAFillV, "rafillv", 3, ARRAYOP(RAFILL_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAFillM, "rafillm", 3, ARRAYOP(RAFILL_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RAFillS, "rafills", 3, ARRAYOP(RAFILL_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// radrain{f,v,m,s} array len arr: a resizable array to a fixed one, the lengths compared at run time
#define RADRAIN_PRE                                                                                                \
    if (numActive > 0) {                                                                                           \
        float *dst;                                                                                                \
        const float *len;                                                                                          \
        libshader::SArrayHeader *src;                                                                              \
        operand(0, dst, float *);                                                                                  \
        operand(1, len, const float *);                                                                            \
        operand(2, src, libshader::SArrayHeader *);                                                                \
        RA_SHAPE(2);                                                                                               \
        libshader::arrayDrain(dst, RA_STEP(0), (int)*len, *src, comps, ARRAYOP_COUNT, ARRAYOP_TAGS, currentShadingState); \
    }
DEFOPCODE(RADrainF, "radrainf", 3, ARRAYOP(RADRAIN_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RADrainV, "radrainv", 3, ARRAYOP(RADRAIN_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RADrainM, "radrainm", 3, ARRAYOP(RADRAIN_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RADrainS, "radrains", 3, ARRAYOP(RADRAIN_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// racmp{f,v,m,s} dest a b la lb: `==` with a resizable side. A side whose length operand is below 0 is a header; any other is a fixed array of that length
#define RACMP_PRE                                                                                                                          \
    if (numActive > 0) {                                                                                                                   \
        float *dst;                                                                                                                        \
        const void *a;                                                                                                                     \
        const void *b;                                                                                                                     \
        const float *la;                                                                                                                   \
        const float *lb;                                                                                                                   \
        operand(0, dst, float *);                                                                                                          \
        operand(1, a, const void *);                                                                                                       \
        operand(2, b, const void *);                                                                                                       \
        operand(3, la, const float *);                                                                                                     \
        operand(4, lb, const float *);                                                                                                     \
        const int headerSide = *la < 0 ? 1 : 2;                                                                                            \
        RA_SHAPE(headerSide);                                                                                                              \
        libshader::arrayRCompare(dst, operandVaryingStep(0), a, RA_STEP(1), (int)*la, b, RA_STEP(2), (int)*lb, comps, strings, ARRAYOP_COUNT, ARRAYOP_TAGS); \
    }
DEFOPCODE(RACmpF, "racmpf", 5, ARRAYOP(RACMP_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RACmpV, "racmpv", 5, ARRAYOP(RACMP_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RACmpM, "racmpm", 5, ARRAYOP(RACMP_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)
DEFOPCODE(RACmpS, "racmps", 5, ARRAYOP(RACMP_PRE), NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

#undef ARRAYOP
#undef ARRAYOP_COUNT
#undef ARRAYOP_TAGS
#undef CHKLOAD_PRE
#undef CHKLOADS_PRE
#undef CHKSTORE_PRE
#undef CHKSTORES_PRE
#undef CHKINDEX_PRE
#undef ACOPY_PRE
#undef ACOPYS_PRE
#undef ACMP_PRE
#undef ACMPS_PRE

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// return
#define RETURN_PRE BREAK;

DEFOPCODE(Return, "return", 0, RETURN_PRE, NULL_EXPR, NULL_EXPR, NULL_EXPR, 0)

// Include RenderMan Shading Language specific opcodes here
#include "shaderOpcodes.h"
