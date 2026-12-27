/**
 * Project: openRender
 *
 * File: opcodes.h
 *
 * Description:
 *   This file defines the interface for opcodes.
 *
 * Authors:
 *   Okan Arikan <okan@cs.utexas.edu>
 *   Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * Copyright (c) 1999 - 2003, Okan Arikan <okan@cs.utexas.edu>
 *               2022 - 2025, Juvenal A. Silva Jr. <juvenal.silva.jr@gmail.com>
 *
 * License: GNU Lesser General Public License (LGPL) 2.1
 *
 */

///////////////////////////////////////////////////////////////////////
//
//  File				:	opcodes.h
//  Classes				:
//  Description			:	The opcode definitions
//
////////////////////////////////////////////////////////////////////////
#ifndef OPCODES_H
#define OPCODES_H

////////////////////////////////////////////////////////////////////////////////////////////////
// The opcode definitions
////////////////////////////////////////////////////////////////////////////////////////////////

/////////////////////////////////////////////////
// Conditional execution
extern const char *opcodeIf;
extern const char *opcodeElse;
extern const char *opcodeEndif;
extern const char *opcodeGatherHeader;
extern const char *opcodeGather;
extern const char *opcodeGatherElse;
extern const char *opcodeGatherEnd;
extern const char *opcodeFor;
extern const char *opcodeBeginfor;
extern const char *opcodeEndfor;
extern const char *opcodeIlluminance;
extern const char *opcodeEndIlluminance;
extern const char *opcodeSolar;
extern const char *opcodeEndSolar;
extern const char *opcodeIlluminate;
extern const char *opcodeEndIlluminate;
extern const char *opcodeBreak;
extern const char *opcodeContinue;
extern const char *opcodeReturn;

/////////////////////////////////////////////////
// Relations

// Equal
extern const char *opcodeFloatEqual;
extern const char *opcodeVectorEqual;
extern const char *opcodeStringEqual;
extern const char *opcodeMatrixEqual;

// Not Equal
extern const char *opcodeFloatNotEqual;
extern const char *opcodeVectorNotEqual;
extern const char *opcodeStringNotEqual;
extern const char *opcodeMatrixNotEqual;

// Less than or equal
extern const char *opcodeFloatELess;
extern const char *opcodeVectorELess;

// Less than
extern const char *opcodeFloatLess;
extern const char *opcodeVectorLess;

// Greater than or equal
extern const char *opcodeFloatEGreater;
extern const char *opcodeVectorEGreater;

// Greater than
extern const char *opcodeFloatGreater;
extern const char *opcodeVectorGreater;

/////////////////////////////////////////////////
// Conversions
extern const char *opcodeMatrixFromFloat;
extern const char *opcodeVectorFromFloat;
extern const char *opcodeMatrixFromVector;

// System conversion
extern const char *opcodeVectorFrom;
extern const char *opcodeColorFrom;
extern const char *opcodePointFrom;
extern const char *opcodeMatrixFrom;

/////////////////////////////////////////////////
// Boolean operations
extern const char *opcodeAnd;
extern const char *opcodeOr;
extern const char *opcodeXor;
extern const char *opcodeNXor;
extern const char *opcodeNot;

/////////////////////////////////////////////////
// Unary operations
extern const char *opcodeNegFloat;
extern const char *opcodeNegVector;
extern const char *opcodeNegMatrix;

/////////////////////////////////////////////////
// Binary operations

// Dot and cross products
extern const char *opcodeDotProduct;
extern const char *opcodeCrossProduct;

// Division
extern const char *opcodeDivFloatFloat;
extern const char *opcodeDivVectorVector;
extern const char *opcodeDivMatrixMatrix;

// Multipication
extern const char *opcodeMulFloatFloat;
extern const char *opcodeMulVectorVector;
extern const char *opcodeMulMatrixMatrix;
extern const char *opcodeMulMatrixPoint;
extern const char *opcodeMulMatrixNormal;
extern const char *opcodeMulMatrixVector;
extern const char *opcodeMulPointMatrix;
extern const char *opcodeMulNormalMatrix;
extern const char *opcodeMulVectorMatrix;

// Addition
extern const char *opcodeAddFloatFloat;
extern const char *opcodeAddVectorVector;
extern const char *opcodeAddMatrixMatrix;

// Subtraction
extern const char *opcodeSubFloatFloat;
extern const char *opcodeSubVectorVector;
extern const char *opcodeSubMatrixMatrix;

/////////////////////////////////////////////////
// Data movement operations
extern const char *opcodeVUFloat;
extern const char *opcodeVUVector;
extern const char *opcodeVUMatrix;
extern const char *opcodeVUString;
extern const char *opcodeVUBoolean;

