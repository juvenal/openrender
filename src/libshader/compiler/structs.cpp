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

CStructVariable *declareStructVariable(CScriptContext &ctx, const std::string &name, const CStructType &type, EArrayShape shape, int length, bool externFlag) {
    auto aggregate = std::make_unique<CStructVariable>(name.c_str(), &type, shape, length);
    if (externFlag)
        aggregate->type |= SLC_EXTERN;
    const int copies = shape == EArrayShape::Fixed ? std::max(1, length) : 1;
    int number = 0;
    for (const SLeaf &leaf : type.leaves) {
        ++number;
        const std::string spelling = name + "->" + leaf.path;
        const bool array = leaf.array || shape != EArrayShape::None;
        const int type_ = (leaf.type & ~SLC_VARYING) | (array ? SLC_ARRAY : 0) | (externFlag ? SLC_EXTERN : 0); // SLC_VARYING is a parse-time marker only
        CVariable *v = ctx.newVariable(spelling.c_str(), type_, leaf.count * copies);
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
            for (int i = v->numItems - 1; i >= 0; --i)
                list->push(constItem(v->type, leaf.numbers, (size_t)i * comps, leaf.strings, (size_t)i));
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

    CExpression *assignLeaf(CVariable *dst, CExpression *value) {
        if (isNullExpression(value))
            return value;
        if (isStructValue(value)) {
            rslo->error("cannot assign a struct to \"%s\"\n", dst->symbolName);
            delete value;
            return new CNullExpression;
        }
        if (dst->type & SLC_ARRAY) {
            CExpression *copy = makeArrayAssignment(dst, value);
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
                code = chain(code, assignLeaf(dst[i], new CTerminalExpression(value->leaves[i])));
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

void structDeclareVariable(const char *name) {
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

    reg.declared = declareStructVariable(*rslo, name, *reg.declType, EArrayShape::None, 0, structDeclaredExtern);
}

CExpression *structDefaultsOfDeclared() {
    CStructVariable *v = rslo->structTypes->declared;
    if (v == nullptr || structDeclaredExtern || v->structType->broken)
        return new CNullExpression;
    CExpression *code = lowerDefaults(*v->structType, v->leafVariables, 0, v->leafVariables.size());
    return code != nullptr ? code : new CNullExpression;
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
    return assignStruct(v, value, false);
}

void structListInitializer(CList<CExpression *> *list) {
    CStructVariable *v = rslo->structTypes->declared;
    if (v != nullptr)
        rslo->error("a struct variable cannot be initialised with a list: \"%s\"\n", v->symbolName);
    CExpression *e;
    while ((e = list->pop()) != nullptr)
        delete e;
    delete list;
}

// ---- values

CExpression *makeStructVariableValue(CVariable *aggregate) {
    CStructVariable *v = asAggregate(aggregate);
    CStructValue *value = new CStructValue(v->structType, v->leafVariables, v->symbolName);
    value->broken = v->structType->broken;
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
            auto view = std::make_unique<CStructVariable>(spelled.c_str(), found->member->structType, EArrayShape::None, 0);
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

CExpression *prepareStructArgument(CExpression *argument, CExpression *&pre) {
    CStructValue *sv = dynamic_cast<CStructValue *>(argument);
    if (sv == nullptr || sv->broken)
        return argument;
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
