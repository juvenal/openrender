/**
 * Project: openRender
 *
 * File: structs.cpp
 *
 * Description:
 *   The registry of struct types, the identity and recursion checks, the leaf lists and the aggregate symbol (spec 044, Phase 2), and what the grammar
 *   and the scanner call to define a type, declare a variable and use a struct value (Phase 6). See structs.h.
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
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>

#include "arrays.h"
#include "opcodes.h"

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

    bool problem = pending->broken; // an error of a member was reported by the grammar

    // a type with no member, and a name given to two members
    if (pending->members.empty()) {
        ctx.errorAt(pending->where, "struct \"%s\" has no member\n", pending->name.c_str());
        problem = true;
    }
    for (size_t i = 0; i < pending->members.size(); ++i) {
        for (size_t j = 0; j < i; ++j) {
            if (pending->members[j].name == pending->members[i].name) {
                ctx.errorAt(memberPlace(*pending, pending->members[i]), "struct \"%s\" has two members named \"%s\"\n", pending->name.c_str(), pending->members[i].name.c_str());
                problem = true;
                break;
            }
        }
    }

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
        if (!pending->broken && m.structType == nullptr && m.defaults.numbers.empty() && m.defaults.strings.empty()) {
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

namespace {

    // For each leaf of `t`, in the order of `t.leaves`: does its path go through a member that is an array of structs? (Phase 8)
    void leavesThroughArrays(const CStructType &t, std::vector<bool> &out) {
        for (const SMemberDecl &m : t.members) {
            if (m.structType == nullptr) {
                out.push_back(false);
                continue;
            }
            std::vector<bool> inner;
            leavesThroughArrays(*m.structType, inner);
            for (bool b : inner)
                out.push_back(b || m.arrayLength > 0);
        }
    }

} // namespace

CStructVariable *declareStructVariable(CScriptContext &ctx, const std::string &name, const CStructType &type, EArrayShape shape, int length, bool externFlag) {
    auto aggregate = std::make_unique<CStructVariable>(name.c_str(), &type, shape, length);
    if (externFlag)
        aggregate->type |= SLC_EXTERN;
    const int copies = shape == EArrayShape::Fixed ? std::max(1, length) : 1;
    std::vector<bool> throughArray;
    leavesThroughArrays(type, throughArray);
    int number = 0;
    for (const SLeaf &leaf : type.leaves) {
        ++number;
        const std::string spelling = name + "->" + leaf.path;
        // A leaf of an array of structs holds every element: `a->x` written in a source must not find it (it is an error, "needs a struct"), so its own symbol is
        // not the spelling a path would give
        const bool inArray = shape != EArrayShape::None || ((size_t)number <= throughArray.size() && throughArray[(size_t)number - 1]);
        const std::string symbol = inArray ? name + "[]->" + leaf.path : spelling;
        const bool array = leaf.array || shape != EArrayShape::None;
        const int type_ = (leaf.type & ~SLC_VARYING) | (array ? SLC_ARRAY : 0) | (externFlag ? SLC_EXTERN : 0); // SLC_VARYING is a parse-time marker only
        // a resizable aggregate (Phase 11): every leaf is a resizable array whose element is the member's own items (its header says how many); its length is run-time
        const bool resizable = shape == EArrayShape::Resizable && !externFlag;
        CVariable *v = ctx.newVariable(symbol.c_str(), type_, resizable ? 1 : leaf.count * copies);
        v->resizable = resizable;
        if (v->codeBase != nullptr)
            free(v->codeBase);
        v->codeBase = strdup(leafCodeBase(name, number).c_str());
        v->leafOfStruct = &type;
        v->leafIndex = number - 1;
        v->declaredAt = ctx.currentLocation();
        aggregate->leafVariables.push_back(v);
        aggregate->leafSpellings.push_back(spelling);
    }
    CStructVariable *result = ctx.structTypes->adopt(std::move(aggregate));
    if (ctx.lastFunction != nullptr)
        ctx.lastFunction->aggregates.push_back(result);
    return result;
}

///////////////////////////////////////////////////////////////////////
// Phase 6: struct values, definitions, declarations, constructors, assignment and comparison (spec 044, language.md sections 2 to 4)
//
// A struct has no storage of its own, so every use is lowered, at the place the parser reads it, to the statements the compiler already has: one
// assignment (CAssignmentExpression), array initialiser (CArrayMove) or array copy per leaf, one comparison per leaf joined by `and` (`or` for `!=`).
// No opcode and no instruction of the object names a struct.

namespace {

    bool isNullExpression(const CExpression *e) {
        return dynamic_cast<const CNullExpression *>(e) != nullptr;
    }

    const char *valueTypeName(int type) {
        return arrayElementTypeName(type);
    }

    CExpression *chain(CExpression *a, CExpression *b) {
        if (a == nullptr)
            return b;
        if (b == nullptr)
            return a;
        return new CTwoExpressions(a, b);
    }

    CStructVariable *asAggregate(CVariable *v) {
        return (v != nullptr && (v->type & SLC_STRUCT)) ? static_cast<CStructVariable *>(v) : nullptr;
    }

    // The leaves of one member, in the leaves of its struct type: a member of a struct type has the leaves of that type
    struct SRange {
            const SMemberDecl *member;
            size_t first;
            size_t count;
    };

    std::vector<SRange> rangesOf(const CStructType &t) {
        std::vector<SRange> ranges;
        size_t at = 0;
        for (const SMemberDecl &m : t.members) {
            const size_t n = m.structType != nullptr ? m.structType->leaves.size() : 1;
            ranges.push_back({&m, at, n});
            at += n;
        }
        return ranges;
    }

    // A statement-level sequence: run `pre`, then give the value of `value`
    class CSequenceExpression : public CExpression {
        public:
            CSequenceExpression(CExpression *p, CExpression *v) : CExpression(v->type), pre(p), value(v) { structType = v->structType; }
            ~CSequenceExpression() override {
                delete pre;
                delete value;
            }
            void getCode(FILE *out, CVariable *dest) override {
                pre->getCode(out, nullptr);
                value->getCode(out, dest);
            }
            CExpression *pre, *value;
    };

    // The variable of that name that is visible now (what CScriptContext::getVariable finds before it looks at struct paths)
    CVariable *findVisible(CScriptContext &ctx, const char *name) {
        CVariable *v = ctx.lastFunction != nullptr ? ctx.lastFunction->getVariable(name) : nullptr;
        if (v == nullptr && ctx.globalVariables != nullptr) {
            for (int i = ctx.globalVariables->numItems - 1; i >= 0; --i)
                if (strcmp(ctx.globalVariables->array[i]->symbolName, name) == 0) {
                    v = ctx.globalVariables->array[i];
                    break;
                }
        }
        if (v == nullptr && ctx.rootFunction != nullptr)
            v = ctx.rootFunction->getVariable(name);
        return v;
    }

    bool userFunctionNamed(const char *name) {
        for (CFunction *f = rslo->lastFunction; f != nullptr; f = f->parent) {
            for (int i = 0; i < f->functions->numItems; ++i) {
                CFunction *g = (*f->functions)[i];
                if (g != nullptr && strcmp(g->symbolName, name) == 0 && strcmp(name, constantBlockName) != 0 && strcmp(name, constantLoopName) != 0)
                    return true;
            }
        }
        return false;
    }

    // ---- constant defaults

    struct SConst {
            enum { None,
                   Float,
                   Vector,
                   Matrix,
                   String } kind = None;
            std::vector<float> n;
            std::string s;
    };

    bool constScalar(CExpression *e, float &out);

    bool constEval(CExpression *e, SConst &out) {
        if (auto *c = dynamic_cast<CConstantTerminalExpression *>(e)) {
            const char *text = c->constant;
            if (text != nullptr && text[0] == '"') {
                const size_t len = strlen(text);
                out.kind = SConst::String;
                out.s = std::string(text + 1, len >= 2 ? len - 2 : 0);
                return true;
            }
            out.kind = SConst::Float;
            out.n = {(float)atof(text)};
            return true;
        }
        if (auto *v = dynamic_cast<CVectorExpression *>(e)) {
            float x, y, z;
            if (!constScalar(v->x, x) || !constScalar(v->y, y) || !constScalar(v->z, z))
                return false;
            out.kind = SConst::Vector;
            out.n = {x, y, z};
            return true;
        }
        if (auto *m = dynamic_cast<CMatrixExpression *>(e)) {
            out.kind = SConst::Matrix;
            out.n.clear();
            for (int i = 0; i < 16; ++i) {
                float f;
                if (!constScalar(m->elements[i], f))
                    return false;
                out.n.push_back(f);
            }
            return true;
        }
        if (auto *u = dynamic_cast<CUnaryExpression *>(e)) {
            SConst inner;
            if (!constEval(u->first, inner))
                return false;
            if (u->opcode == opcodeNegFloat && inner.kind == SConst::Float) {
                out.kind = SConst::Float;
                out.n = {-inner.n[0]};
                return true;
            }
            if (u->opcode == opcodeNegVector && inner.kind == SConst::Vector) {
                out = inner;
                for (float &f : out.n)
                    f = -f;
                return true;
            }
            if (u->opcode == opcodeVectorFromFloat && inner.kind == SConst::Float) {
                out.kind = SConst::Vector;
                out.n = {inner.n[0], inner.n[0], inner.n[0]};
                return true;
            }
            if (u->opcode == opcodeMatrixFromFloat && inner.kind == SConst::Float) {
                out.kind = SConst::Matrix;
                out.n.assign(16, 0.0f);
                for (int i = 0; i < 4; ++i)
                    out.n[(size_t)i * 5] = inner.n[0];
                return true;
            }
            return false;
        }
        if (auto *b = dynamic_cast<CBinaryExpression *>(e)) {
            SConst l, r;
            if (!constEval(b->first, l) || !constEval(b->second, r))
                return false;
            int op = -1;
            if (b->opcode == opcodeAddFloatFloat || b->opcode == opcodeAddVectorVector)
                op = 0;
            else if (b->opcode == opcodeSubFloatFloat || b->opcode == opcodeSubVectorVector)
                op = 1;
            else if (b->opcode == opcodeMulFloatFloat)
                op = 2;
            else if (b->opcode == opcodeDivFloatFloat || b->opcode == opcodeDivVectorVector)
                op = 3;
            if (op < 0 || l.kind != r.kind || (l.kind != SConst::Float && l.kind != SConst::Vector))
                return false;
            out.kind = l.kind;
            out.n.resize(l.n.size());
            for (size_t i = 0; i < l.n.size(); ++i)
                out.n[i] = op == 0 ? l.n[i] + r.n[i] : op == 1 ? l.n[i] - r.n[i]
                                                     : op == 2 ? l.n[i] * r.n[i]
                                                               : l.n[i] / r.n[i];
            return true;
        }
        char text[256];
        if (e->value(text) != 0) { // a conversion of constants that has a spelling of its own
            if (text[0] == '"') {
                const size_t len = strlen(text);
                out.kind = SConst::String;
                out.s = std::string(text + 1, len >= 2 ? len - 2 : 0);
                return true;
            }
            if (text[0] != '[' && text[0] != ' ') {
                out.kind = SConst::Float;
                out.n = {(float)atof(text)};
                return true;
            }
        }
        return false;
    }

    bool constScalar(CExpression *e, float &out) {
        SConst c;
        if (!constEval(e, c) || c.kind != SConst::Float)
            return false;
        out = c.n[0];
        return true;
    }

    // One item of the default of a member of that basic type (the storage is not part of it): false when the value is not of that type
    bool convertDefault(int basicType, const SConst &c, std::vector<float> &numbers, std::vector<std::string> &strings) {
        if (basicType & SLC_STRING) {
            if (c.kind != SConst::String)
                return false;
            strings.push_back(c.s);
            return true;
        }
        if (basicType & SLC_VECTOR) {
            if (c.kind == SConst::Vector)
                numbers.insert(numbers.end(), c.n.begin(), c.n.end());
            else if (c.kind == SConst::Float)
                numbers.insert(numbers.end(), {c.n[0], c.n[0], c.n[0]});
            else
                return false;
            return true;
        }
        if (basicType & SLC_MATRIX) {
            if (c.kind == SConst::Matrix)
                numbers.insert(numbers.end(), c.n.begin(), c.n.end());
            else if (c.kind == SConst::Float) {
                std::vector<float> m(16, 0.0f);
                for (int i = 0; i < 4; ++i)
                    m[(size_t)i * 5] = c.n[0];
                numbers.insert(numbers.end(), m.begin(), m.end());
            }
            else
                return false;
            return true;
        }
        if (c.kind != SConst::Float)
            return false;
        numbers.push_back(c.n[0]);
        return true;
    }

    // ---- code of a leaf's default

    std::string formatFloat(float f) {
        char b[64];
        snprintf(b, sizeof(b), "%.9g", f);
        return b;
    }

    CExpression *constFloat(float f) {
        return new CConstantTerminalExpression(SLC_FLOAT, strdup(formatFloat(f).c_str()));
    }

    CExpression *constItem(int type, const std::vector<float> &n, size_t at, const std::vector<std::string> &s, size_t index) {
        if (type & SLC_STRING) {
            const std::string q = "\"" + (index < s.size() ? s[index] : std::string()) + "\"";
            return new CConstantTerminalExpression(SLC_STRING, strdup(q.c_str()));
        }
        auto at_ = [&](size_t i) { return at + i < n.size() ? n[at + i] : 0.0f; };
        if (type & SLC_VECTOR)
            return new CVectorExpression(constFloat(at_(0)), constFloat(at_(1)), constFloat(at_(2)));
        if (type & SLC_MATRIX) {
            CExpression *e[16];
            for (size_t i = 0; i < 16; ++i)
                e[i] = constFloat(at_(i));
            return new CMatrixExpression(e);
        }
        return constFloat(at_(0));
    }

    int componentsOfLeaf(int type) {
        return (type & SLC_VECTOR) ? 3 : ((type & SLC_MATRIX) ? 16 : 1);
    }

    CExpression *leafDefault(CVariable *v, const SLeaf &leaf) {
        const int comps = componentsOfLeaf(v->type);
        if (v->type & SLC_ARRAY) {
            CList<CExpression *> *list = new CList<CExpression *>;
            // the leaf of an array of structs holds every element: the member's own default repeats for each
            const int per = std::max(1, leaf.count);
            for (int i = v->numItems - 1; i >= 0; --i)
                list->push(constItem(v->type, leaf.numbers, (size_t)(i % per) * comps, leaf.strings, (size_t)(i % per)));
            CExpression *e = new CArrayMove(v, list);
            delete list;
            return e;
        }
        return new CAssignmentExpression(v, constItem(v->type, leaf.numbers, 0, leaf.strings, 0));
    }

    CExpression *lowerDefaults(const CStructType &t, const std::vector<CVariable *> &dst, size_t first, size_t count) {
        CExpression *code = nullptr;
        for (size_t i = first; i < first + count && i < dst.size() && i < t.leaves.size(); ++i)
            code = chain(code, leafDefault(dst[i], t.leaves[i]));
        return code;
    }

    // ---- assignment

    CExpression *assignLeaf(CVariable *dst, CExpression *value, bool quiet = false) {
        if (isNullExpression(value))
            return value;
        if (isStructValue(value)) {
            rslo->error("cannot assign a struct to \"%s\"\n", dst->symbolName);
            delete value;
            return new CNullExpression;
        }
        if (dst->type & SLC_ARRAY) {
            CExpression *copy = makeArrayAssignment(dst, value, quiet);
            if (copy == nullptr) {
                rslo->error("cannot assign %s to the array \"%s\"\n", valueTypeName(value->type), dst->symbolName);
                delete value;
                return new CNullExpression;
            }
            return copy;
        }
        if ((dst->type & SLC_UNIFORM) && !(value->type & SLC_UNIFORM)) {
            rslo->error("Can not assign to uniform variable %s\n", dst->symbolName);
            delete value;
            return new CNullExpression;
        }
        return new CAssignmentExpression(dst, value);
    }

    // The code that makes `dst` (the leaves of a variable of type `t`) hold `value`. A constructor's values are taken (the pair's value is left null);
    // `temps` evaluates the values that are not constants into hidden variables first, because the target's own leaves may be among them
    CExpression *lowerValueInto(const CStructType &t, const std::vector<CVariable *> &dst, CStructValue *value, bool temps) {
        if (!value->constructor) {
            CExpression *code = value->pre; // the call a function's struct value comes from runs first
            value->pre = nullptr;
            for (size_t i = 0; i < dst.size() && i < value->leaves.size(); ++i)
                code = chain(code, assignLeaf(dst[i], new CTerminalExpression(value->leaves[i]), i > 0)); // the leaves of a whole array say one thing: the first reports
            return code;
        }

        CExpression *pre = nullptr, *body = nullptr;
        for (const SRange &r : rangesOf(t)) {
            CStructValue::SPair *pair = nullptr;
            for (CStructValue::SPair &p : value->pairs)
                if (p.member == r.member->name)
                    pair = &p;

            if (pair == nullptr || pair->value == nullptr) {
                body = chain(body, lowerDefaults(t, dst, r.first, r.count));
                continue;
            }

            CExpression *given = pair->value;
            pair->value = nullptr;

            if (r.member->structType != nullptr) {
                CStructValue *nested = dynamic_cast<CStructValue *>(given);
                if (nested == nullptr || nested->structType != r.member->structType) {
                    if (!isNullExpression(given))
                        rslo->error("cannot assign %s to member \"%s\" of struct \"%s\"\n", isStructValue(given) ? "another struct" : valueTypeName(given->type), r.member->name.c_str(), t.name.c_str());
                    delete given;
                    continue;
                }
                std::vector<CVariable *> slice(dst.begin() + (long)r.first, dst.begin() + (long)(r.first + r.count));
                body = chain(body, lowerValueInto(*r.member->structType, slice, nested, temps));
                delete nested;
                continue;
            }

            CVariable *leaf = dst[r.first];
            char text[256];
            if (temps && !isNullExpression(given) && !isStructValue(given) && !(leaf->type & SLC_ARRAY) && given->value(text) == 0) {
                char name[48];
                snprintf(name, sizeof(name), "__ctor%d", rslo->hiddenCounter++);
                CVariable *temp = rslo->newVariable(name, given->type & (SLC_TYPE_MASK | SLC_SUB_TYPE_MASK | SLC_UNIFORM), 1);
                pre = chain(pre, new CAssignmentExpression(temp, given));
                given = new CTerminalExpression(temp);
            }
            body = chain(body, assignLeaf(leaf, given));
        }
        return chain(pre, body);
    }

    CExpression *assignStruct(CVariable *target, CExpression *value, bool temps) {
        CStructVariable *tv = asAggregate(target);
        if (tv == nullptr || isNullExpression(value) || tv->structType->broken) {
            delete value;
            return new CNullExpression;
        }
        if (tv->type & SLC_RDONLY) { // a struct formal that is not `output`
            rslo->error("Can not assign to rdonly %s\n", target->symbolName);
            delete value;
            return new CNullExpression;
        }
        CStructValue *sv = dynamic_cast<CStructValue *>(value);
        if (sv == nullptr) {
            rslo->error("cannot assign %s to \"%s\" of type struct \"%s\"\n", valueTypeName(value->type), target->symbolName, tv->structType->name.c_str());
            delete value;
            return new CNullExpression;
        }
        if (sv->broken) {
            delete value;
            return new CNullExpression;
        }
        if (sv->structType != tv->structType) {
            rslo->error("cannot assign struct \"%s\" to \"%s\" of type struct \"%s\"\n", sv->structType->name.c_str(), target->symbolName, tv->structType->name.c_str());
            delete value;
            return new CNullExpression;
        }
        // Phase 8: a whole array of structs takes a whole array of the same type, and a struct takes a struct
        if ((tv->shape != EArrayShape::None) != sv->array) {
            if (tv->shape != EArrayShape::None)
                rslo->error("cannot assign struct \"%s\" to \"%s\" of type array of struct \"%s\"\n", sv->structType->name.c_str(), target->symbolName, tv->structType->name.c_str());
            else
                rslo->error("cannot assign an array of struct \"%s\" to \"%s\" of type struct \"%s\"\n", sv->structType->name.c_str(), target->symbolName, tv->structType->name.c_str());
            delete value;
            return new CNullExpression;
        }
        CExpression *code = lowerValueInto(*tv->structType, tv->leafVariables, sv, temps);
        delete value;
        return code != nullptr ? code : new CNullExpression;
    }

    // The leaves a struct value stands for, as variables: a constructor is evaluated into a hidden variable first (`pre` holds that code)
    std::vector<CVariable *> leavesOf(CStructValue *v, CExpression *&pre) {
        if (!v->constructor) {
            pre = chain(pre, v->pre);
            v->pre = nullptr;
            return v->leaves;
        }
        char name[48];
        snprintf(name, sizeof(name), "__ctor%d", rslo->hiddenCounter++);
        CStructVariable *agg = declareStructVariable(*rslo, name, *v->structType, EArrayShape::None, 0);
        pre = chain(pre, lowerValueInto(*v->structType, agg->leafVariables, v, false));
        return agg->leafVariables;
    }

    bool allUniform(const std::vector<CVariable *> &leaves) {
        for (CVariable *v : leaves)
            if (!(v->type & SLC_UNIFORM))
                return false;
        return true;
    }

    // ---- the registry's current definition

    CStructType *openDefinition() {
        return rslo->structTypes->openDefinitions.empty() ? nullptr : rslo->structTypes->openDefinitions.back();
    }

    std::vector<std::string> splitPath(const char *path) {
        std::vector<std::string> parts;
        std::string rest = path;
        size_t at;
        while ((at = rest.find("->")) != std::string::npos) {
            parts.push_back(rest.substr(0, at));
            rest = rest.substr(at + 2);
        }
        parts.push_back(rest);
        return parts;
    }

} // namespace

CStructValue::CStructValue(const CStructType *t, std::vector<CVariable *> sourceLeaves, std::string name)
    : CExpression(SLC_STRUCT | (allUniform(sourceLeaves) ? SLC_UNIFORM : 0)), spelling(std::move(name)), leaves(std::move(sourceLeaves)) {
    structType = t;
}

CStructValue::CStructValue(const CStructType *t, std::string name) : CExpression(SLC_STRUCT), spelling(std::move(name)) {
    structType = t;
    constructor = true;
    bool uniform = true;
    for (const SLeaf &leaf : t->leaves)
        uniform = uniform && (leaf.type & SLC_UNIFORM) != 0;
    if (uniform)
        type |= SLC_UNIFORM;
}

CStructValue::~CStructValue() {
    for (SPair &p : pairs)
        delete p.value;
    delete pre;
}

void CStructValue::getCode(FILE *, CVariable *) {
}


///////////////////////////////////////////////////////////////////////
// Phase 8: arrays of structs (spec 044, language.md sections 3.6 and 4, runtime-ops.md `chkindex`)
//
// `S a[N]` is one aggregate whose leaves are arrays: leaf k holds, for element i, its items at `i * count + m` (`count` the leaf's own items per element, 1 for a
// member that is not an array). An element is reached by an index that the compiler combines: `a[i]->b[j]` is item `chkindex(i, j, M)` of the leaf of `b`, a
// `chkload` or `chkstore` of the leaf at that index, so an index outside its own array is a read of 0 or a dropped write and never an element of a neighbour.
// A struct element (`a[i]`, `a[i]->t`) as a value is loaded, leaf by leaf, into hidden leaves that the statement then uses like the leaves of any struct
// variable; the index is evaluated once, into a hidden variable.

namespace {

    CExpression *constIndex(int k) {
        char text[16];
        snprintf(text, sizeof(text), "%d", k);
        return new CConstantTerminalExpression(SLC_FLOAT, strdup(text));
    }

    // The index as the source wrote it, for the name of an element in a message: a constant, a plain variable, or `...`
    std::string indexText(CExpression *e) {
        char text[256];
        if (e != nullptr && e->value(text) != 0)
            return text;
        if (e != nullptr) {
            const CVariable *v = e->getVariable();
            if (v != nullptr && v->symbolName != nullptr && strncmp(v->symbolName, "__", 2) != 0)
                return v->symbolName;
        }
        return "...";
    }

    // One element of an array of structs, or something inside one, found by walking `a[i]->m[j]->...`
    struct SElement {
            bool ok = false;
            const CStructType *type = nullptr; // the struct type reached; null at a member of a basic type
            std::vector<CVariable *> slice;    // its leaves (one leaf for a member of a basic type)
            CVariable *leaf = nullptr;         // the leaf of a member of a basic type
            std::vector<int> dims;             // the lengths of the arrays on the way: the aggregate's own, then the members' own
            size_t used = 0;                   // how many of them have an index
            CExpression *index = nullptr;      // owned: the combined index of the indices so far
            std::string spelling;              // `a[i]->k`
    };

    // `build` false: the type only. Nothing is reported, `first` and the indices of `steps` are not touched
    SElement walkElement(CVariable *root, const char *rootName, CExpression *first, CElementSteps *steps, bool build) {
        SElement p;
        p.index = build ? first : nullptr;
        auto fail = [&](const std::string &message) {
            if (build && !message.empty())
                rslo->error("%s\n", message.c_str());
            return p;
        };
        CStructVariable *agg = asAggregate(root);
        if (agg == nullptr) {
            if (steps != nullptr)
                return fail(std::string("\"->\" needs a struct: \"") + rootName + "\" is a " + valueTypeName(root->type));
            return fail("Can't index non array");
        }
        if (agg->shape == EArrayShape::None)
            return fail("Can't index non array");
        if (agg->structType->broken)
            return fail("");
        p.type = agg->structType;
        p.slice = agg->leafVariables;
        p.dims.push_back(agg->length);
        p.used = 1;
        p.spelling = std::string(rootName) + "[" + (build ? indexText(first) : std::string()) + "]";

        if (steps != nullptr) {
            for (CElementSteps::SItem &item : steps->items) {
                if (item.isIndex) {
                    if (p.used >= p.dims.size())
                        return fail("Can't index non array");
                    p.spelling += "[" + (build ? indexText(item.index) : std::string()) + "]";
                    if (build) {
                        p.index = new CChkIndexExpression(p.index, item.index, p.dims[p.used]);
                        item.index = nullptr;
                    }
                    ++p.used;
                    continue;
                }
                for (const std::string &name : splitPath(item.member.c_str())) {
                    if (p.used != p.dims.size())
                        return fail("\"->\" needs a struct: \"" + p.spelling + "\" is an array of structs");
                    if (p.type == nullptr)
                        return fail("\"->\" needs a struct: \"" + p.spelling + "\" is a " + valueTypeName(p.leaf->type));
                    const SRange *found = nullptr;
                    const std::vector<SRange> ranges = rangesOf(*p.type);
                    for (const SRange &r : ranges)
                        if (r.member->name == name)
                            found = &r;
                    if (found == nullptr)
                        return fail("struct \"" + p.type->name + "\" has no member \"" + name + "\"");
                    p.spelling += "->" + name;
                    if (found->member->structType != nullptr) {
                        p.slice = std::vector<CVariable *>(p.slice.begin() + (long)found->first, p.slice.begin() + (long)(found->first + found->count));
                        p.type = found->member->structType;
                    }
                    else {
                        p.leaf = p.slice[found->first];
                        p.slice = {p.leaf};
                        p.type = nullptr;
                    }
                    if (found->member->arrayLength > 0)
                        p.dims.push_back(found->member->arrayLength);
                }
            }
        }
        if (p.used != p.dims.size())
            return fail("a whole array cannot be used with \"->\": \"" + p.spelling + "\"");
        p.ok = true;
        return p;
    }

    CVariable *hiddenIndex(CExpression *index, CExpression *&assign) {
        char name[48];
        snprintf(name, sizeof(name), "__idx%d", rslo->hiddenCounter++);
        CVariable *v = rslo->newVariable(name, SLC_FLOAT | (index->type & SLC_UNIFORM), 1);
        assign = new CAssignmentExpression(v, index);
        return v;
    }

    // The stores of the leaves `src` (the leaves of a struct value of type `type`) into the element `index()` of the leaves `dst`: one store per leaf, one per
    // item of a member array. `indexUniform`: the index is the same for every point; a uniform member needs that and a uniform value
    CExpression *storeElementLeaves(const CStructType &type, const std::vector<CVariable *> &dst, const std::function<CExpression *()> &index, bool indexUniform, const std::vector<CVariable *> &src, const std::string &spelling) {
        CExpression *code = nullptr;
        for (size_t k = 0; k < type.leaves.size() && k < dst.size() && k < src.size(); ++k) {
            const SLeaf &leaf = type.leaves[k];
            CVariable *d = dst[k];
            CVariable *v = src[k];
            if ((d->type & SLC_UNIFORM) && (!indexUniform || !(v->type & SLC_UNIFORM))) {
                rslo->error("Can not assign to uniform variable %s->%s\n", spelling.c_str(), leaf.path.c_str());
                continue;
            }
            if (!leaf.array) {
                code = chain(code, new CArrayAssignmentExpression(d, index(), new CTerminalExpression(v)));
                continue;
            }
            for (int m = 0; m < leaf.count; ++m)
                code = chain(code, new CArrayAssignmentExpression(d, new CChkIndexExpression(index(), constIndex(m), leaf.count), new CArrayExpression(v, constIndex(m))));
        }
        return code;
    }

    // `a[i]` as a value: the leaves of the element are loaded into hidden ones (`pre`), and stored back by `makePost`
    CStructValue *loadElement(SElement &p) {
        CExpression *pre = nullptr;
        CVariable *idx = hiddenIndex(p.index, pre);
        p.index = nullptr;
        const bool idxUniform = (idx->type & SLC_UNIFORM) != 0;
        const int id = rslo->hiddenCounter++;
        std::vector<CVariable *> hidden;
        for (size_t k = 0; k < p.type->leaves.size() && k < p.slice.size(); ++k) {
            const SLeaf &leaf = p.type->leaves[k];
            CVariable *src = p.slice[k];
            char name[48];
            snprintf(name, sizeof(name), "__elem%d_%d", id, (int)k);
            const int t = (src->type & (SLC_TYPE_MASK | SLC_SUB_TYPE_MASK)) | (leaf.array ? SLC_ARRAY : 0) | (((src->type & SLC_UNIFORM) && idxUniform) ? SLC_UNIFORM : 0);
            CVariable *h = rslo->newVariable(name, t, leaf.count);
            hidden.push_back(h);
            if (!leaf.array) {
                pre = chain(pre, new CAssignmentExpression(h, new CArrayExpression(src, new CTerminalExpression(idx))));
                continue;
            }
            for (int m = 0; m < leaf.count; ++m)
                pre = chain(pre, new CArrayAssignmentExpression(h, constIndex(m), new CArrayExpression(src, new CChkIndexExpression(new CTerminalExpression(idx), constIndex(m), leaf.count))));
        }
        CStructValue *value = new CStructValue(p.type, hidden, p.spelling);
        value->broken = p.type->broken;
        value->pre = pre;
        const CStructType *type = p.type;
        const std::vector<CVariable *> slice = p.slice;
        const std::string spelling = p.spelling;
        value->makePost = [type, slice, spelling, idx, idxUniform, hidden]() {
            return storeElementLeaves(
                *type, slice, [idx]() { return (CExpression *)new CTerminalExpression(idx); }, idxUniform, hidden, spelling);
        };
        return value;
    }

    // `a[i] = value` for a struct element
    CExpression *storeStructElement(SElement &p, CExpression *value) {
        auto drop = [&]() {
            delete p.index;
            delete value;
            return (CExpression *)new CNullExpression;
        };
        if (isNullExpression(value) || p.type->broken)
            return drop();
        CStructValue *sv = dynamic_cast<CStructValue *>(value);
        if (sv == nullptr) {
            rslo->error("cannot assign %s to \"%s\" of type struct \"%s\"\n", valueTypeName(value->type), p.spelling.c_str(), p.type->name.c_str());
            return drop();
        }
        if (sv->broken)
            return drop();
        if (sv->array) {
            rslo->error("cannot assign an array of struct \"%s\" to \"%s\" of type struct \"%s\"\n", sv->structType->name.c_str(), p.spelling.c_str(), p.type->name.c_str());
            return drop();
        }
        if (sv->structType != p.type) {
            rslo->error("cannot assign struct \"%s\" to \"%s\" of type struct \"%s\"\n", sv->structType->name.c_str(), p.spelling.c_str(), p.type->name.c_str());
            return drop();
        }
        CExpression *code = nullptr;
        const std::vector<CVariable *> src = leavesOf(sv, code);
        CExpression *assign = nullptr;
        CVariable *idx = hiddenIndex(p.index, assign);
        p.index = nullptr;
        code = chain(code, assign);
        code = chain(code, storeElementLeaves(
                               *p.type, p.slice, [idx]() { return (CExpression *)new CTerminalExpression(idx); }, (idx->type & SLC_UNIFORM) != 0, src, p.spelling));
        delete sv;
        return code != nullptr ? code : new CNullExpression;
    }

    // The error of writing a varying value, or at a varying index, into a uniform member: `Can not assign to uniform variable a[i]->k`
    bool uniformWriteRefused(const SElement &p, const CExpression *value) {
        if ((p.leaf->type & SLC_UNIFORM) && (!(value->type & SLC_UNIFORM) || !(p.index->type & SLC_UNIFORM))) {
            rslo->error("Can not assign to uniform variable %s\n", p.spelling.c_str());
            return true;
        }
        return false;
    }

    CElementSteps *stepsOf(CExpression *e) {
        return dynamic_cast<CElementSteps *>(e);
    }

} // namespace

CElementSteps::~CElementSteps() {
    for (SItem &item : items)
        delete item.index;
}

CExpression *elementStepsMember(CExpression *steps, const char *member) {
    CElementSteps *list = steps != nullptr ? stepsOf(steps) : new CElementSteps;
    CElementSteps::SItem item;
    item.member = member;
    list->items.push_back(item);
    return list;
}

CExpression *elementStepsIndex(CExpression *steps, CExpression *index) {
    CElementSteps *list = steps != nullptr ? stepsOf(steps) : new CElementSteps;
    CElementSteps::SItem item;
    item.isIndex = true;
    item.index = index;
    list->items.push_back(item);
    return list;
}

int elementDesired(CVariable *root, const char *rootName, CExpression *steps) {
    SElement p = walkElement(root, rootName, nullptr, stepsOf(steps), false);
    if (!p.ok || p.type != nullptr)
        return SLC_NONE;
    return p.leaf->type;
}

CExpression *elementRead(CVariable *root, const char *rootName, CExpression *first, CExpression *steps) {
    CElementSteps *list = stepsOf(steps);
    SElement p = walkElement(root, rootName, first, list, true);
    delete list;
    if (!p.ok || (p.type != nullptr && p.type->broken)) {
        delete p.index;
        return new CNullExpression;
    }
    if (p.type == nullptr)
        return new CArrayExpression(p.leaf, p.index);
    return loadElement(p);
}

CExpression *elementAssign(CVariable *root, const char *rootName, CExpression *first, CExpression *steps, CExpression *value) {
    CElementSteps *list = stepsOf(steps);
    SElement p = walkElement(root, rootName, first, list, true);
    delete list;
    if (!p.ok) {
        delete p.index;
        delete value;
        return new CNullExpression;
    }
    if (p.type != nullptr)
        return storeStructElement(p, value);
    if (isNullExpression(value)) {
        delete p.index;
        return value;
    }
    if (isStructValue(value)) {
        rslo->error("cannot assign a struct to \"%s\"\n", p.spelling.c_str());
        delete p.index;
        delete value;
        return new CNullExpression;
    }
    if (uniformWriteRefused(p, value)) {
        delete p.index;
        delete value;
        return new CNullExpression;
    }
    return new CArrayAssignmentExpression(p.leaf, p.index, value);
}

CExpression *elementUpdate(CVariable *root, const char *rootName, CExpression *first, CExpression *steps, CExpression *value, const char *op, const char *opFloat, const char *opVector, const char *opMatrix) {
    CElementSteps *list = stepsOf(steps);
    SElement p = walkElement(root, rootName, first, list, true);
    delete list;
    if (!p.ok) {
        delete p.index;
        delete value;
        return new CNullExpression;
    }
    if (p.type != nullptr) {
        if (!p.type->broken)
            rslo->error("struct \"%s\" cannot be used with \"%s\"\n", p.type->name.c_str(), op);
        delete p.index;
        delete value;
        return new CNullExpression;
    }
    if (isNullExpression(value) || isStructValue(value) || uniformWriteRefused(p, value)) {
        if (isStructValue(value))
            rslo->error("cannot assign a struct to \"%s\"\n", p.spelling.c_str());
        delete p.index;
        delete value;
        return new CNullExpression;
    }
    return new CArrayUpdateExpression(p.leaf, p.index, value, opFloat, opVector, opMatrix);
}

bool isStructValue(const CExpression *e) {
    return dynamic_cast<const CStructValue *>(e) != nullptr;
}

bool nameIsFunction(const char *name, bool *userDefined) {
    const bool user = userFunctionNamed(name);
    if (userDefined != nullptr)
        *userDefined = user;
    if (user || isArrayBuiltinName(name))
        return true;
    if (rslo->builtinFunctions != nullptr)
        for (int i = 0; i < rslo->builtinFunctions->numItems; ++i)
            if (strcmp((*rslo->builtinFunctions)[i]->symbolName, name) == 0)
                return true;
    return false;
}

bool lexIsStructTypeName(const char *name) {
    if (rslo == nullptr || rslo->structTypes == nullptr || rslo->structTypes->lookup(name) == nullptr)
        return false;
    // a variable of the struct's name hides the type; the globals of the language (`L`, `N`, `P`) are not such a variable
    CVariable *hides = findVisible(*rslo, name);
    if (hides != nullptr && !(hides->type & SLC_GLOBAL))
        return false;
    return !userFunctionNamed(name);
}

// ---- the definition of a type

void structDefinitionBegin(const char *name) {
    rslo->layer1Used = true;

    bool user = false;
    if (nameIsFunction(name, &user))
        rslo->error("\"%s\" is already the name of a function\n", name);

    CStructType *t = rslo->structTypes->open(name, rslo->currentLocation());
    rslo->structTypes->openDefinitions.push_back(t);
}

void structDefinitionEnd() {
    CStructType *t = openDefinition();
    if (t == nullptr)
        return;
    rslo->structTypes->openDefinitions.pop_back();
    rslo->structTypes->finish(*rslo, t);
}

void structAddBasicMember(const char *name, int storage, int basicType, int arrayLength, CExpression *scalarDefault, CList<CExpression *> *listDefault) {
    CStructType *t = openDefinition();
    if (t == nullptr) {
        delete scalarDefault;
        delete listDefault;
        return;
    }

    SMemberDecl m = makeMember(name, basicType, storage == SLC_VARYING ? EMemberStorage::Varying : EMemberStorage::Uniform, 0, {}, rslo->currentLocation());
    const int basic = basicType & (SLC_TYPE_MASK);

    if (arrayLength < 0) {
        rslo->error("a struct member cannot be a resizable array: \"%s\"\n", name);
        t->broken = true;
        m.arrayLength = 0;
    }
    else {
        m.arrayLength = arrayLength;
    }

    // the items given: one expression for a member that is not an array, a list (last item first) for an array
    std::vector<CExpression *> items;
    if (scalarDefault != nullptr)
        items.push_back(scalarDefault);
    if (listDefault != nullptr) {
        for (int i = listDefault->numItems - 1; i >= 0; --i)
            items.push_back((*listDefault)[i]);
        listDefault->numItems = 0; // the expressions are held in `items` now
    }

    if (arrayLength >= 0 && !items.empty()) {
        const int wanted = arrayLength > 0 ? arrayLength : 1;
        if ((int)items.size() != wanted) {
            rslo->error("the default of struct member \"%s\" has %d values; it needs %d\n", name, (int)items.size(), wanted);
            t->broken = true;
        }
        else {
            bool constant = true, typed = true;
            SMemberDefault d;
            for (CExpression *e : items) {
                SConst c;
                if (!constEval(e, c)) {
                    constant = false;
                    break;
                }
                if (!convertDefault(basic, c, d.numbers, d.strings))
                    typed = false;
            }
            if (!constant) {
                rslo->error("the default of struct member \"%s\" must be a constant\n", name);
                t->broken = true;
            }
            else if (!typed) {
                rslo->error("the default of struct member \"%s\" is not of the type of the member\n", name);
                t->broken = true;
            }
            else
                m.defaults = std::move(d);
        }
    }

    for (CExpression *e : items)
        delete e;
    delete listDefault;

    t->members.push_back(std::move(m));
}

void structAddStructMember(const char *name, const char *typeName, int arrayLength, CExpression *defaultGiven) {
    CStructType *t = openDefinition();
    if (t == nullptr) {
        delete defaultGiven;
        return;
    }
    const CStructType *member = rslo->structTypes->lookup(typeName);

    if (defaultGiven != nullptr) {
        rslo->error("struct member \"%s\" takes its default from struct \"%s\"\n", name, typeName);
        t->broken = true;
        delete defaultGiven;
    }
    if (arrayLength < 0) {
        rslo->error("a struct member cannot be a resizable array: \"%s\"\n", name);
        t->broken = true;
        arrayLength = 0;
    }
    if (member == nullptr)
        return;
    t->members.push_back(makeStructMember(name, member, arrayLength, rslo->currentLocation()));
}

// ---- variables

static bool structDeclaredExtern = false;
static bool structDeclaredBadStorage = false;

// The head `[extern] [output] [uniform|varying] S` is shared by a declaration (`S a;`), a function that returns a struct (`S f(`) and a struct formal
// (`S p`): the grammar only tells which one at the identifier, so nothing is reported here
static bool structDeclaredChecked = true;

void structHeadBegin(int classes, const char *typeName) {
    CStructRegistry &reg = *rslo->structTypes;
    reg.declType = reg.lookup(typeName);
    reg.declClass = classes;
    reg.declared = nullptr;
    structDeclaredExtern = (classes & SLC_EXTERN) != 0;
    structDeclaredBadStorage = (classes & (SLC_UNIFORM | SLC_VARYING)) != 0;
    structDeclaredChecked = false;
    rslo->layer1Used = true;
}

// A struct has no storage of its own: the words uniform and varying belong to the members (data-model.md, S2)
static void structStorageError(const char *name) {
    rslo->error("a struct variable has no storage of its own: \"%s\" (declare the members \"varying\")\n", name);
}

static void structDeclareShaped(const char *name, EArrayShape shape, int length);

void structDeclareVariable(const char *name) {
    structDeclareShaped(name, EArrayShape::None, 0);
}

///////////////////////////////////////////////////////////////////////
// Phase 11: a resizable array of structs, and the six array builtins on an array of structs (language.md section 5, data-model.md "Resizable aggregates")
//
// Each leaf of `S a[]` is a resizable array whose element is the member's own items (the header's `items`): the aggregate's length is the length of every leaf, they are
// grown, shrunk, pushed and popped together, and every element the aggregate gains takes the struct's defaults (`raresizedef`, whose default is a hidden uniform variable
// that holds the leaf's default list). An item of a leaf is reached by its flat index `i * count + j`, as in a fixed array.

namespace {

    void emitText(FILE *out, const char *format, ...) {
        if (out == nullptr)
            return;
        va_list args;
        va_start(args, format);
        vfprintf(out, format, args);
        va_end(args);
    }

    // The opcode of an element family of a leaf's type: f, v, m or s
    const char *leafOpcode(int type, const char *f, const char *v, const char *m, const char *s) {
        if (type & SLC_FLOAT)
            return f;
        if (type & SLC_VECTOR)
            return v;
        if (type & SLC_MATRIX)
            return m;
        return s;
    }

    void deleteParameters(CList<CExpression *> *parameters) {
        for (int i = 0; i < parameters->numItems; i++)
            delete (*parameters)[i];
        delete parameters;
    }

    // The error of a length change (push, pop, resize, reserve) of an array of structs declared outside the varying region it is in (language.md section 7): the same
    // text as for any resizable array. False after the one error
    bool lengthChangeAllowed(const char *what, const CStructVariable *agg, const CSourceLocation &where, bool &reported) {
        if (agg->leafVariables.empty() || rslo->varyingDepth <= agg->leafVariables[0]->declDepth)
            return true;
        if (rslo->collectingVariables && !reported) {
            reported = true;
            rslo->errorAt(where, "\"%s\" on \"%s\" is under a varying condition; the length of an array is uniform (declare the loop counter or the condition \"uniform\")\n", what, agg->symbolName);
        }
        return false;
    }

    // One hidden uniform variable per leaf, filled with the leaf's default each time it is used
    struct SDefaultSlot {
            CVariable *variable;
            CExpression *init; // owned
    };

    std::vector<SDefaultSlot> makeDefaultSlots(const CStructVariable *agg) {
        std::vector<SDefaultSlot> slots;
        const CStructType &type = *agg->structType;
        for (size_t k = 0; k < type.leaves.size(); ++k) {
            const SLeaf &leaf = type.leaves[k];
            char name[48];
            snprintf(name, sizeof(name), "__def%d_%d", rslo->hiddenCounter++, (int)k);
            const int t = (leaf.type & ~SLC_VARYING) | SLC_UNIFORM | (leaf.array ? SLC_ARRAY : 0);
            CVariable *v = rslo->newVariable(name, t, std::max(1, leaf.count));
            slots.push_back({v, leafDefault(v, leaf)});
        }
        return slots;
    }

    // The declaration of a resizable aggregate, `reserve(a, n)` and `resize(a, n)` of one: the length operand is evaluated once and each leaf takes it
    class CStructArrayLength : public CExpression {
        public:
            enum class EKind { Declare,
                               Resize,
                               Reserve };

            CStructArrayLength(EKind k, CStructVariable *a, CExpression *len) : CExpression(SLC_NONE | SLC_UNIFORM), kind(k), agg(a), where(rslo->currentLocation()) {
                if (kind != EKind::Reserve)
                    slots = makeDefaultSlots(agg);
                if (len == nullptr)
                    return;
                if (kind != EKind::Declare) {
                    if (!(len->type & SLC_UNIFORM)) {
                        rslo->error("the length of \"%s\" must be uniform\n", agg->symbolName);
                        delete len;
                        return;
                    }
                    double v = 0;
                    if (kind == EKind::Resize && constantNumberOf(len, v) && std::floor(v) < 0)
                        rslo->error("the length %d given to \"resize\" is below 0\n", (int)std::floor(v));
                }
                length = getConversion(SLC_FLOAT | SLC_UNIFORM, len);
            }
            ~CStructArrayLength() override {
                delete length;
                for (SDefaultSlot &slot : slots)
                    delete slot.init;
            }

            void getCode(FILE *out, CVariable * /*dest*/) override {
                const CStructType &aggType = *agg->structType;
                if (kind == EKind::Declare) {
                    for (CVariable *leaf : agg->leafVariables)
                        leaf->declDepth = rslo->varyingDepth;
                    refuseLayer1InDefault(reportedDefault, where, "a resizable array");
                    for (size_t k = 0; k < agg->leafVariables.size() && k < aggType.leaves.size(); ++k)
                        emitText(out, "%s\t%s %d\n", opcodeRAReset, agg->leafVariables[k]->codeName(), std::max(1, aggType.leaves[k].count));
                }
                else {
                    refuseLayer1InDefault(reportedDefault, where, kind == EKind::Resize ? "\"resize\"" : "\"reserve\"");
                    if (!lengthChangeAllowed(kind == EKind::Resize ? "resize" : "reserve", agg, where, reported))
                        return;
                }
                if (length == nullptr)
                    return;
                CVariable *n = evaluateOperand(out, SLC_FLOAT | SLC_UNIFORM, length);
                for (size_t k = 0; k < agg->leafVariables.size(); ++k) {
                    CVariable *leaf = agg->leafVariables[k];
                    if (kind == EKind::Reserve) {
                        emitText(out, "%s\t%s %s\n", opcodeRAReserve, leaf->codeName(), n->codeName());
                        continue;
                    }
                    slots[k].init->getCode(out, nullptr);
                    emitText(out, "%s\t%s %s %s\n", leafOpcode(leaf->type, opcodeRAResizeDefF, opcodeRAResizeDefV, opcodeRAResizeDefM, opcodeRAResizeDefS), leaf->codeName(), n->codeName(), slots[k].variable->codeName());
                }
                if (n->type & SLC_LOCKED)
                    rslo->releaseRegister(n);
            }

            EKind kind;
            CStructVariable *agg;
            CExpression *length = nullptr;
            std::vector<SDefaultSlot> slots;
            CSourceLocation where;
            bool reported = false;
            bool reportedDefault = false;
    };

    // arraylength(a) and capacity(a) of an array of structs
    class CStructArrayQuery : public CExpression {
        public:
            CStructArrayQuery(const char *n, CStructVariable *a) : CExpression(SLC_FLOAT | SLC_UNIFORM), name(n), agg(a), where(rslo->currentLocation()) {}

            void getCode(FILE *out, CVariable *dest) override {
                refuseLayer1InDefault(reported, where, ("\"" + name + "\"").c_str());
                if (dest == nullptr) {
                    rslo->warning("Useless %s expression\n", name.c_str());
                    return;
                }
                if (agg->shape == EArrayShape::Resizable && !agg->leafVariables.empty())
                    emitText(out, "%s\t%s %s\n", name == "capacity" ? opcodeRACapacity : opcodeRALength, dest->codeName(), agg->leafVariables[0]->codeName());
                else
                    emitText(out, "%s\t%s %d\n", opcodeMoveFloatFloat, dest->codeName(), agg->length);
            }

            std::string name;
            CStructVariable *agg;
            CSourceLocation where;
            bool reported = false;
    };

    // An error for a uniform leaf given a varying value: false after it
    bool pushLeavesFit(const CStructVariable *agg, const std::vector<CVariable *> &src) {
        bool fits = true;
        for (size_t k = 0; k < agg->leafVariables.size() && k < src.size() && k < agg->structType->leaves.size(); ++k)
            if ((agg->leafVariables[k]->type & SLC_UNIFORM) && !(src[k]->type & SLC_UNIFORM)) {
                rslo->error("Can not assign to uniform variable %s[...]->%s\n", agg->symbolName, agg->structType->leaves[k].path.c_str());
                fits = false;
            }
        return fits;
    }

    // push(a, v), and one element of a list `S a[] = {...}`: one rapush per leaf, the value's leaves already evaluated (`pre` holds the code that does it)
    class CStructArrayPush : public CExpression {
        public:
            CStructArrayPush(CStructVariable *a, std::vector<CVariable *> s, bool region) : CExpression(SLC_NONE | SLC_UNIFORM), agg(a), src(std::move(s)), checkRegion(region), where(rslo->currentLocation()) {}

            void getCode(FILE *out, CVariable * /*dest*/) override {
                if (checkRegion) {
                    refuseLayer1InDefault(reportedDefault, where, "\"push\"");
                    if (!lengthChangeAllowed("push", agg, where, reported))
                        return;
                }
                for (size_t k = 0; k < agg->leafVariables.size() && k < src.size(); ++k) {
                    CVariable *leaf = agg->leafVariables[k];
                    emitText(out, "%s\t%s %s\n", leafOpcode(leaf->type, opcodeRAPushF, opcodeRAPushV, opcodeRAPushM, opcodeRAPushS), leaf->codeName(), src[k]->codeName());
                }
            }

            CStructVariable *agg;
            std::vector<CVariable *> src;
            bool checkRegion;
            CSourceLocation where;
            bool reported = false;
            bool reportedDefault = false;
    };

    // pop(a): one rapop per leaf, into the leaves of the value it gives
    class CStructArrayPop : public CExpression {
        public:
            CStructArrayPop(CStructVariable *a, std::vector<CVariable *> d) : CExpression(SLC_NONE | SLC_UNIFORM), agg(a), dst(std::move(d)), where(rslo->currentLocation()) {}

            void getCode(FILE *out, CVariable * /*dest*/) override {
                refuseLayer1InDefault(reportedDefault, where, "\"pop\"");
                if (!lengthChangeAllowed("pop", agg, where, reported))
                    return;
                for (size_t k = 0; k < agg->leafVariables.size() && k < dst.size(); ++k) {
                    CVariable *leaf = agg->leafVariables[k];
                    emitText(out, "%s\t%s %s\n", leafOpcode(leaf->type, opcodeRAPopF, opcodeRAPopV, opcodeRAPopM, opcodeRAPopS), dst[k]->codeName(), leaf->codeName());
                }
            }

            CStructVariable *agg;
            std::vector<CVariable *> dst;
            CSourceLocation where;
            bool reported = false;
            bool reportedDefault = false;
    };

    // The code of a declaration of a struct while the default of a shader parameter is computed is refused once (R19)
    class CStructDeclarationGuard : public CExpression {
        public:
            explicit CStructDeclarationGuard(CExpression *c) : CExpression(c->type), code(c), where(rslo->currentLocation()) { structType = c->structType; }
            ~CStructDeclarationGuard() override { delete code; }

            void getCode(FILE *out, CVariable *dest) override {
                refuseLayer1InDefault(reported, where, "a struct");
                code->getCode(out, dest);
            }

            CExpression *code;
            CSourceLocation where;
            bool reported = false;
    };

    CExpression *guardDeclaration(CExpression *code) {
        if (isNullExpression(code))
            return code;
        return new CStructDeclarationGuard(code);
    }

} // namespace