extern const char *opcodeMoveFloatFloat;
extern const char *opcodeMoveVectorVector;
extern const char *opcodeMoveStringString;
extern const char *opcodeMoveMatrixMatrix;
extern const char *opcodeMoveAFloatFloat;
extern const char *opcodeMoveAVectorVector;
extern const char *opcodeMoveAStringString;
extern const char *opcodeMoveAMatrixMatrix;
extern const char *opcodeFFromArray;
extern const char *opcodeFToArray;
extern const char *opcodeVFromArray;
extern const char *opcodeVToArray;
extern const char *opcodeMFromArray;
extern const char *opcodeMToArray;
extern const char *opcodeSFromArray;
extern const char *opcodeSToArray;
extern const char *opcodeUFFromArray;
extern const char *opcodeUVFromArray;
extern const char *opcodeUMFromArray;
extern const char *opcodeUSFromArray;

// Whole-array and checked-access opcodes of RSL 2.0 layer 1 (spec 044)
extern const char *opcodeChkLoadF;
extern const char *opcodeChkLoadV;
extern const char *opcodeChkLoadM;
extern const char *opcodeChkLoadS;
extern const char *opcodeChkStoreF;
extern const char *opcodeChkStoreV;
extern const char *opcodeChkStoreM;
extern const char *opcodeChkStoreS;
extern const char *opcodeACopyF;
extern const char *opcodeACopyV;
extern const char *opcodeACopyM;
extern const char *opcodeACopyS;
extern const char *opcodeACmpF;
extern const char *opcodeACmpV;
extern const char *opcodeACmpM;
extern const char *opcodeACmpS;
extern const char *opcodeChkIndex;
// The resizable array (spec 044, Phase 9)
extern const char *opcodeRAReset;
extern const char *opcodeRAResize;
extern const char *opcodeRAReserve;
extern const char *opcodeRAResizeDefF;
extern const char *opcodeRAResizeDefV;
extern const char *opcodeRAResizeDefM;
extern const char *opcodeRAResizeDefS;
extern const char *opcodeRALength;
extern const char *opcodeRACapacity;
extern const char *opcodeRAPushF;
extern const char *opcodeRAPushV;
extern const char *opcodeRAPushM;
extern const char *opcodeRAPushS;
extern const char *opcodeRAPopF;
extern const char *opcodeRAPopV;
extern const char *opcodeRAPopM;
extern const char *opcodeRAPopS;
extern const char *opcodeRALoadF;
extern const char *opcodeRALoadV;
extern const char *opcodeRALoadM;
extern const char *opcodeRALoadS;
extern const char *opcodeRAStoreF;
extern const char *opcodeRAStoreV;
extern const char *opcodeRAStoreM;
extern const char *opcodeRAStoreS;
extern const char *opcodeRACopyF;
extern const char *opcodeRACopyV;
extern const char *opcodeRACopyM;
extern const char *opcodeRACopyS;
extern const char *opcodeRAFillF;
extern const char *opcodeRAFillV;
extern const char *opcodeRAFillM;
extern const char *opcodeRAFillS;
extern const char *opcodeRADrainF;
extern const char *opcodeRADrainV;
extern const char *opcodeRADrainM;
extern const char *opcodeRADrainS;
extern const char *opcodeRACmpF;
extern const char *opcodeRACmpV;
extern const char *opcodeRACmpM;
extern const char *opcodeRACmpS;

/////////////////////////////////////////////////
// Misc constants
extern const char *constantLoopName;
extern const char *constantBlockName;
extern const char *constantShaderMain;
extern const char *constantReturnValue;
extern const char *constantBug;

/////////////////////////////////////////////////
// Coverage-guard aggregates (spec 011-jit-opcode-parity, FR-006)
//
// kAllOpcodeMnemonics aliases the opcodeXxx string constants above by
// pointer -- it does not re-type their text -- so it can never drift from
// the canonical definitions in opcodes.cpp. Each entry retains the
// .rslo-text form ("\tmnemonic<padding>"); use stripOpcodeMnemonic() to
// recover the bare mnemonic for dispatch/comparison. nullptr-terminated.
extern const char *const kAllOpcodeMnemonics[];

// Strips the leading tab and trailing space padding from a raw opcodeXxx
// string, writing the bare mnemonic into `out` (caller-supplied buffer of
// at least `outSize` bytes; 32 is sufficient for every current mnemonic).
void stripOpcodeMnemonic(const char *raw, char *out, int outSize);

// Opcodes confirmed structurally unreachable from any RSL surface syntax
// (zero call sites in src/libshader/compiler/, or a grammar rule that
// hardcodes nullptr for that opcode's dispatch parameter). See
// specs/011-jit-opcode-parity/triage-results.md for the original 11 and
// opcodes.cpp for the inline evidence behind the 4 found during Phase 4's
// post-checkpoint revision. Bare mnemonics (no .rslo padding).
// nullptr-terminated.
extern const char *const kDeadOpcodes[];

#endif
