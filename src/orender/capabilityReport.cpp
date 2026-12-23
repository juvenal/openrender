/**
 * Project: openRender
 *
 * File: capabilityReport.cpp
 *
 * Description:
 *   The text and JSON printers of the capability report. See capabilityReport.h.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#include "capabilityReport.h"

#include <cmath>

#include "common/jsonWriter.h"

namespace {

    void writeStrings(CJsonWriter &json, const std::vector<std::string> &list) {
        json.beginArray();
        for (const std::string &s : list)
            json.value(s);
        json.endArray();
    }

    void writeAliases(CJsonWriter &json, const std::vector<SCapabilityAlias> &aliases) {
        json.beginArray();
        for (const SCapabilityAlias &a : aliases) {
            json.beginObject();
            json.key("name");
            json.value(a.name);
            json.key("deprecated");
            json.value(a.deprecated);
            json.endObject();
        }
        json.endArray();
    }

    void writeVersions(CJsonWriter &json, const std::vector<SCapabilityVersion> &list) {
        json.beginArray();
        for (const SCapabilityVersion &v : list) {
            json.beginObject();
            json.key("name");
            json.value(v.name);
            json.key("version");
            json.value(v.version);
            json.endObject();
        }
        json.endArray();
    }

    void writeOptional(CJsonWriter &json, const std::optional<std::string> &text) {
        if (text)
            json.value(*text);
        else
            json.null();
    }

    // An int parameter's numbers are integers on the wire, a float's and a colour's are floats
    void writeNumber(CJsonWriter &json, bool isInt, float number) {
        if (isInt)
            json.value(static_cast<int64_t>(std::llround(number)));
        else
            json.value(number);
    }

    void writeParameter(CJsonWriter &json, const SCapabilityParameter &p) {
        const bool isInt = p.type == "int";
        json.beginObject();
        json.key("name");
        json.value(p.name);
        json.key("type");
        json.value(p.type);
        json.key("default");
        if (p.type == "string") {
            json.value(p.defaultString);
        }
        else if (p.type == "color") {
            json.beginArray();
            for (const float c : p.defaultNumbers)
                json.value(c);
            json.endArray();
        }
        else {
            writeNumber(json, isInt, p.defaultNumbers.empty() ? 0.0f : p.defaultNumbers[0]);
        }
        json.key("connectable");
        json.value(p.connectable);
        if (p.hasMin) {
            json.key("min");
            writeNumber(json, isInt, p.minValue);
        }
        if (p.hasMax) {
            json.key("max");
            writeNumber(json, isInt, p.maxValue);
        }
        json.endObject();
    }

    std::string joinAliases(const std::vector<SCapabilityAlias> &aliases) {
        std::string out;
        for (const SCapabilityAlias &a : aliases)
            out += (out.empty() ? "" : ", ") + a.name + (a.deprecated ? " (deprecated)" : "");
        return out;
    }

    std::string joinVersions(const std::vector<SCapabilityVersion> &list) {
        std::string out;
        for (const SCapabilityVersion &v : list)
            out += (out.empty() ? "" : ", ") + v.name + " " + v.version;
        return out;
    }

    std::string joinStrings(const std::vector<std::string> &list, const char *separator) {
        std::string out;
        for (const std::string &s : list)
            out += (out.empty() ? "" : separator) + s;
        return out;
    }

    std::string orNone(const std::string &text) {
        return text.empty() ? "none" : text;
    }

    std::string optionalText(const std::optional<std::string> &text) {
        return text ? *text : "no";
    }

} // namespace

std::string capabilityReportJson(const SCapabilities &c) {
    std::string text;
    CJsonWriter json(text);
    json.beginObject();
    json.key("type");
    json.value("capabilities");
    json.key("schema");
    json.value("1.0.0");
    json.key("version");
    json.value(c.version);

    json.key("build");
    json.beginObject();
    json.key("jit");
    json.value(c.build.jit);
    json.key("llvm");
    writeOptional(json, c.build.llvm);
    json.key("oiio");
    writeOptional(json, c.build.oiio);
    json.key("openexr");
    writeOptional(json, c.build.openexr);
    json.endObject();

    json.key("shaderFormats");
    writeStrings(json, c.shaderFormats);

    json.key("hiders");
    json.beginArray();
    for (const SCapabilityHider &h : c.hiders) {
        json.beginObject();
        json.key("name");
        json.value(h.name);
        json.key("aliases");
        writeAliases(json, h.aliases);
        json.key("provides");
        writeVersions(json, h.provides);
        json.endObject();
    }
    json.endArray();

    json.key("integrators");
    json.beginArray();
    for (const SCapabilityIntegrator &g : c.integrators) {
        json.beginObject();
        json.key("name");
        json.value(g.name);
        json.key("aliases");
        writeAliases(json, g.aliases);
        json.key("requires");
        writeVersions(json, g.required);
        json.key("optional");
        writeVersions(json, g.optional);
        json.endObject();
    }
    json.endArray();

    json.key("bxdfs");
    json.beginArray();
    for (const SCapabilityBxdf &b : c.bxdfs) {
        json.beginObject();
        json.key("name");
        json.value(b.name);
        json.key("parameters");
        json.beginArray();
        for (const SCapabilityParameter &p : b.parameters)
            writeParameter(json, p);
        json.endArray();
        json.endObject();
    }
    json.endArray();

    json.key("displays");
    json.beginArray();
    for (const SCapabilityDisplay &d : c.displays) {
        json.beginObject();
        json.key("name");
        json.value(d.name);
        json.key("path");
        json.value(d.path);
        if (d.status != "load-failed") {
            json.key("version");
            json.value(d.version);
        }
        json.key("versioned");
        json.value(d.versioned);
        json.key("status");
        json.value(d.status);
        json.endObject();
    }
    json.endArray();

    json.key("searchPaths");
    json.beginObject();
    json.key("shader");
    writeStrings(json, c.searchPaths.shader);
    json.key("texture");
    writeStrings(json, c.searchPaths.texture);
    json.key("display");
    writeStrings(json, c.searchPaths.display);
    json.key("procedural");
    writeStrings(json, c.searchPaths.procedural);
    json.endObject();

    if (!c.rcFile.empty()) {
        json.key("rcFile");
        json.value(c.rcFile);
    }

    json.key("interfaces");
    json.beginObject();
    json.key("display");
    json.value(c.interfaces.display);
    json.key("shadeop");
    json.value(c.interfaces.shadeop);
    json.key("dlo");
    json.value(c.interfaces.dlo);
    json.key("implicit");
    json.value(c.interfaces.implicit);
    json.key("rendererServices");
    json.value(c.interfaces.rendererServices);
    json.key("closure");
    json.value(c.interfaces.closure);
    json.key("bxdf");
    json.value(c.interfaces.bxdf);
    json.key("hider");
    json.value(c.interfaces.hider);
    json.key("integrator");
    json.value(c.interfaces.integrator);
    json.key("light");
    json.value(c.interfaces.light);
    json.endObject();

    json.endObject();
    return text;
}

std::string capabilityReportText(const SCapabilities &c) {
    std::string out;
    out += "openRender " + c.version + "\n";
    out += "Build: JIT " + std::string(c.build.jit ? "yes" : "no") + ", LLVM " + optionalText(c.build.llvm) + ", OpenImageIO " + optionalText(c.build.oiio) + ", OpenEXR " + optionalText(c.build.openexr) + "\n";
    out += "Shader formats (in the order tried): " + joinStrings(c.shaderFormats, ", ") + "\n";

    out += "Hiders:\n";
    for (const SCapabilityHider &h : c.hiders) {
        out += "  " + h.name + "\n";
        if (!h.aliases.empty())
            out += "    aliases: " + joinAliases(h.aliases) + "\n";
        out += "    provides: " + orNone(joinVersions(h.provides)) + "\n";
    }

    out += "Integrators:\n";
    for (const SCapabilityIntegrator &g : c.integrators) {
        out += "  " + g.name + "\n";
        if (!g.aliases.empty())
            out += "    aliases: " + joinAliases(g.aliases) + "\n";
        out += "    requires: " + orNone(joinVersions(g.required)) + "\n";
        out += "    optional: " + orNone(joinVersions(g.optional)) + "\n";
    }

    out += "Bxdfs:\n";
    for (const SCapabilityBxdf &b : c.bxdfs) {
        out += "  " + b.name + "\n";
        for (const SCapabilityParameter &p : b.parameters) {
            std::string line = "    " + p.type + " " + p.name;
            if (p.type == "string") {
                line += " = \"" + p.defaultString + "\"";
            }
            else {
                line += " =";
                for (const float v : p.defaultNumbers)
                    line += " " + std::to_string(v);
            }
            if (p.hasMin)
                line += ", min " + std::to_string(p.minValue);
            if (p.hasMax)
                line += ", max " + std::to_string(p.maxValue);
            if (p.connectable)
                line += ", connectable";
            out += line + "\n";
        }
    }

    out += "Displays:\n";
    if (c.displays.empty())
        out += "  none\n";
    for (const SCapabilityDisplay &d : c.displays) {
        out += "  " + d.name + ": " + d.status;
        if (d.status != "load-failed")
            out += ", version " + d.version + (d.versioned ? "" : " (not declared)");
        out += ", " + d.path + "\n";
    }

    out += "Search paths:\n";
    out += "  shader:     " + joinStrings(c.searchPaths.shader, " ") + "\n";
    out += "  texture:    " + joinStrings(c.searchPaths.texture, " ") + "\n";
    out += "  display:    " + joinStrings(c.searchPaths.display, " ") + "\n";
    out += "  procedural: " + joinStrings(c.searchPaths.procedural, " ") + "\n";
    if (!c.rcFile.empty())
        out += "Defaults file: " + c.rcFile + "\n";

    out += "Interfaces:\n";
    out += "  display " + c.interfaces.display + ", shadeop " + c.interfaces.shadeop + ", dlo " + c.interfaces.dlo + ", implicit " + c.interfaces.implicit + "\n";
    out += "  rendererServices " + c.interfaces.rendererServices + ", closure " + c.interfaces.closure + ", bxdf " + c.interfaces.bxdf + "\n";
    out += "  hider " + c.interfaces.hider + ", integrator " + c.interfaces.integrator + ", light " + c.interfaces.light + "\n";
    return out;
}