// `S a[N]`, `S a[]` and `S a[n]`: a constant length is the fixed array, anything else (or none) the resizable one (RSL 2.0)
CExpression *structDeclareArray(const char *name, CExpression *length) {
    CStructRegistry &reg = *rslo->structTypes;
    double v = 0;
    if (length != nullptr && !(length->type & SLC_FLOAT)) {
        rslo->error("Expecting a float argument\n");
        delete length;
        length = nullptr;
    }
    if (length != nullptr && constantNumberOf(length, v)) {
        delete length;
        int fixedLength = (int)(float)v;
        if (fixedLength < 1) {
            rslo->error("Array size for \"%s\" is invalid (%d)\n", name, fixedLength);
            fixedLength = 1;
        }
        structDeclareShaped(name, EArrayShape::Fixed, fixedLength);
        return nullptr;
    }
    if (length != nullptr && !(length->type & SLC_UNIFORM)) {
        rslo->error("the length of \"%s\" must be uniform\n", name);
        delete length;
        length = nullptr;
    }
    if (reg.declClass & SLC_EXTERN) { // an extern array of structs is not offered: the text an extern array with a computed length gets
        rslo->error("Expecting a simple float argument\n");
        delete length;
        structDeclareShaped(name, EArrayShape::Fixed, 1);
        return nullptr;
    }
    structDeclareShaped(name, EArrayShape::Resizable, 0);
    if (reg.declared == nullptr || reg.declared->structType->broken) {
        delete length;
        return nullptr;
    }
    return new CStructArrayLength(CStructArrayLength::EKind::Declare, reg.declared, length);
}

