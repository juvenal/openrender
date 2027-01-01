/**
 * Project: openRender
 *
 * File: expression.h
 *
 * Description:
 *   This file defines the interface for expression.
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
//  File				:	expressions.h
//  Classes				:	CExpression
//							CNullExpression
//							CVectorExpression
//							CMatrixExpression
//							CTerminalExpression
//							CConstantTerminalExpression
//							CBinaryExpression
//							CUnaryExpression
//							CSysConversionExpression
//							CFuncallExpression
//							CBuiltinExpression
//							CConditionalExpression
//							CAssignmentExpression
//							CUpdateExpression
//  Description			:
//
////////////////////////////////////////////////////////////////////////
#ifndef EXPRESSION_H
#define EXPRESSION_H

#include "common/containers.h"
#include "common/os.h"
#include <string>
#include <vector>

// Forward definitions used
class CSymbol;            // CSymbol class
class CVariable;          // CVariable class
class CParameter;         // CParameter class
class CFunction;          // CFunction class
class CFunctionPrototype; // A function prototype
class CScriptContext;     // The main shader context. Holds everything

///////////////////////////////////////////////////////////////////////
// Class				:	CSourceLocation
// Description			:	A position in the source (through #include): the file and the line of a keyword,
//							a call or a read, kept by the AST nodes that are checked at code generation,
//							long after the lexer has moved on (the lexer frees its file name at every #line)
struct CSourceLocation {
        std::string file;
        int line = 0;
};

/////////////////////
//
//
//	The mighty expression class
//
//
/////////////////////

class CStructType; // spec 044 (rslo.h)

///////////////////////////////////////////////////////////////////////
// Class				:	CExpression
// Description			:	This class holds an expression (multiplication , function call, etc)
// Comments				:
class CExpression {
    public:
        CExpression(int);
        virtual ~CExpression();
        CExpression(const CExpression &) = delete;
        CExpression &operator=(const CExpression &) = delete;

        virtual void getCode(FILE *, CVariable *);
        [[nodiscard]] virtual CVariable *getVariable();
        virtual int value(char *);

        int type;
        const CStructType *structType = nullptr; // spec 044: the struct type of a struct-valued expression, null for every basic type
};

///////////////////////////////////////////////////////////////////////
// Class				:	CTwoExpressions
// Description			:	This expression is used to encapsulate multiple expressions
// Comments				:
class CTwoExpressions : public CExpression {
    public:
        CTwoExpressions(CExpression *, CExpression *);
        ~CTwoExpressions() override;

        void getCode(FILE *, CVariable *) override;

        CExpression *first, *second;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CNullExpression
// Description			:	This class is instanciated if there has been an error
// Comments				:
class CNullExpression : public CExpression {
    public:
        CNullExpression();
};

///////////////////////////////////////////////////////////////////////
// Class				:	CVectorExpression
// Description			:	Cast a vector from a collection of floats
// Comments				:
class CVectorExpression : public CExpression {
    public:
        CVectorExpression(CExpression *, CExpression *, CExpression *);
        ~CVectorExpression() override;

        void getCode(FILE *, CVariable *) override;
        int value(char *) override;

        CExpression *x, *y, *z;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CMatrixExpression
// Description			:	Cast a matrix from a collection of 16 floats
// Comments				:
class CMatrixExpression : public CExpression {
    public:
        CMatrixExpression(CExpression **);
        ~CMatrixExpression() override;

        void getCode(FILE *, CVariable *) override;
        int value(char *) override;

        CExpression *elements[16];
};

///////////////////////////////////////////////////////////////////////
// Class				:	CTerminalExpression
// Description			:	This encapsulates a variable reference
// Comments				:
class CTerminalExpression : public CExpression {
    public:
        CTerminalExpression(CVariable *);
        ~CTerminalExpression() override;

        void getCode(FILE *, CVariable *) override;
        [[nodiscard]] CVariable *getVariable() override { return variable; }

        CVariable *variable;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayExpression
// Description			:	Extract a particular item from an array
// Comments				:
class CArrayExpression : public CExpression {
    public:
        CArrayExpression(CVariable *, CExpression *);
        ~CArrayExpression() override;

        void getCode(FILE *, CVariable *) override;

        CVariable *array;
        CExpression *item;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CChkIndexExpression
// Description			:	The combined index of an element of an array of structs (spec 044, Phase 8): `outer * n + inner`, or -1 when the inner index is
//						outside [0, n) (the `chkindex` opcode). The result is uniform when both indices are
// Comments				:
class CChkIndexExpression : public CExpression {
    public:
        CChkIndexExpression(CExpression *outer, CExpression *inner, int n);
        ~CChkIndexExpression() override;

        void getCode(FILE *, CVariable *) override;

        CExpression *outer, *inner;
        int n;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CConstantExpression
// Description			:	This encapsulates a constant expression
// Comments				:
class CConstantTerminalExpression : public CExpression {
    public:
        CConstantTerminalExpression(int, char *);
        ~CConstantTerminalExpression() override;

        void getCode(FILE *, CVariable *) override;
        [[nodiscard]] CVariable *getVariable() override { return dummy; }
        int value(char *) override;

        char *constant;
        CVariable *dummy;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CBinaryExpression
// Description			:	A binary expression
// Comments				:
class CBinaryExpression : public CExpression {
    public:
        CBinaryExpression(int, const char *, CExpression *, CExpression *);
        ~CBinaryExpression() override;

        void getCode(FILE *, CVariable *) override;

        CExpression *first, *second;
        const char *opcode;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CUnaryExpression
// Description			:	A unary expression
// Comments				:
class CUnaryExpression : public CExpression {
    public:
        CUnaryExpression(int, const char *, CExpression *);
        ~CUnaryExpression() override;

        void getCode(FILE *, CVariable *) override;

        CExpression *first;
        const char *opcode;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CSysConversionExpression
// Description			:	System conversion
// Comments				:
class CSysConversionExpression : public CExpression {
    public:
        CSysConversionExpression(int, const char *, const char *, CExpression *);
        ~CSysConversionExpression() override;

        void getCode(FILE *, CVariable *) override;
        int value(char *) override;

        CExpression *first;
        const char *opcode;
        const char *system;
        bool normalFrom;                  // a normal cast (GitHub #125): ntransform(system, normalFromTarget, first), not the vector opcode
        const char *normalFromTarget;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CFuncallExpression
// Description			:	Function call
// Comments				:
class CFuncallExpression : public CExpression {
    public:
        CFuncallExpression(CFunction *, CList<CExpression *> *);
        ~CFuncallExpression() override;

        void getCode(FILE *, CVariable *) override;

        CList<CExpression *> *arguments;
        CFunction *function;
        int error;
        int line; // the line of the call (spec 044: the observer's event); 0 when there was no lexer
        CSourceLocation where; // spec 044 (Phase 9): the call's place, where a formal's mismatch with its actual is reported

        // Spec 044 (Phase 7). `argumentPre` is the code that makes the struct arguments that are not variables (a constructor, the value of a call) into
        // hidden variables of the caller. A function that returns a struct lands in `returnLeaves` (hidden variables of the caller), which `returnInit` gives
        // the defaults of the type before the body runs
        CExpression *argumentPre = nullptr;
        CExpression *returnInit = nullptr;
        std::vector<CVariable *> returnLeaves;
        // The code that copies a uniform array given to a varying array formal, element by element, into a hidden varying array the formal reads (D-e)
        CExpression *arrayCopyCode = nullptr;
        // Spec 044 (Phase 8): the code that stores back an element of an array of structs given to an `output` struct formal, run after the call
        CExpression *argumentPost = nullptr;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CBuiltinExpression
// Description			:	A built in function call
// Comments				:
class CBuiltinExpression : public CExpression {
    public:
        CBuiltinExpression(CFunctionPrototype *, CList<CExpression *> *);
        ~CBuiltinExpression() override;

        void getCode(FILE *, CVariable *) override;

        CList<CExpression *> *arguments;
        CFunctionPrototype *function;
        const char *replacementPrototype;

        CSourceLocation where;        // The call's position (FR-023: the shader-type mask is checked at code generation)
        bool contextReported = false; // The mask error was printed for this call already
        bool tracedReported = false;  // The traced-shadow() warning was printed for this call already (spec 060, FR-020)
        bool resizableReported = false; // A resizable array given to a builtin that takes none was reported for this call already (spec 044, Phase 9)
};

///////////////////////////////////////////////////////////////////////
// Class				:	CConditionalExpression
// Description			:	A conditional statement (?:)
// Comments				:
class CConditionalExpression : public CExpression {
    public:
        CConditionalExpression(int, CExpression *, CExpression *, CExpression *);
        ~CConditionalExpression() override;

        void getCode(FILE *, CVariable *) override;

        CExpression *condition;
        CExpression *trueExpression;
        CExpression *falseExpression;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CAssignmentExpression
// Description			:	Assignment expression
// Comments				:
class CAssignmentExpression : public CExpression {
    public:
        CAssignmentExpression(CVariable *, CExpression *);
        ~CAssignmentExpression() override;

        void getCode(FILE *, CVariable *) override;

        CVariable *first;
        CExpression *second;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayAssignmentExpression
// Description			:	Assignment expression
// Comments				:
class CArrayAssignmentExpression : public CExpression {
    public:
        CArrayAssignmentExpression(CVariable *, CExpression *, CExpression *);
        ~CArrayAssignmentExpression() override;

        void getCode(FILE *, CVariable *) override;

        CVariable *first;
        CExpression *index;
        CExpression *second;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CArrayAssignmentExpression
// Description			:	Assignment expression
// Comments				:
class CArrayUpdateExpression : public CExpression {
    public:
        CArrayUpdateExpression(CVariable *, CExpression *, CExpression *, const char *, const char *, const char *);
        ~CArrayUpdateExpression() override;

        void getCode(FILE *, CVariable *) override;

        CVariable *first;
        CVariable *indexVar;
        CExpression *index;
        CExpression *arrayAssigner;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CArray
// Description			:	Assignment expression
// Comments				:
class CArrayMove : public CExpression {
    public:
        CArrayMove(CVariable *, CList<CExpression *> *);
        ~CArrayMove() override;

        void getCode(FILE *, CVariable *) override;

        CVariable *first;
        CList<CExpression *> *items;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CUpdateExpression
// Description			:	Update expression
// Comments				:
class CUpdateExpression : public CExpression {
    public:
        CUpdateExpression(CVariable *, const char *, const char *, int, CExpression *);
        ~CUpdateExpression() override;

        void getCode(FILE *, CVariable *) override;

        CVariable *first;
        CExpression *second;
        const char *opcodeFloat, *opcodeVector;
        int pre;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CIfThenElse
// Description			:	If - Then - Else expression
// Comments				:
class CIfThenElse : public CExpression {
    public:
        CIfThenElse(CExpression *, CExpression *, CExpression *);
        ~CIfThenElse() override;

        void getCode(FILE *, CVariable *) override;

        CExpression *cond;
        CExpression *first;
        CExpression *second;
};

// The checks of the outputs of a gather() header (GitHub #511)
void checkGatherOutputs(CList<CExpression *> *);

///////////////////////////////////////////////////////////////////////
// Class				:	CGatherThenElse
// Description			:	Gather - Then - Else expression
// Comments				:
class CGatherThenElse : public CExpression {
    public:
        CGatherThenElse(CList<CExpression *> *, CExpression *, CExpression *);
        ~CGatherThenElse() override;

        void getCode(FILE *, CVariable *) override;

        CList<CExpression *> *parameterList;
        CExpression *first;
        CExpression *second;
};

// Gives the variables of a loop's own function their code names (a hidden variable made while an unbraced loop body was parsed is in it: a braced body is a
// call, which names its function's variables)
void nameLoopVariables(CFunction *scope);

///////////////////////////////////////////////////////////////////////
// Class				:	CForLoop
// Description			:	For loop
// Comments				:
class CForLoop : public CExpression {
    public:
        CForLoop(CExpression *, CExpression *, CExpression *, CExpression *);
        ~CForLoop() override;

        void getCode(FILE *, CVariable *) override;

        CExpression *start, *cond, *update;
        CExpression *body;
        CFunction *scope = nullptr; // the loop's own function (constantLoopName): the hidden variables an unbraced body made (spec 044), named when the loop is generated
};

///////////////////////////////////////////////////////////////////////
// Class				:	CIlluminationLoop
// Description			:	Illumination loop
// Comments				:
class CIlluminationLoop : public CExpression {
    public:
        CIlluminationLoop(CList<CExpression *> *, CExpression *, const CSourceLocation &);
        ~CIlluminationLoop() override;

        void getCode(FILE *, CVariable *) override;

        CExpression *category, *P, *N, *angle;
        CExpression *body;
        CFunction *scope = nullptr; // as CForLoop::scope

        CSourceLocation where;        // The keyword's position, recorded by the grammar's start rule
        bool contextReported = false; // The shader-type error was printed for this construct already
};

///////////////////////////////////////////////////////////////////////
// Class				:	CIlluminateSolar
// Description			:	Illuminate/solar loop
// Comments				:
class CIlluminateSolar : public CExpression {
    public:
        CIlluminateSolar(const char *, const char *, CExpression *, CExpression *, CExpression *, CExpression *, const CSourceLocation &);
        ~CIlluminateSolar() override;

        void getCode(FILE *, CVariable *) override;

        CExpression *P, *N, *angle;
        CExpression *body;
        const char *beginOpcode, *endOpcode;

        CSourceLocation where;        // The keyword's position, recorded by the grammar's start rule
        bool contextReported = false; // The shader-type error was printed for this construct already
};

///////////////////////////////////////////////////////////////////////
// Class				:	CFixedExpression
// Description			:	A fixed string expression
// Comments				:
class CFixedExpression : public CExpression {
    public:
        CFixedExpression(const char *);
        ~CFixedExpression() override;

        void getCode(FILE *, CVariable *) override;

        char *fixed;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CLoopExitExpression
// Description			:	A break or a continue (spec 044, Phase 2): the same code as the fixed expression it replaces, and what the region counter needs to
//							know about it, which loops it leaves
// Comments				:	`count` is the count the statement was written with (1 for a bare break or continue). The counter asks whether a loop's body
//							holds one that leaves this loop under a varying condition (language.md section 7)
class CLoopExitExpression : public CFixedExpression {
    public:
        CLoopExitExpression(const char *code, bool exitsBreak, int exitCount) : CFixedExpression(code), isBreak(exitsBreak), count(exitCount) {}

        bool isBreak;
        int count;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CDeclarationMarker
// Description			:	The declaration of an array that has no initializer (spec 044, Phase 2): it emits nothing and forwards everything to the
//							declarations that follow it; while the variables are collected it tells the front-end observer (api/frontObserver.h) the name, the
//							line and the number of varying regions the declaration is in
// Comments				:	A later phase makes it the place where a resizable array's declaration is checked (FR-013). Byte-neutral: no code of its own.
class CDeclarationMarker : public CExpression {
    public:
        CDeclarationMarker(const char *name, CExpression *next);
        ~CDeclarationMarker() override;

        void getCode(FILE *, CVariable *) override;
        [[nodiscard]] CVariable *getVariable() override;

        std::string name;
        int line;
        CExpression *next;
};

////////////////////////////////////////////////////////////////////////
//
//	The following functions are used to generate operations and stuff
//
//	All the gunctions below ditch the arguments
//
////////////////////////////////////////////////////////////////////////

CExpression *getOperation(CExpression *first, CExpression *second, const char *opcodeFloat, const char *opcodeVector, const char *opcodeMatrix, const char *opcodeString, int typeOverwrite);
CExpression *getOperation(CExpression *first, const char *opcodeFloat, const char *opcodeVector, const char *opcodeMatrix, const char *opcodeString, int typeOverwrite);
CExpression *getConversion(int type, CExpression *first);
CExpression *getConversion(int type, const char *system, CExpression *first);
void getConversion(FILE *, CVariable *, CExpression *);
CVariable *evaluateOperand(FILE *out, int type, CExpression *src);
CExpression *getAssignment(CList<CVariable *> *, CExpression *);
CExpression *getAssignment(CList<CVariable *> *, CList<CExpression *> *);

// CCodeBlock	*getAssignment(char *,CExpression *);
#endif
