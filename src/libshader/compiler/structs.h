/**
 * Project: openRender
 *
 * File: structs.h
 *
 * Description:
 *   The front end's foundations for RSL 2.0 structs (spec 044, Phase 2; data-model.md, research R4 and R22): the registry of struct types of a
 *   compile (a stack of scopes that follows the scopes of variables), the identity comparison of two definitions of one name, the recursion
 *   check, the computation of a type's leaves, and the aggregate symbol, a struct variable that has no storage of its own: one ordinary
 *   variable per leaf member takes its place. Nothing in the grammar calls any of it yet; a later phase does.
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
CStructVariable *declareStructVariable(CScriptContext &ctx, const std::string &name, const CStructType &type, EArrayShape shape, int length);

// The base of a leaf's code name: the variable's identifier cut to 40 characters, then `_` and the leaf's number (1-based); the loader's
// `char name[64]` is the bound, and CScriptContext::addVariable makes it unique
std::string leafCodeBase(const std::string &variableName, int leafNumber);

#endif