static void structDeclareShaped(const char *name, EArrayShape shape, int length) {
    CStructRegistry &reg = *rslo->structTypes;
    reg.declared = nullptr;
    if (!structDeclaredChecked) {
        structDeclaredChecked = true;
        if (reg.declClass & (SLC_OUTPUT | SLC_RDONLY))
            rslo->error("Invalid container class for local variables\n");
    }
    if (reg.declType == nullptr)
        return;

    if (structDeclaredBadStorage)
        structStorageError(name);

    // a name used twice in one scope
    CFunction *f = rslo->lastFunction;
    bool again = false;
    for (CVariable *v = f->variables->first(); v != nullptr; v = f->variables->next())
        again = again || strcmp(v->symbolName, name) == 0;
    for (CVariable *v : f->aggregates)
        again = again || strcmp(v->symbolName, name) == 0;
    for (CParameter *p = f->parameters->first(); p != nullptr; p = f->parameters->next())
        again = again || strcmp(p->symbolName, name) == 0;
    if (again)
        rslo->error("Variable \"%s\" is already defined\n", name);

    reg.declared = declareStructVariable(*rslo, name, *reg.declType, shape, length, structDeclaredExtern);
}

CExpression *structDefaultsOfDeclared() {
    CStructVariable *v = rslo->structTypes->declared;
    if (v == nullptr || structDeclaredExtern || v->structType->broken || v->shape == EArrayShape::Resizable)
        return new CNullExpression; // a resizable array starts empty: its declaration did it
    CExpression *code = lowerDefaults(*v->structType, v->leafVariables, 0, v->leafVariables.size());
    return code != nullptr ? guardDeclaration(code) : new CNullExpression;
}

