/**
 * Project: openRender
 *
 * File: sloinfoJson.cpp
 *
 * Description:
 *   `sloinfo --json`: the printer over describeShaderFile (spec 067, research R14, contracts/sloinfo-json.md). The members are the
 *   metadata API's own, a member the format does not record is left out, and a float is written so that it reads back to the same float.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "sloinfoJson.h"

#include <stdio.h>
#include <string>

#include "common/jsonWriter.h"
#include "libshader/include/openrender/ShaderMetadata.h" // the shader-metadata API (libRSLInfo)

using namespace openrender::shading;

namespace {

    const char *statusWord(EMetadataStatus status) {
        switch (status) {
            case EMetadataStatus::Found:
                return "found";
            case EMetadataStatus::NotFound:
                return "notFound";
            case EMetadataStatus::NoMetadata:
                return "noMetadata";
            case EMetadataStatus::Unsupported:
                return "unsupported";
        }
        return "notFound";
    }

    // The API's enumerator as a word; the number is internal and is not published. The readers give one of these seven for every parameter.
    const char *typeWord(EVariableType type) {
        switch (type) {
            case TYPE_COLOR:
                return "color";
            case TYPE_POINT:
                return "point";
            case TYPE_VECTOR:
                return "vector";
            case TYPE_NORMAL:
                return "normal";
            case TYPE_MATRIX:
                return "matrix";
            case TYPE_STRING:
                return "string";
            default:
                return "float";
        }
    }

    void writeParameter(CJsonWriter &json, const ShaderParameterMetadata &p, const std::string &format) {
        json.beginObject();
        json.key("name");
        json.value(p.name);
        json.key("type");
        json.value(typeWord(p.type));
        json.key("typeName");
        json.value(p.typeName);
        json.key("storage");
        json.value(p.storage);
        json.key("arraySize");
        json.value(p.arraySize);
        json.key("output");
        json.value(p.output);
        if (!p.space.empty()) {
            json.key("space");
            json.value(p.space);
        }
        if (p.hasTypedDefault) {
            if (p.type == TYPE_STRING) {
                json.key("defaultStrings");
                json.beginArray();
                for (const std::string &item : p.defaultStrings)
                    json.value(item);
                json.endArray();
            }
            else {
                json.key("defaultFloats");
                json.beginArray();
                for (const float item : p.defaultFloats)
                    json.value(item);
                json.endArray();
            }
        }
        if (format == "slo") {
            json.key("defaultText");
            json.value(p.defaultText);
        }
        json.endObject();
    }

    void writeShader(CJsonWriter &json, const std::string &file, const ShaderMetadata &m) {
        const bool found = m.status == EMetadataStatus::Found;
        json.beginObject();
        json.key("type");
        json.value("shader");
        json.key("schema");
        json.value("1.1.0");
        json.key("file");
        json.value(file);
        json.key("status");
        json.value(statusWord(m.status));
        if (!m.format.empty()) {
            json.key("format");
            json.value(m.format);
        }
        if (found) {
            json.key("typeName");
            json.value(m.typeName);
            json.key("name");
            json.value(m.name);
        }
        if (!m.formatVersion.empty()) {
            json.key("formatVersion");
            json.value(m.formatVersion);
        }
        if (found) { // every object states its language level (GitHub #405): "1.0" or "2.0"
            json.key("languageVersion");
            json.value(m.languageVersion);
        }
        if (m.usedParameters != -1) {
            json.key("usedParameters");
            json.value(m.usedParameters);
        }
        if (found && m.format == "slo") {
            json.key("hasJitEntry");
            json.value(m.hasJitEntry);
        }
        if (found) {
            json.key("parameters");
            json.beginArray();
            for (const ShaderParameterMetadata &p : m.parameters)
                writeParameter(json, p, m.format);
            json.endArray();
        }
        json.endObject();
    }

} // namespace

int sloinfoJson(const std::vector<std::string> &files, const char *format) {
    std::string text;
    CJsonWriter json(text);
    int status = 0;
    const bool several = files.size() != 1;
    if (several)
        json.beginArray();
    for (const std::string &file : files) {
        const ShaderMetadata m = describeShaderFile(file.c_str(), format, nullptr);
        if (m.status != EMetadataStatus::Found)
            status = 1;
        writeShader(json, file, m);
    }
    if (several)
        json.endArray();
    text += '\n';
    fwrite(text.data(), 1, text.size(), stdout);
    return status;
}
