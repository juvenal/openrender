/**
 * Project: openRender
 *
 * File: sloLoader.h
 *
 * Description:
 *   The loader of a standalone .slo LLVM bitcode file (spec 026, Q5): moved from the renderer core
 *   into Shading, beside parseShader() (the .rslo loader, rslo.y). It references no renderer. The
 *   declaration, like the definition (sloLoader.cpp), exists only when the JIT is built
 *   (OPENRENDER_HAVE_LLVM).
 *
 * Authors:
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 2026, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */
#ifndef SLOLOADER_H
#define SLOLOADER_H

#include <stddef.h> // size_t

#include "config.h" // OPENRENDER_HAVE_LLVM

class CShader;
struct CSloModule; // a module compiled from a buffer (llvmJit.h): opaque here, no LLVM include

#ifdef OPENRENDER_HAVE_LLVM
// Load a CShader from a .slo file. shaderName is the logical name (what shadername() returns), sloPath the
// file. Returns nullptr when the file carries no embedded metadata (a .slo older than format C3), so the
// caller falls back to the .rslo.
CShader *parseSloShader(const char *shaderName, const char *sloPath);

// Load a CShader from the bytes of an .slo (spec 052, E7): the same description as parseSloShader makes of the file holding those bytes,
// over a module of its own (the JIT never looks the name up in its name-keyed cache, so the same name loaded twice gives two independent
// modules). logicalName is the shader's name (what shadername() returns); *module receives the module, which the caller releases with
// CLLVMJitEngine::releaseModule() after the last use of the description. The DSO operands are bound with libshader::lookupDSO under
// the calling thread's services (CShadingContext::installThreadServices). Every refusal is reported through error() and returns nullptr.
CShader *parseSloShaderBuffer(const char *logicalName, const void *bytes, size_t length, CSloModule **module);
#endif

#endif