CExpression *structInitializeDeclared(CExpression *value) {
    CStructVariable *v = rslo->structTypes->declared;
    if (v == nullptr) {
        delete value;
        return new CNullExpression;
    }
    if (structDeclaredExtern) {
        rslo->error("an extern variable cannot be initialised: \"%s\"\n", v->symbolName);
        delete value;
        return new CNullExpression;
    }
    CExpression *code = assignStruct(v, value, false);
    return v->shape == EArrayShape::Resizable ? code : guardDeclaration(code);
}

CExpression *structListInitializer(CList<CExpression *> *list) {
    CStructVariable *v = rslo->structTypes->declared;
    std::vector<CExpression *> items; // in the order written
    CExpression *e;
    while ((e = list->pop()) != nullptr)
        items.push_back(e);
    delete list;
    auto dropAll = [&]() {
        for (CExpression *item : items)
            delete item;
        return (CExpression *)new CNullExpression;
    };
    if (v == nullptr)
        return dropAll();
    if (v->shape == EArrayShape::None) {
        rslo->error("a struct variable cannot be initialised with a list: \"%s\"\n", v->symbolName);
        return dropAll();
    }
    if (structDeclaredExtern) {
        rslo->error("an extern variable cannot be initialised: \"%s\"\n", v->symbolName);
        return dropAll();
    }
    const bool resizable = v->shape == EArrayShape::Resizable;
    // Phase 8 (language.md 3.6): one call fills the whole array; otherwise exactly N calls of the array's own type. A resizable array takes the calls it is given, one element each
    bool good = resizable || items.size() == 1 || (int)items.size() == v->length;
    for (CExpression *item : items) {
        CStructValue *sv = dynamic_cast<CStructValue *>(item);
        good = good && sv != nullptr && sv->constructor && sv->structType == v->structType;
    }
    if (!good) {
        bool quiet = false; // an error already reported inside a call: no second one
        for (CExpression *item : items)
            quiet = quiet || isNullExpression(item) || (dynamic_cast<CStructValue *>(item) != nullptr && static_cast<CStructValue *>(item)->broken);
        if (!quiet) {
            if (resizable)
                rslo->error("the initialiser of \"%s\" needs calls of \"%s(...)\"\n", v->symbolName, v->structType->name.c_str());
            else
                rslo->error("the initialiser of \"%s\" needs 1 or %d calls of \"%s(...)\"\n", v->symbolName, v->length, v->structType->name.c_str());
        }
        return dropAll();
    }
    if (v->structType->broken)
        return dropAll();
    CExpression *code = nullptr;
    if (resizable) {
        // every call is one element, appended in the order written
        for (CExpression *item : items) {
            const std::vector<CVariable *> src = leavesOf(static_cast<CStructValue *>(item), code);
            if (pushLeavesFit(v, src))
                code = chain(code, new CStructArrayPush(v, src, false));
        }
        for (CExpression *item : items)
            delete item;
        return code != nullptr ? code : new CNullExpression;
    }
    std::vector<std::vector<CVariable *>> sources; // each call is evaluated once, into hidden variables
    for (CExpression *item : items) {
        CStructValue *sv = static_cast<CStructValue *>(item);
        sources.push_back(leavesOf(sv, code));
    }
    for (int k = 0; k < v->length; ++k) {
        const std::vector<CVariable *> &src = sources.size() == 1 ? sources[0] : sources[(size_t)k];
        code = chain(code, storeElementLeaves(*v->structType, v->leafVariables, [k]() { return constIndex(k); }, true, src, std::string(v->symbolName) + "[" + std::to_string(k) + "]"));
    }
    for (CExpression *item : items)
        delete item;
    return code != nullptr ? guardDeclaration(code) : new CNullExpression;
}

