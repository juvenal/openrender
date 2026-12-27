/**
 * Project: openRender
 *
 * File: capabilities.h
 *
 * Description:
 *   The capability report (spec 067, FR-013 to FR-016): what this build of the renderer can do, answered from the registries and the build itself and
 *   never from a list of its own. collectCapabilities() needs no session: no RiBegin, no scene, no display opened, no file written. It reads the
 *   hider, integrator, Bxdf and shader-format registries, the interface versions, the default search paths (what a COptions object holds) and the
 *   `*.dsply` modules of the display path, which it loads, reads and unloads. orender prints the result (src/orender/capabilityReport.*).
 *   contracts/capabilities.md is the contract; DEVNOTES_DETAILS/machine-interface/capabilities.schema.json the schema.
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef CAPABILITIES_H
#define CAPABILITIES_H

#include <optional>
#include <string>
#include <vector>

struct SCapabilityAlias {
        std::string name;
        bool deprecated = false;
        bool operator==(const SCapabilityAlias &) const = default;
};

// A capability name and the version provided or required, as MAJOR.MINOR.PATCH
struct SCapabilityVersion {
        std::string name;
        std::string version;
        bool operator==(const SCapabilityVersion &) const = default;
};

struct SCapabilityHider {
        std::string name;
        std::vector<SCapabilityAlias> aliases;
        std::vector<SCapabilityVersion> provides;
        bool operator==(const SCapabilityHider &) const = default;
};

struct SCapabilityIntegrator {
        std::string name;
        std::vector<SCapabilityAlias> aliases;
        std::vector<SCapabilityVersion> required;
        std::vector<SCapabilityVersion> optional;
        bool operator==(const SCapabilityIntegrator &) const = default;
};

// A Bxdf parameter: `type` is float, int, color or string; defaultNumbers holds one number (float, int) or three (color), none for a string
struct SCapabilityParameter {
        std::string name;
        std::string type;
        std::vector<float> defaultNumbers;
        std::string defaultString;
        bool connectable = false;
        bool hasMin = false;
        float minValue = 0;
        bool hasMax = false;
        float maxValue = 0;
        bool operator==(const SCapabilityParameter &) const = default;
};

struct SCapabilityBxdf {
        std::string name;
        std::vector<SCapabilityParameter> parameters;
        bool operator==(const SCapabilityBxdf &) const = default;
};

// status: ok, unversioned, unsupported or load-failed (then `version` is empty and `versioned` false)
struct SCapabilityDisplay {
        std::string name;
        std::string path;
        std::string version;
        bool versioned = false;
        std::string status;
        bool operator==(const SCapabilityDisplay &) const = default;
};

// A null version is a build without the component
struct SCapabilityBuild {
        bool jit = false;
        std::optional<std::string> llvm;
        std::optional<std::string> oiio;
        std::optional<std::string> openexr;
        bool operator==(const SCapabilityBuild &) const = default;
};

// Each directory in the form the renderer stores it, with its trailing '/'
struct SCapabilitySearchPaths {
        std::vector<std::string> shader;
        std::vector<std::string> texture;
        std::vector<std::string> display;
        std::vector<std::string> procedural;
        bool operator==(const SCapabilitySearchPaths &) const = default;
};

struct SCapabilityInterfaces {
        std::string display;
        std::string shadeop;
        std::string dlo;
        std::string implicit;
        std::string rendererServices;
        std::string closure;
        std::string bxdf;
        std::string hider;
        std::string integrator;
        std::string light;
        bool operator==(const SCapabilityInterfaces &) const = default;
};

struct SCapabilities {
        std::string version;
        SCapabilityBuild build;
        std::vector<std::string> shaderFormats;
        std::vector<SCapabilityHider> hiders;
        std::vector<SCapabilityIntegrator> integrators;
        std::vector<SCapabilityBxdf> bxdfs;
        std::vector<SCapabilityDisplay> displays;
        SCapabilitySearchPaths searchPaths;
        std::string rcFile; // $ORENDERHOME/.orenderrc when it exists (never read here); empty when there is none
        SCapabilityInterfaces interfaces;
        // Directories of the display path that exist and cannot be read (D13). Not a published field: the caller names each one on stderr.
        std::vector<std::string> unreadableDirectories;
        bool operator==(const SCapabilities &) const = default;
};

// The build part of the report alone (the `build` object of the capability report and of the `session` event): no registry is read and no
// display module is loaded
SCapabilityBuild collectBuildInfo();

// Builds the report. Loads the display modules of the display path (their initialisers run) and unloads them again; anything a module prints on
// stdout is the caller's to redirect (D12, orender does it). Never calls RiBegin and never writes a file.
SCapabilities collectCapabilities();

#endif
