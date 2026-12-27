/**
 * Project: openRender
 *
 * File: structs.h
 *
 * Description:
 *   The front end of RSL 2.0 structs (spec 044; data-model.md, research R4, R22 and S1 to S13): the registry of struct types of a compile (a stack of
 *   scopes that follows the scopes of variables), the identity comparison of two definitions of one name, the recursion check, the computation of a
 *   type's leaves, and the aggregate symbol, a struct variable that has no storage of its own: one ordinary variable per leaf member takes its place
 *   (Phase 2). Phase 6 adds what the grammar calls: the definition of a type, the declaration of a variable (every leaf starts at its default), the
 *   constructor, the assignment and the comparison of two struct values, `->` paths and the checks around them. A struct value is lowered to the
 *   assignments, array copies and comparisons the compiler already has, one per leaf: no new opcode.
 *
 *   The registry belongs to the CScriptContext of one compile (`structTypes`), so nothing here is process-wide (FR-027).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#ifndef RSLCOMPILE_STRUCTS_H
#define RSLCOMPILE_STRUCTS_H

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "rslo.h"

// How a member's storage was written: `uniform` is the default, so an explicit one equals no qualifier
enum class EMemberStorage { Default,
                            Uniform,
                            Varying };
int memberStorageMask(EMemberStorage storage); // SLC_UNIFORM for Default and Uniform, SLC_VARYING for Varying

// A member of a basic type (`basicType` is the mask without storage) and a member of a struct type
SMemberDecl makeMember(const std::string &name, int basicType, EMemberStorage storage = EMemberStorage::Default, int arrayLength = 0, SMemberDefault defaults = {}, const CSourceLocation &where = {});
SMemberDecl makeStructMember(const std::string &name, const CStructType *type, int arrayLength = 0, const CSourceLocation &where = {});

class CStructVariable;

class CStructRegistry {
    public:
        CStructRegistry(); // one scope, the file's
        ~CStructRegistry();
        CStructRegistry(const CStructRegistry &) = delete;
        CStructRegistry &operator=(const CStructRegistry &) = delete;

        // The scopes follow the scopes of variables. The types of a popped scope stay alive (a variable may still point at one) but are no longer named
        void pushScope();
        void popScope(); // the file's scope is never popped
        int scopeDepth() const { return (int)scopes_.size(); }
        size_t size() const; // the names in all the scopes

        // A definition is made in two steps, as the grammar reads it: open() at the opening brace, finish() at the closing one. Between them the
        // type's own name is visible (the one cycle that can be written is a struct that names itself: `struct A { A a; }`) and the caller fills `members`.
        // A repeat of a name already defined in the same scope is not visible until it is judged.
        CStructType *open(const std::string &name, const CSourceLocation &where);
        // Judges the definition. Returns the type the name now stands for in the scope:
        //  - an identical repeat is ignored, a different one is one error naming the first place ("already defined differently at <file>(<line>)");
        //    both give the first definition;
        //  - a struct that contains itself is one error naming the chain (`A->a (A)`), a member of a basic type without a default is one error each; the
        //    type is registered as broken. A struct that names a broken one is broken too, silently, and a repeat of a broken one is ignored silently.
        const CStructType *finish(CScriptContext &ctx, CStructType *pending);
        // The innermost visible type of that name, broken ones included; null when there is none
        const CStructType *lookup(const std::string &name) const;

        // Two definitions are identical when their members are equal entry by entry: name, order, type, storage, struct type (the same object),
        // array length and default value. The place of the definition is not part of it
        static bool identical(const CStructType &a, const CStructType &b);

        CStructVariable *adopt(std::unique_ptr<CStructVariable> variable); // the registry owns the aggregates a compile declares

        // The definitions the grammar is reading (a struct cannot be defined inside a struct, so one at a time) and the declaration in progress
        std::vector<CStructType *> openDefinitions;
        const CStructType *declType = nullptr; // `S a, b;`: the type of the identifiers that follow
        int declClass = 0;                     // the container classes written before it (SLC_UNIFORM, SLC_VARYING, SLC_EXTERN, SLC_OUTPUT)
        CStructVariable *declared = nullptr;   // the variable the last identifier declared

    private:
        std::vector<std::unique_ptr<CStructType>> owned_;
        std::vector<std::unique_ptr<CStructVariable>> aggregates_;
        std::vector<std::map<std::string, CStructType *>> scopes_;
};

enum class EArrayShape { None,
                         Fixed,
                         Resizable };

// The aggregate symbol: a variable of a struct type (or an array of them). It is never emitted and keeps no storage; its leaves are ordinary
// variables of the function it was declared in, found by their source spelling (`s->a`), each named for the object by CScriptContext::addVariable.
class CStructVariable : public CVariable {
    public:
        CStructVariable(const char *name, const CStructType *aggregateType, EArrayShape shape, int length);

        EArrayShape shape;
        int length;                             // the fixed length; 0 otherwise
        std::vector<CVariable *> leafVariables; // not owned: the function that holds them owns them
        std::vector<std::string> leafSpellings; // `lights->colour`, in the type's leaf order
};

// Declares the aggregate and its leaves in the context's current function. A leaf takes the member's own storage, never the variable's. A fixed
// array of N multiplies every leaf's count by N. A resizable aggregate (maintainer, 2026-12-22, data-model.md "Resizable aggregates"): each leaf is itself
// resizable, its length is the aggregate's current length times the member's own fixed count, every leaf resizes together with the aggregate, and all start
// at 0. Resizing is not built yet (a later phase): until then a leaf of a resizable aggregate is an array that carries the member's own count (the factor).
// Needs `rslo` set, as in a compile (a duplicate name is reported through it)
// `externFlag` makes every leaf and the aggregate an extern (`extern S s;`): the leaves are resolved by their spelling at each call, like any extern variable
CStructVariable *declareStructVariable(CScriptContext &ctx, const std::string &name, const CStructType &type, EArrayShape shape, int length, bool externFlag = false);

// The base of a leaf's code name: the variable's identifier cut to 40 characters, then `_` and the leaf's number (1-based); the loader's
// `char name[64]` is the bound, and CScriptContext::addVariable makes it unique
std::string leafCodeBase(const std::string &variableName, int leafNumber);

///////////////////////////////////////////////////////////////////////
// Phase 6: what the grammar and the scanner call

// A struct-valued expression: a struct variable (or a struct inside one), or a constructor call `S("m", v, ...)`. It has no code of its own; the
// statement it appears in lowers it, one assignment per leaf (lowerStructValue)
class CStructValue : public CExpression {
    public:
        struct SPair {
                std::string member;
                CExpression *value = nullptr; // owned
                CSourceLocation where;
        };

        CStructValue(const CStructType *t, std::vector<CVariable *> sourceLeaves, std::string spelling);       // a variable
        CStructValue(const CStructType *t, std::string spelling);                                              // a constructor call (pairs added by the caller)
        ~CStructValue() override;

        void getCode(FILE *out, CVariable *dest) override;

        std::string spelling;            // `s`, `s->mid`, `S(...)`
        bool constructor = false;
        bool broken = false;             // an error was reported: it lowers to nothing
        std::vector<CVariable *> leaves; // a variable: its leaves
        std::vector<SPair> pairs;        // a constructor
        CExpression *pre = nullptr;      // the call that makes the leaves of a struct a function returned (Phase 7): run first by the statement that uses the value; owned
        // Phase 8: an element of an array of structs (`a[i]`) is loaded into hidden leaves by `pre`; `makePost` makes the code that stores them back, run after a
        // call that took the element as an `output` formal (null for any other value)
        std::function<CExpression *()> makePost;
        bool array = false; // a whole array of structs (a variable of `S a[N]`), whose leaves are the arrays of the elements' members
        CStructVariable *aggregate = nullptr; // Phase 11: of a whole array of structs, the variable (the six builtins ask its shape); null for any other value
};

// The scanner: true when `name` is the name of a struct type that is visible and not hidden by a variable or a function of that name
bool lexIsStructTypeName(const char *name);

// The grammar: the definition of a type
void structDefinitionBegin(const char *name);                                       // after `struct NAME`
void structDefinitionEnd();                                                         // after the closing brace
// A member of a basic type. `storage` is SLC_UNIFORM, SLC_VARYING or 0; `arrayLength` 0 for none, -1 for `[]`; `scalarDefault` or `listDefault` is the default, if one was written
void structAddBasicMember(const char *name, int storage, int basicType, int arrayLength, CExpression *scalarDefault, CList<CExpression *> *listDefault);
void structAddStructMember(const char *name, const char *typeName, int arrayLength, CExpression *defaultGiven);

// The grammar: variables
void structDeclareVariable(const char *name);               // the identifier: declares the aggregate and its leaves
CExpression *structDefaultsOfDeclared();                    // no initializer: every leaf takes its default
CExpression *structInitializeDeclared(CExpression *value);  // `= value`
CExpression *structListInitializer(CList<CExpression *> *list); // `= {...}`: the error for a struct, the calls that fill an array of structs (Phase 8)
// `S a[N]` (Phase 8), `S a[]` and `S a[n]` (Phase 11). `length` is the expression between the brackets (null for `[]`), consumed. A constant length makes the aggregate of N
// elements and its leaves and returns null; `[]` and a uniform computed length make a resizable aggregate (every leaf resizable) and return the code its declaration executes
CExpression *structDeclareArray(const char *name, CExpression *length);

// Phase 7: functions. `S` at the head of a function's return type or formal, shared by the declaration of a variable (the three container classes and the type)
void structHeadBegin(int classes, const char *typeName);
void structFunctionHeader(const char *name);   // `S f(`: the function, its return value of that struct type (one return variable per leaf, at the member's storage)
void structFormalDeclare(const char *name);    // a formal `S p`: one formal per leaf, bound by reference, read-only unless `output`
CExpression *makeStructReturn(CFunction *function, CExpression *value); // `return value;` in a function that returns a struct
// The call of a function: the struct arguments become variables of the caller (a constructor or a call result is evaluated into a hidden one, `pre` has the code),
// and a call of a function that returns a struct gets hidden variables to land in (`returnLeaves`, `returnInit` is their defaults)
CExpression *prepareStructArgument(CExpression *argument, CExpression *&pre, CExpression *&post, const char *function, bool output); // `post`: the store back of an element of an array of structs given to an `output` formal
void makeStructReturnTarget(const CStructType &type, std::vector<CVariable *> &leaves, CExpression *&defaults);
void bindStructFormal(CParameter *formal, CExpression *argument);       // code generation: the formal's leaves are the actual's
CExpression *makeStructCallValue(CExpression *call, const CStructType &type, const std::vector<CVariable *> &leaves, const char *name); // the value of the call
CExpression *makeStructMemberOfCall(CExpression *value, const char *member);       // `f()->x`
CExpression *makeStructCallStatement(CExpression *expression);                   // `f();`: the call's code, when the value is a struct
bool refuseStructArguments(const char *name, CList<CExpression *> *parameters); // a struct among the arguments of a builtin or an operand: the error, and true (parameters deleted)

// Phase 11: arraylength, capacity, resize, reserve, push and pop on a whole array of structs (a resizable one, or a fixed one: the queries only). Null when the first
// argument is not one (the parameters are then untouched); otherwise the expression, or a null expression after an error (the parameters consumed)
CExpression *makeStructArrayBuiltin(const char *name, CList<CExpression *> *parameters);

// The parts of an expression
CExpression *makeStructVariableValue(CVariable *aggregate);                    // `s` as a value
CStructValue *makeStructConstructor(const char *typeName, CList<CExpression *> *arguments);
CExpression *makeStructMemberOfConstructor(CStructValue *constructor, const char *path);
CExpression *makeStructAssignment(CVariable *target, CExpression *value);       // `s = value`
CExpression *makeStructComparison(CExpression *a, CExpression *b, bool notEqual); // null when neither side is a struct value
bool refuseStructOperand(CExpression *a, CExpression *b, const char *op);       // an error and true when an operand is a struct value
bool isStructValue(const CExpression *e);

// Phase 8: an element of an array of structs, and what follows it: `a[i]`, `a[i]->m`, `a[i]->m[j]`, `a[i]->t->m`, `s->inner[k]->m`. The steps after the first index are
// a chain of `->` members and `[index]`s that the grammar collects (a CElementSteps, null when there are none)
class CElementSteps : public CExpression {
    public:
        struct SItem {
                bool isIndex = false;
                std::string member; // `m` or a glued path `t->m`
                CExpression *index = nullptr; // owned
        };
        CElementSteps() : CExpression(SLC_NONE) {}
        ~CElementSteps() override;
        void getCode(FILE *, CVariable *) override {}
        std::vector<SItem> items;
};
CExpression *elementStepsMember(CExpression *steps, const char *member);
CExpression *elementStepsIndex(CExpression *steps, CExpression *index);
// The type the element is read or written as (the variable's type, a member's leaf), SLC_NONE for a struct element or an error. Reports nothing and takes nothing
int elementDesired(CVariable *root, const char *rootName, CExpression *steps);
// Take the index and the steps. `root` is the variable named before the first `[`
CExpression *elementRead(CVariable *root, const char *rootName, CExpression *first, CExpression *steps);
CExpression *elementAssign(CVariable *root, const char *rootName, CExpression *first, CExpression *steps, CExpression *value);
CExpression *elementUpdate(CVariable *root, const char *rootName, CExpression *first, CExpression *steps, CExpression *value, const char *op, const char *opFloat, const char *opVector, const char *opMatrix);

// `a->b->c` where no leaf has that spelling: a struct inside a struct (a view of the inner leaves), or a use that is an error (a poisoned stand-in, so one error)
CVariable *resolveStructPath(CScriptContext &ctx, const char *path);

// An extern leaf of a struct variable: true when it is dealt with here (an extern of another struct type is one error; see CFuncallExpression::getCode)
bool externStructLeaf(CVariable *leaf);

// A name that the language reserves for a function: a user function in scope, a builtin, or one of the six array builtins
bool nameIsFunction(const char *name, bool *userDefined = nullptr);

#endif