// The six builtins on a whole array of structs (see structs.h)
CExpression *makeStructArrayBuiltin(const char *name, CList<CExpression *> *parameters) {
    CStructValue *first = parameters->numItems > 0 ? dynamic_cast<CStructValue *>((*parameters)[0]) : nullptr;
    if (first == nullptr || first->aggregate == nullptr)
        return nullptr;
    rslo->layer1Used = true;
    CStructVariable *agg = first->aggregate;
    auto drop = [&]() {
        deleteParameters(parameters);
        return (CExpression *)new CNullExpression;
    };
    auto notFound = [&]() {
        rslo->error("Function \"%s\" is not found\n", name);
        return drop();
    };
    const bool query = strcmp(name, "arraylength") == 0 || strcmp(name, "capacity") == 0;
    const bool push = strcmp(name, "push") == 0;
    const bool pop = strcmp(name, "pop") == 0;
    if (query) {
        if (parameters->numItems != 1)
            return notFound();
        if (agg->structType->broken)
            return drop();
        CExpression *e = new CStructArrayQuery(name, agg);
        deleteParameters(parameters);
        return e;
    }
    if (agg->shape != EArrayShape::Resizable) {
        rslo->error("\"%s\" needs a resizable array; \"%s\" has the fixed length %d\n", name, agg->symbolName, agg->length);
        return drop();
    }
    if (parameters->numItems != (pop ? 1 : 2))
        return notFound();
    if (agg->structType->broken)
        return drop();

    if (pop) {
        const CStructType &type = *agg->structType;
        const int id = rslo->hiddenCounter++;
        std::vector<CVariable *> hidden;
        for (size_t k = 0; k < type.leaves.size() && k < agg->leafVariables.size(); ++k) {
            CVariable *src = agg->leafVariables[k];
            char hiddenName[48];
            snprintf(hiddenName, sizeof(hiddenName), "__pop%d_%d", id, (int)k);
            const int t = (src->type & (SLC_TYPE_MASK | SLC_SUB_TYPE_MASK | SLC_UNIFORM)) | (type.leaves[k].array ? SLC_ARRAY : 0);
            hidden.push_back(rslo->newVariable(hiddenName, t, std::max(1, type.leaves[k].count)));
        }
        CStructValue *value = new CStructValue(&type, hidden, std::string("pop(") + agg->symbolName + ")");
        value->pre = new CStructArrayPop(agg, hidden);
        deleteParameters(parameters);
        return value;
    }

    CExpression *arg = (*parameters)[1];
    (*parameters)[1] = nullptr;
    if (!push) {
        CExpression *result = new CStructArrayLength(strcmp(name, "resize") == 0 ? CStructArrayLength::EKind::Resize : CStructArrayLength::EKind::Reserve, agg, arg);
        deleteParameters(parameters);
        return result;
    }

    // push(a, v): the value is evaluated first (its leaves are hidden variables), then the array changes
    deleteParameters(parameters);
    const std::string spelling = std::string(agg->symbolName) + "[...]";
    auto dropArgument = [&]() {
        delete arg;
        return (CExpression *)new CNullExpression;
    };
    CStructValue *sv = dynamic_cast<CStructValue *>(arg);
    if (isNullExpression(arg) || (sv != nullptr && sv->broken))
        return dropArgument();
    if (sv == nullptr) {
        rslo->error("cannot assign %s to \"%s\" of type struct \"%s\"\n", valueTypeName(arg->type), spelling.c_str(), agg->structType->name.c_str());
        return dropArgument();
    }
    if (sv->array) {
        rslo->error("cannot assign an array of struct \"%s\" to \"%s\" of type struct \"%s\"\n", sv->structType->name.c_str(), spelling.c_str(), agg->structType->name.c_str());
        return dropArgument();
    }
    if (sv->structType != agg->structType) {
        rslo->error("cannot assign struct \"%s\" to \"%s\" of type struct \"%s\"\n", sv->structType->name.c_str(), spelling.c_str(), agg->structType->name.c_str());
        return dropArgument();
    }
    CExpression *code = nullptr;
    const std::vector<CVariable *> src = leavesOf(sv, code);
    delete sv;
    if (!pushLeavesFit(agg, src)) {
        delete code;
        return new CNullExpression;
    }
    return chain(code, new CStructArrayPush(agg, src, true));
}

