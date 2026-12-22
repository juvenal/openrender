/**
 * Project: openRender
 *
 * File: structs.cpp
 *
 * Description:
 *   The registry of struct types, the identity and recursion checks, the leaf lists and the aggregate symbol (spec 044, Phase 2). See structs.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "structs.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

int memberStorageMask(EMemberStorage storage) {
    return storage == EMemberStorage::Varying ? SLC_VARYING : SLC_UNIFORM;
}

SMemberDecl makeMember(const std::string &name, int basicType, EMemberStorage storage, int arrayLength, SMemberDefault defaults, const CSourceLocation &where) {
    SMemberDecl m;
    m.name = name;
    m.type = basicType | memberStorageMask(storage);
    m.arrayLength = arrayLength;
    m.defaults = std::move(defaults);
    m.where = where;
    return m;
}

SMemberDecl makeStructMember(const std::string &name, const CStructType *type, int arrayLength, const CSourceLocation &where) {
    SMemberDecl m;
    m.name = name;
    m.structType = type;
    m.arrayLength = arrayLength;
    m.where = where;
    return m;
}

namespace {

    // The floats one item of a basic type takes in a default
    int componentsOf(int type) {
        if (type & SLC_VECTOR)
            return 3;
        if (type & SLC_MATRIX)
            return 16;
        return 1;
    }

    // Appends `elements` copies of `values` to `out`
    template <class T>
    void appendRepeated(std::vector<T> &out, const std::vector<T> &values, int elements) {
        for (int i = 0; i < elements; ++i)
            out.insert(out.end(), values.begin(), values.end());
    }

    // The default of every item of a basic member, element-major. A default that gives one item's worth is repeated for each item; one that gives
    // the whole array's is taken as it is; anything else is resized with zeros (a later phase refuses it at the declaration: "has <k> values; it needs <n>")
    void expandDefault(const SMemberDecl &m, SLeaf &leaf) {
        const int items = std::max(1, m.arrayLength);
        if (m.type & SLC_STRING) {
            leaf.strings = m.defaults.strings;
            if ((int)leaf.strings.size() == 1 && items > 1)
                leaf.strings.assign(items, m.defaults.strings[0]);
            leaf.strings.resize((size_t)items);
        }
        else {
            const int comps = componentsOf(m.type);
            leaf.numbers = m.defaults.numbers;
            if ((int)leaf.numbers.size() == comps && items > 1) {
                leaf.numbers.clear();
                appendRepeated(leaf.numbers, m.defaults.numbers, items);
            }
            leaf.numbers.resize((size_t)items * comps);
        }
    }

    // The leaves of a sound type, in member order, each member's own before the next
    void computeLeaves(CStructType &t) {
        t.leaves.clear();
        for (const SMemberDecl &m : t.members) {
            if (m.structType == nullptr) {
                SLeaf leaf;
                leaf.path = m.name;
                leaf.type = m.type;
                leaf.array = m.arrayLength > 0;
                leaf.count = std::max(1, m.arrayLength);
                expandDefault(m, leaf);
                t.leaves.push_back(std::move(leaf));
            }
            else {
                const int elements = std::max(1, m.arrayLength);
                for (const SLeaf &inner : m.structType->leaves) {
                    SLeaf leaf;
                    leaf.path = m.name + "->" + inner.path;
                    leaf.type = inner.type; // the leaf member's storage, never the outer member's
                    leaf.array = inner.array || m.arrayLength > 0;
                    leaf.count = inner.count * elements;
                    appendRepeated(leaf.numbers, inner.numbers, elements);
                    appendRepeated(leaf.strings, inner.strings, elements);
                    t.leaves.push_back(std::move(leaf));
                }
            }
        }
    }

    CSourceLocation memberPlace(const CStructType &t, const SMemberDecl &m) {
        return m.where.file.empty() && m.where.line == 0 ? t.where : m.where;
    }

} // namespace

CStructRegistry::CStructRegistry() {
    scopes_.emplace_back();
}

CStructRegistry::~CStructRegistry() = default;

void CStructRegistry::pushScope() {
    scopes_.emplace_back();
}

void CStructRegistry::popScope() {
    if (scopes_.size() > 1)
        scopes_.pop_back();
}

size_t CStructRegistry::size() const {
    size_t n = 0;
    for (const auto &scope : scopes_)
        n += scope.size();
    return n;
}

CStructType *CStructRegistry::open(const std::string &name, const CSourceLocation &where) {
    owned_.push_back(std::make_unique<CStructType>());
    CStructType *t = owned_.back().get();
    t->name = name;
    t->where = where;
    t->scope = scopeDepth();
    auto &scope = scopes_.back();
    if (scope.find(name) == scope.end())
        scope[name] = t; // its own name is visible in its body; a repeat is judged at finish() and is not
    return t;
}

const CStructType *CStructRegistry::lookup(const std::string &name) const {
    for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope) {
        auto it = scope->find(name);
        if (it != scope->end())
            return it->second;
    }
    return nullptr;
}

bool CStructRegistry::identical(const CStructType &a, const CStructType &b) {
    if (a.members.size() != b.members.size())
        return false;
    for (size_t i = 0; i < a.members.size(); ++i) {
        const SMemberDecl &x = a.members[i], &y = b.members[i];
        if (x.name != y.name || x.type != y.type || x.structType != y.structType || x.arrayLength != y.arrayLength || !(x.defaults == y.defaults))
            return false;
    }
    return true;
}

const CStructType *CStructRegistry::finish(CScriptContext &ctx, CStructType *pending) {
    auto &scope = scopes_.back();
    auto found = scope.find(pending->name);
    CStructType *existing = (found != scope.end() && found->second != pending) ? found->second : nullptr;

    // a repeat of a broken definition is ignored: its problems were reported with the first one
    if (existing != nullptr && existing->broken)
        return existing;

    bool problem = false;

    // the one cycle that can be written: a member (or an array of it) of the type being defined
    for (const SMemberDecl &m : pending->members) {
        if (m.structType == pending) {
            ctx.errorAt(pending->where, "struct \"%s\" contains itself: %s->%s (%s)\n", pending->name.c_str(), pending->name.c_str(), m.name.c_str(), pending->name.c_str());
            problem = true;
            break;
        }
    }

    // a member of a basic type needs a default; a member of a struct type takes its type's
    for (const SMemberDecl &m : pending->members) {
        if (m.structType == nullptr && m.defaults.numbers.empty() && m.defaults.strings.empty()) {
            ctx.errorAt(memberPlace(*pending, m), "struct member \"%s\" needs a default value\n", m.name.c_str());
            problem = true;
        }
    }

    // naming a broken struct breaks this one, with no second report
    bool inherited = false;
    for (const SMemberDecl &m : pending->members)
        if (m.structType != nullptr && m.structType != pending && m.structType->broken)
            inherited = true;

    if (existing != nullptr) {
        if (problem || inherited)
            return existing;
        if (!identical(*existing, *pending))
            ctx.errorAt(pending->where, "struct \"%s\" is already defined differently at %s(%d)\n", pending->name.c_str(), existing->where.file.c_str(), existing->where.line);
        return existing; // an identical repeat is ignored; the first definition stays in both cases
    }

    if (problem || inherited) {
        pending->broken = true;
        pending->leaves.clear();
        return pending;
    }
    computeLeaves(*pending);
    return pending;
}

CStructVariable *CStructRegistry::adopt(std::unique_ptr<CStructVariable> variable) {
    aggregates_.push_back(std::move(variable));
    return aggregates_.back().get();
}

CStructVariable::CStructVariable(const char *name, const CStructType *aggregateType, EArrayShape arrayShape, int arrayLength)
    : CVariable(name, SLC_STRUCT | (arrayShape == EArrayShape::None ? 0 : SLC_ARRAY), arrayShape == EArrayShape::Fixed ? arrayLength : 1), shape(arrayShape), length(arrayShape == EArrayShape::Fixed ? arrayLength : 0) {
    structType = aggregateType;
}

std::string leafCodeBase(const std::string &variableName, int leafNumber) {
    return variableName.substr(0, 40) + "_" + std::to_string(leafNumber);
}

CStructVariable *declareStructVariable(CScriptContext &ctx, const std::string &name, const CStructType &type, EArrayShape shape, int length) {
    auto aggregate = std::make_unique<CStructVariable>(name.c_str(), &type, shape, length);
    const int copies = shape == EArrayShape::Fixed ? std::max(1, length) : 1;
    int number = 0;
    for (const SLeaf &leaf : type.leaves) {
        ++number;
        const std::string spelling = name + "->" + leaf.path;
        const bool array = leaf.array || shape != EArrayShape::None;
        const int type_ = (leaf.type & ~SLC_VARYING) | (array ? SLC_ARRAY : 0); // SLC_VARYING is a parse-time marker only
        CVariable *v = ctx.newVariable(spelling.c_str(), type_, leaf.count * copies);
        if (v->codeBase != nullptr)
            free(v->codeBase);
        v->codeBase = strdup(leafCodeBase(name, number).c_str());
        aggregate->leafVariables.push_back(v);
        aggregate->leafSpellings.push_back(spelling);
    }
    return ctx.structTypes->adopt(std::move(aggregate));
}
