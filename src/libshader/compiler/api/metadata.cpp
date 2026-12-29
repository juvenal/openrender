/**
 * Project: openRender
 *
 * File: api/metadata.cpp
 *
 * Description:
 *   See metadata.h (spec 043, FR-022, R15).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

#include "api/metadata.h"

// GCC 13 reports a std::string's small-string buffer as maybe-uninitialized when a ShaderParameterMetadata is moved into the vector (the object is
// value-initialized and every member written first): a known false positive of the optimizer, not a defect here.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "common/os.h"
#include "public/RSLCompile.h"
#include "rslo.h"

// The public parameter types are the values of common/rendererc.h's EVariableType (data-model.md): the mirror's enum is pinned here, one assert each
static_assert((int)OR_RSLC_TYPE_FLOAT == (int)TYPE_FLOAT, "OrRslcVariableType::FLOAT");
static_assert((int)OR_RSLC_TYPE_COLOR == (int)TYPE_COLOR, "OrRslcVariableType::COLOR");
static_assert((int)OR_RSLC_TYPE_VECTOR == (int)TYPE_VECTOR, "OrRslcVariableType::VECTOR");
static_assert((int)OR_RSLC_TYPE_NORMAL == (int)TYPE_NORMAL, "OrRslcVariableType::NORMAL");
static_assert((int)OR_RSLC_TYPE_POINT == (int)TYPE_POINT, "OrRslcVariableType::POINT");
static_assert((int)OR_RSLC_TYPE_MATRIX == (int)TYPE_MATRIX, "OrRslcVariableType::MATRIX");
static_assert((int)OR_RSLC_TYPE_QUAD == (int)TYPE_QUAD, "OrRslcVariableType::QUAD");
static_assert((int)OR_RSLC_TYPE_MPOINT == (int)TYPE_MPOINT, "OrRslcVariableType::MPOINT");
static_assert((int)OR_RSLC_TYPE_DOUBLE == (int)TYPE_DOUBLE, "OrRslcVariableType::DOUBLE");
static_assert((int)OR_RSLC_TYPE_STRING == (int)TYPE_STRING, "OrRslcVariableType::STRING");
static_assert((int)OR_RSLC_TYPE_INTEGER == (int)TYPE_INTEGER, "OrRslcVariableType::INTEGER");

namespace rslcapi {

    namespace {

        using openrender::shading::ShaderParameterMetadata;

        // ---- the inspection lexer's tokens (src/libshader/runtime/rslo.l): numbers, strings, brackets ----
        struct SDefaultToken {
                enum EKind { Float, Text, Open, Close } kind;
                float real = 0;
                std::string text;
        };

        bool isNumberChar(char c) {
            return std::isdigit((unsigned char)c) || c == '.' || c == '+' || c == '-' || c == 'e' || c == 'E';
        }

        std::vector<SDefaultToken> tokenize(const std::string &s) {
            std::vector<SDefaultToken> tokens;
            size_t i = 0;
            while (i < s.size()) {
                const char c = s[i];
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                    ++i;
                }
                else if (c == '[') {
                    tokens.push_back({SDefaultToken::Open, 0, ""});
                    ++i;
                }
                else if (c == ']') {
                    tokens.push_back({SDefaultToken::Close, 0, ""});
                    ++i;
                }
                else if (c == '"') {
                    size_t e = s.find('"', i + 1);
                    if (e == std::string::npos)
                        e = s.size();
                    std::string text = s.substr(i + 1, e - i - 1);
                    std::vector<char> buffer(text.begin(), text.end());
                    buffer.push_back('\0');
                    osProcessEscapes(buffer.data()); // as the lexer does
                    tokens.push_back({SDefaultToken::Text, 0, buffer.data()});
                    i = e < s.size() ? e + 1 : e;
                }
                else if (isNumberChar(c)) {
                    size_t e = i;
                    while (e < s.size() && isNumberChar(s[e]))
                        ++e;
                    const std::string number = s.substr(i, e - i);
                    float value = 0;
                    sscanf(number.c_str(), "%f", &value); // as the lexer does
                    tokens.push_back({SDefaultToken::Float, value, ""});
                    i = e;
                }
                else {
                    ++i; // identifiers and anything else do not occur in a default
                }
            }
            return tokens;
        }

        // one vector item: TEXT FLOAT | TEXT [ f f f ] | FLOAT | [ f f f ]  (the text is the space)
        void vectorItem(const std::vector<SDefaultToken> &t, size_t &pos, ShaderParameterMetadata &q) {
            float v[3] = {0, 0, 0};
            if (pos < t.size() && t[pos].kind == SDefaultToken::Text) {
                q.space = t[pos].text;
                ++pos;
            }
            if (pos < t.size() && t[pos].kind == SDefaultToken::Float) {
                v[0] = v[1] = v[2] = t[pos].real;
                ++pos;
            }
            else if (pos < t.size() && t[pos].kind == SDefaultToken::Open) {
                ++pos;
                for (int k = 0; k < 3 && pos < t.size() && t[pos].kind == SDefaultToken::Float; ++k, ++pos)
                    v[k] = t[pos].real;
                if (pos < t.size() && t[pos].kind == SDefaultToken::Close)
                    ++pos;
            }
            for (float f : v)
                q.defaultFloats.push_back(f);
        }

        void identity(ShaderParameterMetadata &q, float diagonal = 1, float last = 1) {
            for (int k = 0; k < 16; ++k)
                q.defaultFloats.push_back(k == 15 ? last : (k % 5 == 0 ? diagonal : 0.0f));
        }

        // one matrix item: [ 16 floats ] | FLOAT (a diagonal; the last element is 1 in an array item, the number in a scalar)
        void matrixItem(const std::vector<SDefaultToken> &t, size_t &pos, ShaderParameterMetadata &q, bool scalar) {
            if (pos < t.size() && t[pos].kind == SDefaultToken::Open) {
                ++pos;
                float m[16] = {0};
                for (int k = 0; k < 16 && pos < t.size() && t[pos].kind == SDefaultToken::Float; ++k, ++pos)
                    m[k] = t[pos].real;
                if (pos < t.size() && t[pos].kind == SDefaultToken::Close)
                    ++pos;
                for (float f : m)
                    q.defaultFloats.push_back(f);
            }
            else if (pos < t.size() && t[pos].kind == SDefaultToken::Float) {
                const float f = t[pos].real;
                ++pos;
                identity(q, f, scalar ? f : 1.0f);
            }
            else {
                identity(q);
            }
        }

        // the defaults of one parameter, as the inspection parser and the reader produce them
        void typedDefaults(const SParamFacts &p, ShaderParameterMetadata &q) {
            const std::vector<SDefaultToken> t = tokenize(p.defaultText);
            const bool has = !t.empty();
            size_t pos = 0;
            const int n = p.numItems;
            const std::string &type = p.typeName;
            const bool vectorLike = type == "vector" || type == "normal" || type == "point" || type == "color";
            if (!p.isArray) {
                if (type == "float") {
                    q.defaultFloats.push_back(has && t[0].kind == SDefaultToken::Float ? t[0].real : 0.0f);
                }
                else if (vectorLike) {
                    if (has)
                        vectorItem(t, pos, q);
                    else
                        q.defaultFloats.insert(q.defaultFloats.end(), {0.0f, 0.0f, 0.0f});
                }
                else if (type == "string") {
                    q.defaultStrings.push_back(has && t[0].kind == SDefaultToken::Text ? t[0].text : "NULL");
                }
                else if (type == "matrix") {
                    if (has)
                        matrixItem(t, pos, q, true);
                    else
                        identity(q);
                }
                return;
            }
            // an array: n items, from "[ item item ... ]" or none
            const bool listed = has && t[0].kind == SDefaultToken::Open;
            if (listed)
                pos = 1;
            for (int i = 0; i < n; ++i) {
                if (type == "float") {
                    float v = 0;
                    if (listed && pos < t.size() && t[pos].kind == SDefaultToken::Float)
                        v = t[pos++].real;
                    q.defaultFloats.push_back(v);
                }
                else if (vectorLike) {
                    if (listed && pos < t.size() && t[pos].kind != SDefaultToken::Close)
                        vectorItem(t, pos, q);
                    else
                        q.defaultFloats.insert(q.defaultFloats.end(), {0.0f, 0.0f, 0.0f});
                }
                else if (type == "string") {
                    if (listed && pos < t.size() && t[pos].kind == SDefaultToken::Text)
                        q.defaultStrings.push_back(t[pos++].text);
                    else
                        q.defaultStrings.push_back("NULL");
                }
                else if (type == "matrix") {
                    if (listed && pos < t.size() && t[pos].kind != SDefaultToken::Close)
                        matrixItem(t, pos, q, false);
                    else
                        identity(q);
                }
            }
        }

        EVariableType variableTypeOf(const std::string &name) {
            if (name == "vector")
                return TYPE_VECTOR;
            if (name == "normal")
                return TYPE_NORMAL;
            if (name == "point")
                return TYPE_POINT;
            if (name == "color")
                return TYPE_COLOR;
            if (name == "matrix")
                return TYPE_MATRIX;
            if (name == "string")
                return TYPE_STRING;
            return TYPE_FLOAT;
        }

        const char *typeNameOf(int slcType) {
            if (slcType & SLC_FLOAT)
                return "float";
            if (slcType & SLC_VECTOR) {
                if (slcType & SLC_VPOINT)
                    return "point";
                if (slcType & SLC_VVECTOR)
                    return "vector";
                if (slcType & SLC_VNORMAL)
                    return "normal";
                if (slcType & SLC_VCOLOR)
                    return "color";
                return "vector";
            }
            if (slcType & SLC_STRING)
                return "string";
            if (slcType & SLC_MATRIX)
                return "matrix";
            return "float";
        }

    } // namespace

    void collectFacts(CScriptContext &ctx, SShaderFacts &facts) {
        facts.layer1Used = ctx.layer1Used;
        switch (ctx.shaderType) {
            case SLC_SURFACE:
                facts.typeName = "surface";
                break;
            case SLC_DISPLACEMENT:
                facts.typeName = "displacement";
                break;
            case SLC_VOLUME:
                facts.typeName = "volume";
                break;
            case SLC_LIGHT:
                facts.typeName = "light";
                break;
            case SLC_IMAGER:
                facts.typeName = "imager";
                break;
            default:
                break;
        }
        facts.name = ctx.shaderName != nullptr ? ctx.shaderName : "";
        for (CVariable *v = ctx.variables->first(); v != nullptr; v = ctx.variables->next()) {
            if (!(v->type & SLC_PARAMETER))
                continue;
            CParameter *p = static_cast<CParameter *>(v);
            SParamFacts f;
            f.name = p->symbolName != nullptr ? p->symbolName : "";
            f.typeName = typeNameOf(p->type);
            f.storage = (p->type & SLC_UNIFORM) ? "uniform" : "varying";
            f.isArray = (p->type & SLC_ARRAY) != 0;
            f.numItems = f.isArray ? p->numItems : 1;
            f.output = (p->type & SLC_OUTPUT) != 0;
            f.defaultText = p->defaultValue != nullptr ? p->defaultValue : "";
            facts.parameters.push_back(std::move(f));
        }
    }

    void buildRsloMetadata(const SShaderFacts &facts, openrender::shading::ShaderMetadata &out) {
        out = openrender::shading::ShaderMetadata();
        out.status = openrender::shading::EMetadataStatus::Found;
        out.format = "rslo";
        out.typeName = facts.typeName;
        out.name = facts.name;
        out.languageVersion = facts.layer1Used ? "2.0" : "1.0";
        for (const SParamFacts &p : facts.parameters) {
            ShaderParameterMetadata q{};
            q.name = p.name;
            q.output = p.output;
            q.arraySize = p.numItems;
            q.hasTypedDefault = true;
            q.storage = p.storage;
            q.typeName = p.typeName;
            q.type = variableTypeOf(p.typeName);
            typedDefaults(p, q);
            out.parameters.push_back(std::move(q));
        }
    }

    void buildSloMetadata(const SShaderFacts &facts, const std::string &formatVersion, int usedParameters, bool hasJitEntry, openrender::shading::ShaderMetadata &out) {
        out = openrender::shading::ShaderMetadata();
        out.status = openrender::shading::EMetadataStatus::Found;
        out.format = "slo";
        out.typeName = facts.typeName;
        out.name = facts.name;
        out.languageVersion = facts.layer1Used ? "2.0" : "1.0";
        out.formatVersion = formatVersion;
        out.usedParameters = usedParameters;
        out.hasJitEntry = hasJitEntry;
        for (const SParamFacts &p : facts.parameters) {
            if (p.name.empty())
                continue; // the reader skips a parameter with no name
            ShaderParameterMetadata q{};
            q.name = p.name;
            q.type = variableTypeOf(p.typeName);
            q.typeName = p.typeName;
            q.storage = p.storage;
            q.arraySize = p.numItems;
            q.output = p.output;
            q.hasTypedDefault = false;
            q.defaultText = p.defaultText;
            out.parameters.push_back(std::move(q));
        }
    }

} // namespace rslcapi