// ---- values

CExpression *makeStructVariableValue(CVariable *aggregate) {
    CStructVariable *v = asAggregate(aggregate);
    CStructValue *value = new CStructValue(v->structType, v->leafVariables, v->symbolName);
    value->broken = v->structType->broken;
    value->array = v->shape != EArrayShape::None; // a whole array of structs (Phase 8)
    if (value->array)
        value->aggregate = v;
    return value;
}

CStructValue *makeStructConstructor(const char *typeName, CList<CExpression *> *arguments) {
    const CStructType *t = rslo->structTypes->lookup(typeName);
    CStructValue *value = new CStructValue(t, std::string(typeName) + "(...)");
    std::vector<CExpression *> args;
    for (int i = 0; i < arguments->numItems; ++i)
        args.push_back((*arguments)[i]);
    delete arguments;

    auto dropArguments = [&]() {
        for (CExpression *e : args)
            delete e;
        args.clear();
    };

    if (t->broken) { // reported with the definition
        value->broken = true;
        dropArguments();
        return value;
    }
    for (CExpression *e : args)
        if (isNullExpression(e)) { // an error inside an argument
            value->broken = true;
            dropArguments();
            return value;
        }

    const std::string who = std::string("\"") + typeName + "(...)\"";
    if (args.size() % 2 != 0) {
        rslo->error("%s takes pairs of a member name in quotes and a value\n", who.c_str());
        value->broken = true;
        dropArguments();
        return value;
    }
    for (size_t i = 0; i < args.size(); i += 2) {
        auto *name = dynamic_cast<CConstantTerminalExpression *>(args[i]);
        if (name == nullptr || !(name->type & SLC_STRING)) {
            rslo->error("%s takes pairs of a member name in quotes and a value\n", who.c_str());
            value->broken = true;
            dropArguments();
            return value;
        }
        const std::string text = name->constant;
        const std::string member = text.size() >= 2 ? text.substr(1, text.size() - 2) : std::string();

        bool known = false;
        for (const SMemberDecl &m : t->members)
            known = known || m.name == member;
        if (!known) {
            rslo->error("struct \"%s\" has no member \"%s\"\n", typeName, member.c_str());
            value->broken = true;
            continue;
        }
        bool twice = false;
        for (const CStructValue::SPair &p : value->pairs)
            twice = twice || p.member == member;
        if (twice) {
            rslo->error("member \"%s\" is given twice in \"%s(...)\"\n", member.c_str(), typeName);
            value->broken = true;
            continue;
        }
        CStructValue::SPair pair;
        pair.member = member;
        pair.value = args[i + 1];
        pair.where = rslo->currentLocation();
        args[i + 1] = nullptr;
        value->pairs.push_back(pair);
    }
    for (CExpression *e : args)
        delete e; // the names, and the values of a broken pair
    return value;
}

CExpression *makeStructMemberOfConstructor(CStructValue *constructor, const char *path) {
    if (constructor->broken) {
        delete constructor;
        return new CNullExpression;
    }
    CExpression *pre = nullptr;
    char name[48];
    snprintf(name, sizeof(name), "__ctor%d", rslo->hiddenCounter++);
    CStructVariable *agg = declareStructVariable(*rslo, name, *constructor->structType, EArrayShape::None, 0);
    pre = chain(pre, lowerValueInto(*constructor->structType, agg->leafVariables, constructor, false));
    delete constructor;

    const std::string spelled = std::string(name) + "->" + path;
    CVariable *target = rslo->getVariable(spelled.c_str());
    if (target == nullptr) {
        delete pre;
        return new CNullExpression;
    }
    CExpression *value = (target->type & SLC_STRUCT) ? static_cast<CExpression *>(static_cast<CStructValue *>(makeStructVariableValue(target))) : new CTerminalExpression(target);
    return new CSequenceExpression(pre != nullptr ? pre : new CNullExpression, value);
}

CExpression *makeStructAssignment(CVariable *target, CExpression *value) {
    return assignStruct(target, value, true);
}

CExpression *makeStructComparison(CExpression *a, CExpression *b, bool notEqual) {
    CStructValue *sa = dynamic_cast<CStructValue *>(a);
    CStructValue *sb = dynamic_cast<CStructValue *>(b);
    if (sa == nullptr && sb == nullptr)
        return nullptr;

    auto done = [&](CExpression *result) {
        delete a;
        delete b;
        return result;
    };
    // after an error the comparison is a constant, so that an `if` around it adds no second error
    auto failed = [&]() { return done(new CConstantTerminalExpression(SLC_FLOAT, strdup("0"))); };

    if (isNullExpression(a) || isNullExpression(b) || (sa != nullptr && sa->broken) || (sb != nullptr && sb->broken))
        return failed();

    if (sa == nullptr || sb == nullptr) {
        CStructValue *s = sa != nullptr ? sa : sb;
        CExpression *other = sa != nullptr ? b : a;
        rslo->error("cannot compare struct \"%s\" with %s\n", s->structType->name.c_str(), valueTypeName(other->type));
        return failed();
    }
    if (sa->structType != sb->structType) {
        rslo->error("cannot compare struct \"%s\" with struct \"%s\"\n", sa->structType->name.c_str(), sb->structType->name.c_str());
        return failed();
    }
    if (sa->array != sb->array) { // Phase 8: a whole array of structs is compared with a whole array
        auto describe = [](const CStructValue *v) { return std::string(v->array ? "an array of struct \"" : "struct \"") + v->structType->name + "\""; };
        rslo->error("cannot compare %s with %s\n", describe(sa).c_str(), describe(sb).c_str());
        return failed();
    }

    CExpression *pre = nullptr;
    const std::vector<CVariable *> la = leavesOf(sa, pre);
    const std::vector<CVariable *> lb = leavesOf(sb, pre);

    // one equality per leaf joined by `and`; `!=` is the negation of the joined result (the matrix has no working `mneql` and the array's own `!=` is that negation)
    CExpression *result = nullptr;
    for (size_t i = 0; i < la.size() && i < lb.size(); ++i) {
        CExpression *cmp;
        if (la[i]->type & SLC_ARRAY) {
            cmp = makeArrayComparison(new CTerminalExpression(la[i]), new CTerminalExpression(lb[i]), false);
            if (cmp == nullptr)
                cmp = new CNullExpression;
        }
        else {
            cmp = getOperation(new CTerminalExpression(la[i]), new CTerminalExpression(lb[i]), opcodeFloatEqual, opcodeVectorEqual, opcodeMatrixEqual, opcodeStringEqual, SLC_FLOAT);
        }
        result = result == nullptr ? cmp : getOperation(result, cmp, opcodeAnd, nullptr, nullptr, nullptr, 0);
    }
    if (result == nullptr)
        result = new CConstantTerminalExpression(SLC_FLOAT, strdup("1"));
    if (notEqual)
        result = getOperation(result, new CConstantTerminalExpression(SLC_FLOAT, strdup("0")), opcodeFloatEqual, nullptr, nullptr, nullptr, SLC_FLOAT);
    if (pre != nullptr)
        result = new CSequenceExpression(pre, result);
    return done(result);
}

bool refuseStructOperand(CExpression *a, CExpression *b, const char *op) {
    const CStructValue *s = dynamic_cast<const CStructValue *>(a);
    if (s == nullptr)
        s = dynamic_cast<const CStructValue *>(b);
    if (s == nullptr)
        return false;
    if (!s->broken)
        rslo->error("struct \"%s\" cannot be used with \"%s\"\n", s->structType->name.c_str(), op);
    return true;
}

CVariable *resolveStructPath(CScriptContext &ctx, const char *path) {
    const std::vector<std::string> parts = splitPath(path);
    CVariable *cur = findVisible(ctx, parts[0].c_str());
    if (cur == nullptr)
        return nullptr;

    auto poison = [&]() -> CVariable * {
        CVariable *v = ctx.newVariable(path, SLC_FLOAT | SLC_UNIFORM, 1);
        if (v->codeBase != nullptr)
            free(v->codeBase);
        v->codeBase = strdup("struct_error");
        return v;
    };

    std::string spelled = parts[0];
    for (size_t i = 1; i < parts.size(); ++i) {
        CStructVariable *agg = asAggregate(cur);
        if (agg == nullptr) {
            ctx.error("\"->\" needs a struct: \"%s\" is a %s\n", spelled.c_str(), valueTypeName(cur->type));
            return poison();
        }
        if (agg->shape != EArrayShape::None) { // Phase 8: the element comes first: `a[i]->x`
            ctx.error("\"->\" needs a struct: \"%s\" is an array of structs\n", spelled.c_str());
            return poison();
        }
        const CStructType *t = agg->structType;
        if (t->broken)
            return poison();
        const std::vector<SRange> ranges = rangesOf(*t);
        const SRange *found = nullptr;
        for (const SRange &r : ranges)
            if (r.member->name == parts[i])
                found = &r;
        if (found == nullptr) {
            ctx.error("struct \"%s\" has no member \"%s\"\n", t->name.c_str(), parts[i].c_str());
            return poison();
        }
        spelled += "->" + parts[i];
        if (found->member->structType != nullptr) {
            const int elements = found->member->arrayLength; // a member that is an array of structs: a view that is an array (Phase 8)
            auto view = std::make_unique<CStructVariable>(spelled.c_str(), found->member->structType, elements > 0 ? EArrayShape::Fixed : EArrayShape::None, elements > 0 ? elements : 0);
            for (size_t k = 0; k < found->count && found->first + k < agg->leafVariables.size(); ++k)
                view->leafVariables.push_back(agg->leafVariables[found->first + k]);
            cur = ctx.structTypes->adopt(std::move(view));
        }
        else
            cur = agg->leafVariables[found->first];
    }
    return cur;
}

// An extern leaf is found by its spelling in the function that called; it is a leaf of the same struct type in that function or an error
// (language.md section 4). Returns true when the leaf is dealt with (resolved, or reported once for its aggregate)
bool externStructLeaf(CVariable *leaf) {
    if (leaf->leafOfStruct == nullptr)
        return false;
    const std::string spelling = leaf->symbolName;
    const std::string base = spelling.substr(0, spelling.find("->"));

    for (CFunction *f = rslo->runtimeFunctionStack->last(); f != nullptr; f = rslo->runtimeFunctionStack->prev()) {
        CVariable *found = f->getVariable(base.c_str(), TRUE);
        if (found == nullptr || (found->type & SLC_GLOBAL)) // a global of the language (`s`, `t`, `P`) is not the caller's variable
            continue;
        CStructVariable *agg = asAggregate(found);
        if (agg != nullptr && agg->structType == leaf->leafOfStruct)
            return false; // the ordinary lookup by spelling finds its leaf
        if (leaf->leafIndex == 0)
            rslo->errorAt(leaf->declaredAt, "extern \"%s\" is not a struct \"%s\" in the enclosing function\n", base.c_str(), leaf->leafOfStruct->name.c_str());
        if (leaf->cName != nullptr)
            free(leaf->cName);
        leaf->cName = strdup("extern_struct_error");
        return true;
    }
    if (leaf->leafIndex == 0)
        rslo->error("Extern variable \"%s\" is not found\n", base.c_str());
    if (leaf->cName != nullptr)
        free(leaf->cName);
    leaf->cName = strdup("extern_struct_error");
    return true;
}

///////////////////////////////////////////////////////////////////////
// Phase 7: functions (spec 044, language.md section 5, research.md R4)
//
// A struct formal is one entry in the function's parameters, marked SLC_STRUCT, that owns one formal per leaf member (spelled `p->a`, with the
// member's own storage: S2). Functions are inlined, so a call binds each of those to the leaf of its actual by reference (bindStructFormal): the leaves of
// the formal ARE the leaves of the actual, and a write to an `output` formal is a write to the caller's variable. A function that returns a struct has a
// return value of the same shape; the call lands in hidden variables of the caller that start at the type's defaults, and the value of the call is those.

namespace {

    // The formals of one leaf each, and the aggregate that names them. `readOnly` marks them SLC_RDONLY (a formal that is not `output`)
    CStructVariable *makeLeafParameters(CParameter *owner, const std::string &name, const CStructType &type, bool readOnly) {
        auto aggregate = std::make_unique<CStructVariable>(name.c_str(), &type, EArrayShape::None, 0);
        if (readOnly)
            aggregate->type |= SLC_RDONLY;
        int number = 0;
        for (const SLeaf &leaf : type.leaves) {
            const std::string spelling = name + "->" + leaf.path;
            const int type_ = (leaf.type & ~SLC_VARYING) | (leaf.array ? SLC_ARRAY : 0) | (readOnly ? SLC_RDONLY : 0);
            CParameter *p = new CParameter(spelling.c_str(), type_, leaf.count);
            p->leafOfStruct = &type;
            p->leafIndex = number++;
            p->declaredAt = rslo->currentLocation();
            owner->structLeaves.push_back(p);
            aggregate->leafVariables.push_back(p);
            aggregate->leafSpellings.push_back(spelling);
        }
        CStructVariable *result = rslo->structTypes->adopt(std::move(aggregate));
        rslo->lastFunction->aggregates.push_back(result);
        return result;
    }

} // namespace

void structFunctionHeader(const char *name) {
    CStructRegistry &reg = *rslo->structTypes;
    const CStructType *type = reg.declType;
    const int classes = reg.declClass;
    structDeclaredChecked = true;

    CFunction *function = rslo->newFunction(name);
    if (rslo->languageLevel == SLC_LEVEL_RSL2 && reg.lookup(name) != nullptr)
        rslo->error("\"%s\" is already the name of a struct\n", name);
    if (classes & (SLC_OUTPUT | SLC_EXTERN | SLC_RDONLY))
        rslo->error("Invalid return type for function %s\n", name);
    if (classes & (SLC_UNIFORM | SLC_VARYING))
        structStorageError(name);

    CParameter *value = new CParameter(name, SLC_STRUCT, 1);
    value->structType = type;
    function->returnValue = value;
    if (type != nullptr)
        function->returnAggregate = makeLeafParameters(value, "__return", *type, false);
}

void structFormalDeclare(const char *name) {
    CStructRegistry &reg = *rslo->structTypes;
    const CStructType *type = reg.declType;
    const int classes = reg.declClass;
    structDeclaredChecked = true;

    if (classes & SLC_EXTERN)
        rslo->error("Invalid parameter type\n");
    if (classes & (SLC_UNIFORM | SLC_VARYING))
        structStorageError(name);
    if (type == nullptr)
        return;

    const bool output = (classes & SLC_OUTPUT) != 0;
    CParameter *entry = rslo->newParameter(name, SLC_STRUCT | (output ? 0 : SLC_RDONLY), 1);
    if (!(entry->type & SLC_STRUCT) || entry->structType != nullptr)
        return; // the same name twice: reported by newParameter
    entry->structType = type;
    (void)makeLeafParameters(entry, name, *type, !output);
}

CExpression *makeStructReturn(CFunction *function, CExpression *value) {
    function->returnValueGiven = TRUE;
    if (function->returnAggregate == nullptr) {
        delete value;
        return new CNullExpression;
    }
    return assignStruct(function->returnAggregate, value, false);
}

CExpression *prepareStructArgument(CExpression *argument, CExpression *&pre, CExpression *&post, const char *function, bool output) {
    CStructValue *sv = dynamic_cast<CStructValue *>(argument);
    if (sv == nullptr || sv->broken)
        return argument;
    if (sv->array) { // Phase 8: a whole array of structs is no argument
        rslo->error("a whole array cannot be used with \"%s\": \"%s\"\n", function, sv->spelling.c_str());
        sv->broken = true;
        return sv;
    }
    if (output && sv->makePost)
        post = sv->makePost(); // an element of an array of structs: the formal writes it, and the call stores it back
    std::vector<CVariable *> leaves = leavesOf(sv, pre);
    CStructValue *variable = new CStructValue(sv->structType, leaves, sv->spelling);
    delete sv;
    return variable;
}

void makeStructReturnTarget(const CStructType &type, std::vector<CVariable *> &leaves, CExpression *&defaults) {
    char name[48];
    snprintf(name, sizeof(name), "__ret%d", rslo->hiddenCounter++);
    CStructVariable *agg = declareStructVariable(*rslo, name, type, EArrayShape::None, 0);
    leaves = agg->leafVariables;
    defaults = type.broken ? nullptr : lowerDefaults(type, agg->leafVariables, 0, agg->leafVariables.size());
}

void bindStructFormal(CParameter *formal, CExpression *argument) {
    CStructValue *sv = dynamic_cast<CStructValue *>(argument);
    if (sv == nullptr)
        return;
    for (size_t i = 0; i < formal->structLeaves.size() && i < sv->leaves.size(); ++i)
        formal->structLeaves[i]->mapping = sv->leaves[i];
}

CExpression *makeStructCallValue(CExpression *call, const CStructType &type, const std::vector<CVariable *> &leaves, const char *name) {
    CStructValue *value = new CStructValue(&type, leaves, std::string(name) + "()");
    value->broken = type.broken;
    value->pre = call;
    return value;
}

CExpression *makeStructMemberOfCall(CExpression *expression, const char *member) {
    CStructValue *call = dynamic_cast<CStructValue *>(expression);
    if (call == nullptr) { // a call of a function that does not return a struct
        rslo->error("\"->\" needs a struct: \"%s\" is a %s\n", member, valueTypeName(expression->type));
        delete expression;
        return new CNullExpression;
    }
    if (call->broken) {
        delete call;
        return new CNullExpression;
    }
    const CStructType &t = *call->structType;
    const SRange *found = nullptr;
    const std::vector<SRange> ranges = rangesOf(t);
    for (const SRange &r : ranges)
        if (r.member->name == member)
            found = &r;
    if (found == nullptr) {
        rslo->error("struct \"%s\" has no member \"%s\"\n", t.name.c_str(), member);
        delete call;
        return new CNullExpression;
    }
    CExpression *pre = call->pre;
    call->pre = nullptr;
    CExpression *value;
    if (found->member->structType != nullptr) {
        std::vector<CVariable *> slice(call->leaves.begin() + (long)found->first, call->leaves.begin() + (long)(found->first + found->count));
        CStructValue *inner = new CStructValue(found->member->structType, slice, call->spelling + "->" + member);
        value = inner;
    }
    else
        value = new CTerminalExpression(call->leaves[found->first]);
    delete call;
    return new CSequenceExpression(pre != nullptr ? pre : new CNullExpression, value);
}

CExpression *makeStructCallStatement(CExpression *expression) {
    CStructValue *call = dynamic_cast<CStructValue *>(expression);
    if (call == nullptr)
        return expression;
    CExpression *pre = call->pre;
    call->pre = nullptr;
    delete call;
    return pre != nullptr ? pre : new CNullExpression;
}

bool refuseStructArguments(const char *name, CList<CExpression *> *parameters) {
    CStructValue *first = nullptr;
    for (CExpression *e = parameters->first(); e != nullptr; e = parameters->next())
        if (CStructValue *s = dynamic_cast<CStructValue *>(e)) {
            first = s;
            break;
        }
    if (first == nullptr)
        return false;

    auto named = [&](bool wantDso, bool &any) {
        for (CFunctionPrototype *p = rslo->builtinFunctions->first(); p != nullptr; p = rslo->builtinFunctions->next())
            if (strcmp(p->symbolName, name) == 0) {
                any = true;
                if (p->dso == (wantDso ? TRUE : FALSE))
                    return true;
            }
        return false;
    };
    bool any = false;
    bool dso = named(true, any);
    if (!any) {
        rslo->enumerateDso(name); // a registered operand of that name
        dso = named(true, any);
    }
    if (!any)
        return false; // no such function: the ordinary "not found"

    if (!first->broken) {
        if (dso)
            rslo->error("the shadeop \"%s\" cannot take or return a struct: \"%s\"\n", name, first->structType->name.c_str());
        else
            rslo->error("struct \"%s\" cannot be used with \"%s\"\n", first->structType->name.c_str(), name);
    }
    CExpression *e;
    while ((e = parameters->pop()) != nullptr)
        delete e;
    delete parameters;
    return true;
}
