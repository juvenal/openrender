%{
/**
 * Project: openRender
 *
 * File: rslo.y
 *
 * Description:
 *   Parser file for CShader.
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
//  File				:	rslo.y
//  Classes				:	-
//  Description			:	This is the parser file for CShader
//
////////////////////////////////////////////////////////////////////////
#define DEFOPCODE(name, text, nargs, expr_pre, expr, expr_update, expr_post, params) OPCODE_##name,
#define DEFSHORTOPCODE(name, text, nargs, expr_pre, expr, expr_update, expr_post, params) OPCODE_##name,
#define DEFLINKOPCODE(name, text, nargs) OPCODE_##name,
#define DEFLINKFUNC(name, text, prototype, par) FUNCTION_##name,
#define DEFFUNC(name, text, prototype, expre_pre, expr, expr_update, expr_post, par) FUNCTION_##name,
// DEFPRINTFUNC (GitHub #13): identical to DEFFUNC's expansion for enum
// generation purposes -- only execute.cpp's dispatch behavior differs.
#define DEFPRINTFUNC(name, text, prototype, expre_pre, expr, expr_update, expr_post, par) FUNCTION_##name,
#define DEFLIGHTFUNC(name, text, prototype, expre_pre, expr, expr_update, expr_post, par) FUNCTION_##name,
#define DEFSHORTFUNC(name, text, prototype, expre_pre, expr, expr_update, expr_post, par) FUNCTION_##name,

typedef enum {
#include "scriptFunctions.h"
#include "scriptOpcodes.h"
    OPCODE_NOP
} TRSLObjectCode;

#undef DEFOPCODE
#undef DEFSHORTOPCODE
#undef DEFFUNC
#undef DEFPRINTFUNC
#undef DEFLIGHTFUNC
#undef DEFSHORTFUNC
#undef DEFLINKOPCODE
#undef DEFLINKFUNC

#include <math.h>
#include <mutex>
#include <stdio.h>
#include <string.h>

#include "common/global.h"
#include "common/rsloFormat.h"
#include "common/containers.h"
#include "common/memory.h" // globalArena
#include "shader.h"
#include "shaderBackend.h"
#include "shaderPayload.h"
#include "common/diagnostics.h"
#include "dsoHandle.h"
#include "serviceLookup.h"
#include "rsloPrototypeMatch.h"
#include "ri_config.h"

/////////////////////////////////////////////////////////////////////////////////////
//   First some temporary data structures used during the script parsing


// Some forward definitions
		void							rsloerror(const char *);		// Forward definition for stupid yacc
		int								rslolex(void );				// Forward definition for stupid yacc

		const	char					*initLabel	=	"#!Init";	// The label for the init
		const	char					*codeLabel	=	"#!Code";	// The label for the code

typedef struct TRSLObjectVariable {
	char			name[64];
	int				index;
	int				multiplicity;
	EVariableType	type;
	EVariableClass	container;
	int				uniform;
	CVariable		*variable;
	// Spec 044: a resizable variable is its header slot (eight uniform floats). The operands that name it carry the element's shape: its components,
	// the size of its unit and whether the elements are varying (the TArgument's numItems, bytesPerItem and varyingStep)
	int				resizable;
	int				elementComps;
	int				elementIsString;
	int				elementUniform;
	TRSLObjectVariable		*next;
} TRSLObjectVariable;

typedef struct TRSLObjectLabel {
	char			name[64];
	int				index;
	TArgument		*argument;
	TRSLObjectLabel		*next;
} TRSLObjectLabel;

typedef struct {
	TRSLObjectCode			entryPoint;
	const char		*name;
	int				nargs;
	unsigned int	usedParameters;
} TRSLObjectOpcode;

typedef struct {
	TRSLObjectCode			entryPoint;
	const char		*name;
	const char		*prototype;
	unsigned int	usedParameters;
} TRSLObjectFunction;

#define	DEFOPCODE(name,text,nargs,expr_pre,expr,expr_update,expr_post,params)			{OPCODE_##name,text,nargs,params},
#define	DEFSHORTOPCODE(name,text,nargs,expr_pre,expr,expr_update,expr_post,params)		{OPCODE_##name,text,nargs,params},
#define	DEFLINKOPCODE(name,text,nargs)													{OPCODE_##name,text,nargs,0},
#define	DEFFUNC(name,text,prototype,expr_pre,expr,expr_update,expr_post,par)
#define	DEFLIGHTFUNC(name,text,prototype,expr_pre,expr,expr_update,expr_post,par)
#define	DESHORTFFUNC(name,text,prototype,expr_pre,expr,expr_update,expr_post,par)
#define	DEFLINKFUNC(name,text,prototype,par)

static	TRSLObjectOpcode	opcodes[]	=	{
#include "scriptOpcodes.h"
{	OPCODE_NOP	,	NULL	,	0	,	0	}
};

#undef DEFOPCODE
#undef DEFSHORTOPCODE
#undef DEFLINKOPCODE
#undef DEFFUNC
#undef DEFLIGHTFUNC
#undef DEFSHORTFUNC
#undef DEFLINKFUNC

#define	DEFOPCODE(name,text,nargs,expr_pre,expr,expr_update,expr_post)
#define	DEFSHORTOPCODE(name,text,nargs,expr_pre,expr,expr_update,expr_post)
#define DEFLINKOPCODE(name,text,nargs)
#define	DEFFUNC(name,text,prototype,expr_pre,expr,expr_update,expr_post,par)			{FUNCTION_##name,text,prototype,par},
// DEFPRINTFUNC (GitHub #13): identical to DEFFUNC's expansion here -- only
// execute.cpp's dispatch behavior differs.
#define	DEFPRINTFUNC(name,text,prototype,expr_pre,expr,expr_update,expr_post,par)		{FUNCTION_##name,text,prototype,par},
#define	DEFLIGHTFUNC(name,text,prototype,expr_pre,expr,expr_update,expr_post,par)		{FUNCTION_##name,text,prototype,par},
#define	DEFSHORTFUNC(name,text,prototype,expr_pre,expr,expr_update,expr_post,par)		{FUNCTION_##name,text,prototype,par},
#define	DEFLINKFUNC(name,text,prototype,par)											{FUNCTION_##name,text,prototype,par},
static	TRSLObjectFunction		functions[]	=	{
#include "scriptFunctions.h"
{	OPCODE_NOP	,	NULL	,	NULL	,	0	}
};


#undef DEFOPCODE
#undef DEFSHORTOPCODE
#undef DEFLINKOPCODE
#undef DEFFUNC
#undef DEFPRINTFUNC
#undef DEFSHORTFUNC
#undef DEFLINKFUNC


		////////////////////////////////////////////////////////////////////////////////////////////////////
		//
		//	This structure holds the compiling context
		//
		//
		typedef struct {
				const char				*name;					// Name of the file being parsed
				int						passNumber;				// Current pass number (we make 2 passes)
				int						parsingInit;			// TRUE if we're parsing the init code
				int						numErrors;				// Number of errors encountered during parse
				int						accessorType;			// Accessor type for _interpolatable_ parameters

				// Pass 1
				int						numCode;				// The number of code blocks
				int						numArgument;			// The number of argument blocks
				int						numConstants;			// The number of constants
				int						numVariables;			// The number of variables (local + parameters)
				int						numStrings;				// The number of strings

				int						constantSize;			// Total size required by the constants
				int						varyingSize;			// Total size required by the variables

				int						shaderType;				// Type of the shader

				int						uniform;				// TRUE if the current expression is uniform
				int						opcodeUniform;			// TRUE if the opcode/function is uniform

				// Pass 2
				EVariableType			currentParameterType;	// The type of the current parameter
				int						currentParameterMutable;// TRUE if the current parameter is global or writable
				EVariableClass			currentParameterClass;	// The container class of the current parameter
				int						currentConstant;
				int						currentVariable;
				int						currentString;

				int						currentConstantSize;
				int						currentVaryingSize;

				float					*currentArray;			// Array items go here as we read them
				char					**currentStringArray;	// If the array is string, we this pointer instead
				int						numArrayItemsRemaining;	// Number of array items we're still expecting to read

				char					currentOpcode[64];		// Holds the opcode being parsed
				char					currentPrototype[64];	// Holds the prototype being parsed
				int						currentArgument;		// The current argument number
				unsigned int			usedParameters;			// Used parameters by this shader
				unsigned int			timeGlobals;			// The time bits of usedParameters that a global operand gave (spec 060), never a builtin's row
				int						visibilityEvidence;		// The code resolved a call of shadow, visibility, transmission or environment (spec 041, FR-014)
				TCode					*currentOpcodePlace;	// Points to the code that should holds the opcode
				TArgument				*currentArgumentPlace;	// Points to the current argument that should hold the argument
				int						hasPendingFloat;		// Pass 2: a one-float constant operand whose TArgument is not written yet (see takeCallSite)
				int						pendingFloatConstant;	// Its index in the constant table

				int						codeEntryPoint;			// Indices in the code array for corresponding entry points
				int						initEntryPoint;

				// Spec 044: what the version line and the language marker said (set by the lexer)
				int						fileMajor;
				int						fileMinor;
				int						filePatch;
				int						formatSeen;				// a #!format line was read since the version line
				int						resizableNext;			// the next variable is a resizable one: it takes a header slot (kResizableSlotFloats floats, uniform)
				char					languageVersion[16];	// the marker's value ("2.0"), empty when the object has none

				char					*memory;				// The memory base for the area that's allocated
				TCode					*code;					// Code blocks
				TArgument				*arguments;				// Argument blocks
				char					*constants;				// Constants blocks
				int						*varyingSizes;			// Holds the size of each varying in codes
				char					**strings;				// Strings defined
				void					**constantEntries;		// Where the constant entries are stored

				TRSLObjectVariable				*definedVariables;		// List of defined variables
				TRSLObjectLabel				*labelReferences;		// List of label references
				TRSLObjectLabel				*labelDefinitions;		// List of label definitions
		} TShaderData;

		TShaderData						currentData;

		// The header slot of a resizable variable (runtime-ops.md section 3: 32 bytes at most; an 8-float uniform slot)
		static const int				kResizableSlotFloats	=	8;

		// Spec 044. The three lexer actions: the version line records what the object says, the format line is the language marker and `resizable` takes a header
		// slot. Each refusal goes through rsloerror like the version mismatch of the same lexer, so one message reaches the diagnostics
		static void						formatVersionLine(int major,int minor,int patch) {
			currentData.fileMajor		=	major;
			currentData.fileMinor		=	minor;
			currentData.filePatch		=	patch;
			currentData.formatSeen		=	0;
			currentData.languageVersion[0]	=	'\0';
		}
		static void						formatMarkerLine(const char *text) {
			char	text2[320];
			char	level[16]	=	"";

			if (currentData.fileMinor < RSLO_FORMAT_MINOR_LAYER1) {
				rsloFormatLineTooOldText(text2,sizeof(text2),currentData.fileMajor,currentData.fileMinor,currentData.filePatch);
				rsloerror(text2);
				return;
			}
			if (currentData.formatSeen++ != 0) {
				rsloerror("the object has more than one #!format line");
				return;
			}
			sscanf(text," %15s",level);
			if (strcmp(level,"1.0") != 0 && strcmp(level,"2.0") != 0) {
				rsloFormatMarkerText(text2,sizeof(text2),level);
				rsloerror(text2);
				return;
			}
			strcpy(currentData.languageVersion,level);
		}
		static void						resizableWord() {
			if (currentData.fileMinor < RSLO_FORMAT_MINOR_LAYER1) {
				char	text[320];

				rsloResizableTooOldText(text,sizeof(text),currentData.fileMajor,currentData.fileMinor,currentData.filePatch);
				rsloerror(text);
				return;
			}
			currentData.resizableNext	=	TRUE;
		}
		std::vector<char>				currentStringSlots;		// Per variable: is it a string (becomes the payload's stringSlot)
		std::vector<std::pair<std::string,std::string>>	currentSpaces;	// Spec 052 (E10): parameter name -> the named space its default is written in (becomes CShader::parameterSpaces)
		std::string						pendingSpace;			// The space of the vector default being read (the next parameter takes it)

									///////////////////////////////////////////////////////////////////////
									// Function				:	numComponents
									// Description			:	Returns the number of codes that a particular type takes
									// Return Value			:	Size in codes
									// Comments				:
		static	int					numComponents(EVariableType type) {
										switch(type) {
										case TYPE_FLOAT:
											return	1;
											break;
										case TYPE_COLOR:
											return	3;
											break;
										case TYPE_VECTOR:
											return	3;
											break;
										case TYPE_NORMAL:
											return	3;
											break;
										case TYPE_POINT:
											return	3;
											break;
										case TYPE_MATRIX:
											return	16;
											break;
										case TYPE_QUAD:
											return	4;
											break;
										case TYPE_MPOINT:
											return	16;
											break;
										case TYPE_DOUBLE:
											return	2;
											break;
										case TYPE_STRING:
											return	1;
											break;
										case TYPE_INTEGER:
											return	1;
											break;
										default:
											rsloerror("Unknown type (bug)");
											break;
										}

										return 0;
									}


									///////////////////////////////////////////////////////////////////////
									// Function				:	newVariable
									// Description			:	Add a new variable/parameter
									// Return Value			:	The default area if available
									// Comments				:
		static	void				*newVariable(char *name,EVariableType type,int numItems,int parameter) {
										int		resizableElementComps	=	0;
										int		resizableElementString	=	FALSE;
										int		resizableElementUniform	=	TRUE;
										const	int	isResizable			=	currentData.resizableNext;

										if (isResizable) {
											// A resizable variable is its header slot: eight uniform floats, whatever its element type says (runtime-ops.md section 3). What the
											// element is stays with the variable, for the operands that name it
											resizableElementComps		=	numComponents(type);
											resizableElementString		=	(type == TYPE_STRING);
											resizableElementUniform		=	currentData.uniform;
											currentData.resizableNext	=	FALSE;
											type						=	TYPE_FLOAT;
											numItems					=	kResizableSlotFloats;
											currentData.uniform			=	TRUE;
										}

										const int	numComp			=	numComponents(type);

										switch(currentData.passNumber) {
										case 1:
											currentData.numVariables++;
											if (type == TYPE_STRING)
												currentData.varyingSize		+=	numItems*numComp*sizeof(char*);
											else
												currentData.varyingSize		+=	numItems*numComp*sizeof(float);
											break;
										case 2:
											{
												// Create a new variable
												TRSLObjectVariable	*cVariable	=	new TRSLObjectVariable;

												strcpy(cVariable->name,name);
												cVariable->multiplicity	=	numItems;
												cVariable->type			=	type;
												cVariable->container	=	currentData.currentParameterClass;
												cVariable->uniform		=	currentData.uniform;
												cVariable->variable		=	NULL;
												cVariable->index		=	currentData.currentVariable;
												cVariable->resizable		=	isResizable;
												cVariable->elementComps		=	resizableElementComps;
												cVariable->elementIsString	=	resizableElementString;
												cVariable->elementUniform	=	resizableElementUniform;

												if ((int) currentStringSlots.size() <= currentData.currentVariable)	currentStringSlots.resize(currentData.currentVariable + 1, 0);
												currentStringSlots[currentData.currentVariable]	=	(type == TYPE_STRING);

												if (type == TYPE_STRING)
													currentData.varyingSizes[currentData.currentVariable]	=	numItems*numComp*sizeof(char*);
												else
													currentData.varyingSizes[currentData.currentVariable]	=	numItems*numComp*sizeof(float);

												if (cVariable->uniform)	currentData.varyingSizes[currentData.currentVariable]	=	-currentData.varyingSizes[currentData.currentVariable];

												currentData.currentVariable++;
												if (type == TYPE_STRING)
													currentData.currentVaryingSize	+=	numItems*numComp*sizeof(char*);
												else
													currentData.currentVaryingSize	+=	numItems*numComp*sizeof(float);


												cVariable->next					=	currentData.definedVariables;
												currentData.definedVariables	=	cVariable;

												// Here's the trick part ...
												// If this is a parameter, allocate a parameter entry and make sure it points to the right location
												if (parameter) {
													CVariable	*newVariable;
													CVariable	*gVariable;

													newVariable					=	new CVariable;
													strcpy(newVariable->name,name);
													newVariable->type			=	type;
													newVariable->container		=	currentData.currentParameterClass;
													newVariable->numItems		=	numItems;
													newVariable->numFloats		=	numItems*numComp;
													newVariable->entry			=	cVariable->index;
													newVariable->usageMarker	=	0;
													newVariable->storage		=	currentData.currentParameterMutable	? STORAGE_MUTABLEPARAMETER : STORAGE_PARAMETER;
													if (type == TYPE_STRING) 	newVariable->defaultValue	=	new char*[numItems*numComp];
													else						newVariable->defaultValue	=	new float[numItems*numComp];
													newVariable->accessor		=	currentData.accessorType;
													newVariable->next			=	NULL;
													cVariable->variable			=	newVariable;
													if (!pendingSpace.empty()) {
														currentSpaces.emplace_back(name,pendingSpace);
														pendingSpace.clear();
													}

													// Is this a global variable ?
													gVariable					=	libshader::lookupVariable(name);
													if (gVariable != NULL)	{
														if (gVariable->storage == STORAGE_GLOBAL) {
															// If the variable is actually defined

															if (newVariable->type == gVariable->type &&
																newVariable->numItems == gVariable->numItems &&
																newVariable->numFloats == gVariable->numFloats &&
																!(cVariable->uniform ^ ((gVariable->container == CONTAINER_UNIFORM) || (gVariable->container == CONTAINER_CONSTANT)))
																) {

																// And it matchces the current definition

																newVariable->storage						=	STORAGE_GLOBAL;
																currentData.varyingSizes[cVariable->index]	=	0;		// It takes up no space in the cache

																// Note: the variable index will be re-pointed at the global when init is run
															}
															/*else {
																// This mismatches the predeclared variable.  Issue warning, and continue
																warning(CODE_CONSISTENCY,"Parameter \"%s\" in shader \"%s\" mismatches predeclared variable\n",gVariable->name,currentData.name);
															}*/
														}
													} //If so, then lets ensure we don't delete it by taking a copy

													return	newVariable->defaultValue;
												}
											}
											break;
										default:
											break;
										}

										return NULL;
									}

									///////////////////////////////////////////////////////////////////////
									// Function				:	flushPendingFloat
									// Description			:	Write the TArgument of a deferred one-float constant operand
									// Return Value			:	-
									// Comments				:	A single float constant may turn out to be the call-site ordinal of a
									//							stochastic instruction, which has no TArgument (pass 1 does not count it).
									//							So pass 2 does not write that TArgument until the operand after it, or the
									//							end of the statement, shows it is an ordinary one. The constant itself is
									//							stored at once, so the constant table does not change.
		static	void				flushPendingFloat() {
										if (currentData.passNumber != 2 || !currentData.hasPendingFloat)	return;

										assert(currentData.currentArgumentPlace < currentData.arguments + currentData.numArgument);

										currentData.currentArgumentPlace->numItems		=	1;
										currentData.currentArgumentPlace->bytesPerItem	=	sizeof(float);
										currentData.currentArgumentPlace->index			=	(unsigned short) currentData.pendingFloatConstant;
										currentData.currentArgumentPlace->accessor		=	SL_IMMEDIATE_OPERAND;
										currentData.currentArgumentPlace->varyingStep	=	0;
										currentData.currentArgumentPlace++;
										currentData.currentArgument++;
										currentData.hasPendingFloat						=	FALSE;
									}

									///////////////////////////////////////////////////////////////////////
									// Function				:	addStringReference
									// Description			:	Add a reference to a string
									// Return Value			:	-
									// Comments				:
		static	void				addStringReference(char **items,int numItems) {
										int	i;

										switch(currentData.passNumber) {
										case 1:
											currentData.numArgument		+=	1;							// Add one argument
											currentData.numConstants	+=	1;							// We have one more constant
											currentData.numStrings		+=	numItems;					// Reserve numItems strings
											currentData.constantSize	+=	numItems*sizeof(char *);	// This is the final constant size we consume
											break;
										case 2:
											assert(currentData.currentConstant < 65535);
											flushPendingFloat();
											assert(currentData.currentArgumentPlace < currentData.arguments + currentData.numArgument);

											char	**dest;

											currentData.currentArgumentPlace->numItems									=	numItems;
											currentData.currentArgumentPlace->bytesPerItem								=	sizeof(char *);
											currentData.currentArgumentPlace->index										=	(unsigned short) currentData.currentConstant;
											currentData.currentArgumentPlace->accessor									=	SL_IMMEDIATE_OPERAND;
											currentData.currentArgumentPlace->varyingStep								=	0;
											currentData.constantEntries[currentData.currentConstant]					=	currentData.constants + currentData.currentConstantSize;
											dest																		=	(char **) currentData.constantEntries[currentData.currentConstant];
											currentData.currentConstant++;
											currentData.currentArgumentPlace++;
											currentData.currentArgument++;
											currentData.currentConstantSize	+=	numItems*sizeof(char *);

											// Acturally record the strings
											for (i=0;i<numItems;i++)
												dest[i]	=	currentData.strings[currentData.currentString++]	=	strdup(items[i]);

											break;
										default:
											break;
										}
									}


									///////////////////////////////////////////////////////////////////////
									// Function				:	addFloatReference
									// Description			:	Add a reference to a float
									// Return Value			:	-
									// Comments				:
		static	void				addFloatReference(float *items,int numItems) {
										int	i;
										switch(currentData.passNumber) {
											case 1:
												currentData.numArgument		+=	1;
												currentData.numConstants	+=	1;
												currentData.constantSize	+=	numItems*sizeof(float);
												break;
											case 2:
												assert(currentData.currentConstant < 65536);
												flushPendingFloat();

												float	*dest;

												if (numItems == 1) {
													// Might be a call-site ordinal: write its TArgument later (flushPendingFloat, takeCallSite)
													currentData.hasPendingFloat			=	TRUE;
													currentData.pendingFloatConstant	=	currentData.currentConstant;
												} else {
													assert(currentData.currentArgumentPlace < currentData.arguments + currentData.numArgument);

													currentData.currentArgumentPlace->numItems						=	numItems;
													currentData.currentArgumentPlace->bytesPerItem					=	sizeof(float);
													currentData.currentArgumentPlace->index							=	(unsigned short) currentData.currentConstant;
													currentData.currentArgumentPlace->accessor						=	SL_IMMEDIATE_OPERAND;
													currentData.currentArgumentPlace->varyingStep					=	0;
													currentData.currentArgumentPlace++;
													currentData.currentArgument++;
												}
												currentData.constantEntries[currentData.currentConstant]		=	currentData.constants + currentData.currentConstantSize;
												dest															=	(float *) currentData.constantEntries[currentData.currentConstant];
												currentData.currentConstant++;
												currentData.currentConstantSize	+=	numItems*sizeof(float);

												for (i=0;i<numItems;i++) dest[i]	=	items[i];

												break;
											default:
												break;
											}
										}

										///////////////////////////////////////////////////////////////////////
										// Function				:	addVariableReference
										// Description			:	Add a reference to a variable/parameter
										// Return Value			:	-
										// Comments				:
		static	void					addVariableReference(char *name) {
											CVariable		*var;
											TRSLObjectVariable		*cVariable;

											switch(currentData.passNumber) {
											case 1:
												currentData.numArgument	+=	1;
												break;
											case 2:
												flushPendingFloat();
												assert(currentData.currentArgumentPlace < currentData.arguments + currentData.numArgument);
												currentData.currentArgument++;

												// Search the variables
												for (cVariable=currentData.definedVariables;cVariable!=NULL;cVariable=cVariable->next) {
													if (strcmp(cVariable->name,name) == 0) {

														// If this is a global parameter, let the next section deal with it
														if (cVariable->variable) {
															// in init, we treat the global as a parameter, but in the init phase, it's a local varying
															if ((cVariable->variable->storage == STORAGE_GLOBAL) && !currentData.parsingInit) continue;
														}

														assert(cVariable->index < 65536);

														currentData.currentArgumentPlace->index			=	(unsigned short) cVariable->index;
														if (cVariable->resizable) {
															// A header: the operand carries the element's shape; the instruction is a varying one when the elements are
															currentData.currentArgumentPlace->numItems		=	cVariable->elementComps;
															currentData.currentArgumentPlace->bytesPerItem	=	(cVariable->elementIsString ? sizeof(char *) : sizeof(float));
															currentData.currentArgumentPlace->accessor		=	SL_VARYING_OPERAND;
															currentData.currentArgumentPlace->varyingStep	=	(cVariable->elementUniform ? 0 : cVariable->elementComps);
															currentData.currentArgumentPlace++;

															if (!cVariable->elementUniform)
																currentData.opcodeUniform									=	FALSE;

															return;
														}
														currentData.currentArgumentPlace->numItems		=	cVariable->multiplicity*numComponents(cVariable->type);
														currentData.currentArgumentPlace->bytesPerItem	=	(cVariable->type == TYPE_STRING ? sizeof(char *) : sizeof(float));
														currentData.currentArgumentPlace->accessor		=	SL_VARYING_OPERAND;
														currentData.currentArgumentPlace->varyingStep	=	(cVariable->uniform ? 0 : currentData.currentArgumentPlace->numItems);
														currentData.currentArgumentPlace++;

														if (cVariable->uniform == FALSE)
															currentData.opcodeUniform									=	FALSE;

														return;
													}
												}

												var	=	libshader::lookupVariable(name);

												if (var != NULL) {
													currentData.usedParameters										|=	var->usageMarker;
													currentData.timeGlobals											|=	var->usageMarker & (PARAMETER_TIME | PARAMETER_DTIME | PARAMETER_DPDTIME);

													assert(var->entry < 65536);

													currentData.currentArgumentPlace->index			=	(unsigned short) var->entry;
													currentData.currentArgumentPlace->numItems		=	var->numFloats;
													currentData.currentArgumentPlace->bytesPerItem	=	(var->type == TYPE_STRING ? sizeof(char *) : sizeof(float));
													currentData.currentArgumentPlace->accessor		=	SL_GLOBAL_OPERAND;

													if ((var->container != CONTAINER_UNIFORM) && (var->container != CONTAINER_CONSTANT)) {
														currentData.opcodeUniform						=	FALSE;
														currentData.currentArgumentPlace->varyingStep	=	currentData.currentArgumentPlace->numItems;
													} else {
														currentData.currentArgumentPlace->varyingStep	=	0;
													}

													currentData.currentArgumentPlace++;
												} else {
													rsloerror("Unknown variable");
												}

												break;
											default:
												break;
											}
										}

										///////////////////////////////////////////////////////////////////////
										// Function				:	setOpcode
										// Description			:	Find/Set an opcode/function
										// Return Value			:	-
										// Comments				:
									///////////////////////////////////////////////////////////////////////
									// Function				:	takeCallSite
									// Description			:	The stochastic instructions of format 1.1 end in
									//							their call-site ordinal (spec 039). Remove it from
									//							the argument list, so that the opcode lookup and the
									//							optional parameter pairs of trace() and friends see
									//							the arguments they always did, and keep its value.
									// Return Value			:	The ordinal (0 for an instruction without one)
									// Comments				:	Must run in both passes, before setOpcode(), so that
									//							the pass-1 counts and the pass-2 layout agree
		static	unsigned short			takeCallSite() {
											static const char *stochastic[] = {"random","urandom","trace","transmission","visibility","gatherHeader","occlusion","indirectdiffuse","illuminance","texture","environment","shadow",NULL};
											int	i;

											for (i=0;stochastic[i]!=NULL;i++)
												if (strcmp(stochastic[i],currentData.currentOpcode) == 0)
													break;
											if (stochastic[i] == NULL) {
												flushPendingFloat();
												return 0;
											}

											switch(currentData.passNumber) {
											case 1:
												// The ordinal was counted as one float argument. Its constant stays
												// reserved (pass 2 stores it before it can tell it is the call site),
												// so that the constant tables are sized as pass 2 fills them.
												currentData.numArgument		-=	1;
												break;
											case 2:
												{
													// The call-site ordinal is the last operand, a float constant whose
													// TArgument was never written (it has no slot: see flushPendingFloat)
													if (!currentData.hasPendingFloat) {
														rsloerror("Missing call-site operand");
														return 0;
													}

													// The constant itself stays where pass 2 stored it, unreferenced
													const float	*value	=	(const float *) currentData.constantEntries[currentData.pendingFloatConstant];
													const unsigned short	ordinal	=	(unsigned short) *value;

													currentData.hasPendingFloat	=	FALSE;
													return ordinal;
												}
											default:
												break;
											}

											return 0;
										}

		static	void					setOpcode() {
											switch(currentData.passNumber) {
											case 1:
												break;
											case 2:
												// Is this an opcode or function
												if (currentData.currentPrototype[0] == '~') {
													TRSLObjectCode	opcode;
													int		i;

													for(i=0;opcodes[i].name != NULL;i++) {
														if (strcmp(opcodes[i].name,currentData.currentOpcode) == 0)
															if (opcodes[i].nargs == currentData.currentArgument) {
																opcode	=	opcodes[i].entryPoint;
																break;
															}
													}

													if (opcodes[i].name == NULL)
														rsloerror("Unknown opcode");
													else {
														assert((currentData.currentArgument+2) < 256);
														assert((currentData.opcodeUniform) < 256);

														// Save the opcode
														currentData.usedParameters						|=	opcodes[i].usedParameters;
														currentData.currentOpcodePlace->opcode			=	(int) opcode;
														currentData.currentOpcodePlace->numArguments	=	(unsigned char) (currentData.currentArgument);
														currentData.currentOpcodePlace->uniform			=	(unsigned char) (currentData.opcodeUniform);
														currentData.currentOpcodePlace++;
													}
												} else {
													int			i;
													TRSLObjectCode		opcode;

													for(i=0;functions[i].name != NULL;i++) {
														if (strcmp(functions[i].name,currentData.currentOpcode) == 0) {
															// Exact or pattern match (see rsloPrototypeMatch.h)
															if (libshader::rsloPrototypeMatches(functions[i].prototype,currentData.currentPrototype)) {
																currentData.usedParameters	|=	functions[i].usedParameters;
																opcode						=	functions[i].entryPoint;
																// spec 041: all four are functions, never opcodes, so this branch sees every form (the four-point shadow included)
																if (strcmp(functions[i].name,"shadow") == 0 || strcmp(functions[i].name,"visibility") == 0 || strcmp(functions[i].name,"transmission") == 0 || strcmp(functions[i].name,"environment") == 0)
																	currentData.visibilityEvidence = TRUE;
																break;
															}
														}
													}

													// Save the opcode
													if (functions[i].name != NULL) {
														assert((currentData.currentArgument+2) < 256);
														assert(currentData.opcodeUniform < 256);

														currentData.currentOpcodePlace->opcode				=	(int) opcode;
														currentData.currentOpcodePlace->numArguments		=	(unsigned char) (currentData.currentArgument);
														currentData.currentOpcodePlace->uniform				=	(unsigned char) (currentData.opcodeUniform);
														currentData.currentOpcodePlace++;
													} else {
														// Allright, we could not find the function, check the DSO shaders
														CDSO	*dso;

														// See if this is a DSO function
														if ((dso = libshader::lookupDSO(currentData.currentOpcode,currentData.currentPrototype)) != NULL) {

															// We have the DSO
															if (currentData.currentPrototype[0] == 'o')		currentData.currentOpcodePlace->opcode	=	FUNCTION_DSO_VOID;
															else											currentData.currentOpcodePlace->opcode	=	FUNCTION_DSO;

															currentData.currentOpcodePlace->numArguments	=	(unsigned char) (currentData.currentArgument);
															currentData.currentOpcodePlace->uniform			=	(unsigned char) (currentData.opcodeUniform);
															currentData.currentOpcodePlace->dso				=	dso;
															currentData.currentOpcodePlace++;
														} else {
															rsloerror("Unknown function");
														}
													}
												}
												break;
											default:
												break;
											}
										}


									///////////////////////////////////////////////////////////////////////
									// Function				:	newLabel
									// Description			:	Create a new label definition/reference
									// Return Value			:	-
									// Comments				:
		static	void				newLabel(const char *name,int reference) {
										switch(currentData.passNumber) {
										case 1:
											if (reference)
												currentData.numArgument++;
											break;
										case 2:
											{
												TRSLObjectLabel	*cLabel	=	new TRSLObjectLabel;

												strcpy(cLabel->name,name);
												cLabel->index	=	(int) (currentData.currentOpcodePlace - currentData.code);

												if (reference) {
													flushPendingFloat();
													assert(currentData.currentArgumentPlace < currentData.arguments + currentData.numArgument);
													cLabel->next					=	currentData.labelReferences;
													currentData.labelReferences		=	cLabel;
													cLabel->argument				=	currentData.currentArgumentPlace++;
													currentData.currentArgument++;
												} else {
													TRSLObjectLabel	*tLabel;

													for (tLabel=currentData.labelDefinitions;tLabel!=NULL;tLabel=tLabel->next) {
														if (strcmp(tLabel->name,cLabel->name) == 0) {
															rsloerror("Duplicate label definition\n");
														}
													}

													cLabel->argument				=	NULL;
													cLabel->next					=	currentData.labelDefinitions;
													currentData.labelDefinitions	=	cLabel;
												}
											}
											break;
										default:
											break;
										}
									}

									// Some forward references
		void						reset();
		void						alloc();
		CShader						*shaderCreate(const char *);
		int							getVariable(char *);
		int							getOpcode(char *,int);
		int							getFunction(char *,char *,int *ps = NULL);
		void						*newVariable(char *,int,int,int,int m=1);
		TRSLObjectLabel					*newLabelDef(char *,int);
		TRSLObjectLabel					*newLabelRef(char *,int);
%}
%union rsloval {
	float	real;
	char	*string;
	matrix	m;
	vector	v;
}

// Some tokens
%token	 SCRL_PARAMETERS
%token	 SCRL_VARIABLES
%token	 SCRL_OUTPUT
%token	 SCRL_VARYING
%token	 SCRL_UNIFORM
%token	 SCRL_RESIZABLE
%token	 SCRL_FLOAT
%token	 SCRL_COLOR
%token	 SCRL_VECTOR
%token	 SCRL_NORMAL
%token	 SCRL_POINT
%token	 SCRL_MATRIX
%token	 SCRL_STRING

%token	 SCRL_SURFACE
%token	 SCRL_DISPLACEMENT
%token	 SCRL_IMAGER
%token	 SCRL_LIGHTSOURCE
%token	 SCRL_VOLUME
%token	 SCRL_GENERIC

%token	 SCRL_DSO

%token	 SCRL_INIT
%token	 SCRL_CODE

%token	 SCRL_DOT
%token	 SCRL_COLON
%token	 SCRL_EQUAL
%token	 SCRL_OPEN_PARANTHESIS
%token	 SCRL_CLOSE_PARANTHESIS
%token	 SCRL_OPEN_SQR_PARANTHESIS
%token	 SCRL_CLOSE_SQR_PARANTHESIS
%token	 SCRL_COMMA
%token   SCRL_NL

%token<string>	SCRL_TEXT_VALUE
%token<string>	SCRL_IDENTIFIER_VALUE
%token<string>	SCRL_LABEL_VALUE
%token<real>	SCRL_FLOAT_VALUE
%type<v>		rsloVectorIn
%type<v>		rsloVector
%type<v>		rsloVectorValue
%%
start:
				rsloType
				rsloParameterDefinitions
				rsloVariableDefinitions
				rsloInit
				rsloCode
				rsloEmptySpace
				;

rsloEmptySpace:
				|
				SCRL_NL
				rsloEmptySpace
				;

rsloVectorIn:		SCRL_EQUAL
				SCRL_TEXT_VALUE
				SCRL_FLOAT_VALUE
				{
					if (currentData.passNumber == 2)	pendingSpace	=	$2;
					$$[0]	=	$3;
					$$[1]	=	$3;
					$$[2]	=	$3;
				}
				|
				SCRL_EQUAL
				SCRL_TEXT_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					if (currentData.passNumber == 2)	pendingSpace	=	$2;
					$$[0]	=	$4;
					$$[1]	=	$5;
					$$[2]	=	$6;
				}
				|
				SCRL_EQUAL
				SCRL_FLOAT_VALUE
				{
					$$[0]	=	$2;
					$$[1]	=	$2;
					$$[2]	=	$2;
				}
				|
				SCRL_EQUAL
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					$$[0]	=	$3;
					$$[1]	=	$4;
					$$[2]	=	$5;
				}
				|
				{
					$$[0]	=	0;
					$$[1]	=	0;
					$$[2]	=	0;
				}
				;

rsloVector:		rsloVectorIn
				{
					$$[0]	=	$1[0];
					$$[1]	=	$1[1];
					$$[2]	=	$1[2];
				}
				;

rsloType:
				SCRL_SURFACE
				SCRL_NL
				{
					currentData.shaderType		=	SL_SURFACE;
					currentData.accessorType 	=	ACCESSOR_SURFACE;
				}
				|
				SCRL_DISPLACEMENT
				SCRL_NL
				{
					currentData.shaderType		=	SL_DISPLACEMENT;
					currentData.accessorType	=	ACCESSOR_DISPLACEMENT;
				}
				|
				SCRL_LIGHTSOURCE
				SCRL_NL
				{
					currentData.shaderType		=	SL_LIGHTSOURCE;
					// Note: we don't set accessorType because you can't interpolate into
					// light shader parameters
				}
				|
				SCRL_VOLUME
				SCRL_NL
				{
					currentData.shaderType		=	SL_ATMOSPHERE;
					currentData.accessorType	=	ACCESSOR_ATMOSPHERE;
					// Note: we can assume the accessor is atmosphere as that's the only
					// volume shader that can be interpolated into
				}
				|
				SCRL_IMAGER
				SCRL_NL
				{
					currentData.shaderType		=	SL_IMAGER;
				}
				;

rsloParameterDefinitions:
				SCRL_PARAMETERS
				SCRL_COLON
				SCRL_NL
				rsloParameters
				;

rsloParameters:
				rsloParameters
				rsloParameter
				SCRL_NL
				|
				;

rsloContainer:
				SCRL_UNIFORM
				{
					currentData.currentParameterClass	=	CONTAINER_UNIFORM;
					currentData.currentParameterMutable	=	FALSE;
					currentData.uniform					=	TRUE;
				}
				|
				SCRL_VARYING
				{
					currentData.currentParameterClass	=	CONTAINER_VARYING;
					currentData.currentParameterMutable	=	FALSE;
					currentData.uniform					=	FALSE;
				}
				|
				SCRL_OUTPUT
				SCRL_UNIFORM
				{
					currentData.currentParameterClass	=	CONTAINER_UNIFORM;
					currentData.currentParameterMutable	=	TRUE;
					currentData.uniform					=	TRUE;
				}
				|
				SCRL_OUTPUT
				SCRL_VARYING
				{
					currentData.currentParameterClass	=	CONTAINER_VARYING;
					currentData.currentParameterMutable	=	TRUE;
					currentData.uniform					=	FALSE;
				}
				|
				SCRL_OUTPUT
				{
					currentData.currentParameterClass	=	CONTAINER_UNIFORM;
					currentData.currentParameterMutable	=	TRUE;
					currentData.uniform					=	TRUE;
				}
				|
				{
					currentData.currentParameterClass	=	CONTAINER_UNIFORM;
					currentData.currentParameterMutable	=	FALSE;
					currentData.uniform					=	TRUE;
				}
				;


rsloParameter:
				rsloContainer
				rsloAParameter
				;


rsloAParameter:
				rsloFloatParameter
				|
				rsloStringParameter
				|
				rsloColorParameter
				|
				rsloVectorParameter
				|
				rsloNormalParameter
				|
				rsloPointParameter
				|
				rsloMatrixParameter
				;


rsloFloatParameter:
				SCRL_FLOAT
				SCRL_IDENTIFIER_VALUE
				SCRL_EQUAL
				SCRL_FLOAT_VALUE
				{
					float	*def	=	(float *) newVariable($2,TYPE_FLOAT,1,TRUE);

					if (def != NULL) {
						def[0]	=	$4;
					}
				}
				|
				SCRL_FLOAT
				SCRL_IDENTIFIER_VALUE
				{
					float	*def	=	(float *) newVariable($2,TYPE_FLOAT,1,TRUE);

					if (def != NULL) {
						def[0]		=	0;
					}
				}
				|
				SCRL_FLOAT
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				SCRL_EQUAL
				{
					float	*def	=	(float *) newVariable($2,TYPE_FLOAT,(int) $4,TRUE);

					if (def != NULL) {
						int	i;

						for (i=0;i<(int) $4;i++)
							def[i]	=	0;

						currentData.currentArray = def;
					}

					currentData.numArrayItemsRemaining = (int) $4;
				}
				rsloFloatArrayInitializer
				|
				SCRL_FLOAT
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					float	*def	=	(float *) newVariable($2,TYPE_FLOAT,(int) $4,TRUE);

					if (def != NULL) {
						int	i;

						for (i=0;i<(int) $4;i++)
							def[i]	=	0;
					}
				}
				;


rsloFloatArrayInitializer:
				SCRL_OPEN_SQR_PARANTHESIS
				rsloFloatArrayInitializerItems
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					if(currentData.numArrayItemsRemaining){
						rsloerror("Wrong number of items in array initializer\n");
					}
				}
				;

rsloFloatArrayInitializerItems:
				rsloFloatArrayInitializerItems
				SCRL_FLOAT_VALUE
				{
					if(currentData.numArrayItemsRemaining > 0){
						if(currentData.currentArray){
							*currentData.currentArray++ = $2;
						}
						currentData.numArrayItemsRemaining--;
					} else{
						rsloerror("Wrong number of items in array initializer\n");
					}
				}
				|
				;


rsloStringParameter:
				SCRL_STRING
				SCRL_IDENTIFIER_VALUE
				{
					char	**def	=	(char **) newVariable($2,TYPE_STRING,1,TRUE);

					switch(currentData.passNumber) {
					case 1:
						currentData.numStrings++;
						break;
					case 2:
						if (def != NULL) {
							*def	=	currentData.strings[currentData.currentString++]	=	strdup("*");
						}
						break;
					default:
						break;
					}
				}
				|
				SCRL_STRING
				SCRL_IDENTIFIER_VALUE
				SCRL_EQUAL
				SCRL_TEXT_VALUE
				{
					char	**def	=	(char **) newVariable($2,TYPE_STRING,1,TRUE);

					switch(currentData.passNumber) {
					case 1:
						currentData.numStrings++;
						break;
					case 2:
						if (def != NULL) {
							*def	=	currentData.strings[currentData.currentString++]	=	strdup($4);
						}
						break;
					default:
						break;
					}
				}
				|
				SCRL_STRING
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				SCRL_EQUAL
				{
					char	**def	=	(char **) newVariable($2,TYPE_STRING,(int) $4,TRUE);

					switch(currentData.passNumber) {
					case 1:
						currentData.numStrings += (int) $4;
						break;
					case 2:
						if (def != NULL) {
							int	i;

							for (i=0;i<(int) $4;i++)
								def[i]	=	NULL;

							currentData.currentStringArray = def;
						}
						break;
					default:
						break;
					}

					currentData.numArrayItemsRemaining = (int) $4;
				}
				rsloStringArrayInitializer
				|
				SCRL_STRING
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					char	**def	=	(char **) newVariable($2,TYPE_STRING,(int) $4,TRUE);

					if (def != NULL) {
						int	i;

						for (i=0;i<(int) $4;i++)
							def[i]	=	NULL;
					}
				}

rsloStringArrayInitializer:
				SCRL_OPEN_SQR_PARANTHESIS
				rsloStringArrayInitializerItems
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					if(currentData.numArrayItemsRemaining){
						rsloerror("Wrong number of items in array initializer\n");
					}
				}
				;

rsloStringArrayInitializerItems:
				rsloStringArrayInitializerItems
				SCRL_TEXT_VALUE
				{
					if(currentData.numArrayItemsRemaining > 0){
						// Pass 2 only: currentStringArray is set by the declaration then (it is the string array's own pointer, not currentArray's)
						if(currentData.currentStringArray){
							*currentData.currentStringArray++	=	currentData.strings[currentData.currentString++]	=	strdup($2);
						}
						currentData.numArrayItemsRemaining--;
					}
					else{
						rsloerror("Wrong number of items in array initializer\n");
					}
				}
				|
				;


rsloColorParameter:
				SCRL_COLOR
				SCRL_IDENTIFIER_VALUE
				{
					currentData.currentParameterType	=	TYPE_COLOR;
				}
				rsloVector
				{
					float	*def	=	(float *) newVariable($2,currentData.currentParameterType,1,TRUE);

					if (def != NULL) {
						movvv(def,$4);
					}
				}
				|
				SCRL_COLOR
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				SCRL_EQUAL
				{
					float	*def	=	(float *) newVariable($2,TYPE_COLOR,(int) $4,TRUE);

					if(def != NULL)
						currentData.currentArray = def;
					currentData.numArrayItemsRemaining = (int) $4;
				}
				rsloVectorArrayInitializer
				|
				SCRL_COLOR
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					(void)newVariable($2,TYPE_COLOR,(int) $4,TRUE);
				}
				;

rsloVectorParameter:
				SCRL_VECTOR
				SCRL_IDENTIFIER_VALUE
				{
					currentData.currentParameterType	=	TYPE_VECTOR;
				}
				rsloVector
				{
					float	*def	=	(float *) newVariable($2,currentData.currentParameterType,1,TRUE);

					if (def != NULL) {
						movvv(def,$4);
					}
				}
				|
				SCRL_VECTOR
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				SCRL_EQUAL
				{
					float	*def	=	(float *) newVariable($2,TYPE_VECTOR,(int) $4,TRUE);

					if(def != NULL) {
						currentData.currentArray = def;
					}

					currentData.numArrayItemsRemaining = (int) $4;
				}
				rsloVectorArrayInitializer
				|
				SCRL_VECTOR
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					(void)newVariable($2,TYPE_VECTOR,(int) $4,TRUE);
				}
				;

rsloNormalParameter:
				SCRL_NORMAL
				SCRL_IDENTIFIER_VALUE
				{
					currentData.currentParameterType	=	TYPE_NORMAL;
				}
				rsloVector
				{
					float	*def	=	(float *) newVariable($2,currentData.currentParameterType,1,TRUE);

					if (def != NULL) {
						movvv(def,$4);
					}
				}
				|
				SCRL_NORMAL
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				SCRL_EQUAL
				{
					float	*def	=	(float *) newVariable($2,TYPE_NORMAL,(int) $4,TRUE);

					if(def != NULL) {
						currentData.currentArray = def;
					}

					currentData.numArrayItemsRemaining = (int) $4;
				}
				rsloVectorArrayInitializer
				|
				SCRL_NORMAL
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					(void)newVariable($2,TYPE_NORMAL,(int) $4,TRUE);
				}
				;

rsloPointParameter:
				SCRL_POINT
				SCRL_IDENTIFIER_VALUE
				{
					currentData.currentParameterType	=	TYPE_POINT;
				}
				rsloVector
				{
					float	*def	=	(float *)newVariable($2,currentData.currentParameterType,1,TRUE);

					if (def != NULL) {
						movvv(def,$4);
					}
				}
				|
				SCRL_POINT
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				SCRL_EQUAL
				{
					float	*def	=	(float *) newVariable($2,TYPE_POINT,(int) $4,TRUE);

					if(def != NULL) {
						currentData.currentArray = def;
					}

					currentData.numArrayItemsRemaining = (int) $4;
				}
				rsloVectorArrayInitializer
				|
				SCRL_POINT
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					(void)newVariable($2,TYPE_POINT,(int) $4,TRUE);
				}
				;

rsloVectorValue:	SCRL_TEXT_VALUE
				SCRL_FLOAT_VALUE
				{
					$$[0]	=	$2;
					$$[1]	=	$2;
					$$[2]	=	$2;
				}
				|
				SCRL_TEXT_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					$$[0]	=	$3;
					$$[1]	=	$4;
					$$[2]	=	$5;
				}
				|
				SCRL_FLOAT_VALUE
				{
					$$[0]	=	$1;
					$$[1]	=	$1;
					$$[2]	=	$1;
				}
				|
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					$$[0]	=	$2;
					$$[1]	=	$3;
					$$[2]	=	$4;
				}
				;


rsloVectorArrayInitializer:
				SCRL_OPEN_SQR_PARANTHESIS
				rsloVectorArrayInitializerItems
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					if(currentData.numArrayItemsRemaining){
						rsloerror("Wrong number of items in array initializer\n");
					}
				}
				;

rsloVectorArrayInitializerItems:
				rsloVectorArrayInitializerItems
				rsloVectorValue
				{

					if(currentData.numArrayItemsRemaining > 0){
						if(currentData.currentArray){
							movvv(currentData.currentArray,$2);
							currentData.currentArray += 3;
						}
						currentData.numArrayItemsRemaining--;
					} else{
						rsloerror("Wrong number of items in array initializer\n");
					}
				}
				|
				;


rsloMatrixParameter:
				SCRL_MATRIX
				SCRL_IDENTIFIER_VALUE
				SCRL_EQUAL
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					float	*def	=	(float *) newVariable($2,TYPE_MATRIX,1,TRUE);

					if (def != NULL) {
						def[0]		=	$5;
						def[1]		=	$6;
						def[2]		=	$7;
						def[3]		=	$8;
						def[4]		=	$9;
						def[5]		=	$10;
						def[6]		=	$11;
						def[7]		=	$12;
						def[8]		=	$13;
						def[9]		=	$14;
						def[10]		=	$15;
						def[11]		=	$16;
						def[12]		=	$17;
						def[13]		=	$18;
						def[14]		=	$19;
						def[15]		=	$20;
					}
				}
				|
				SCRL_MATRIX
				SCRL_IDENTIFIER_VALUE
				SCRL_EQUAL
				SCRL_FLOAT_VALUE
				{
					float	*def	=	(float *) newVariable($2,TYPE_MATRIX,1,TRUE);

					if (def != NULL) {
						def[0]		=	$4;
						def[1]		=	0;
						def[2]		=	0;
						def[3]		=	0;
						def[4]		=	0;
						def[5]		=	$4;
						def[6]		=	0;
						def[7]		=	0;
						def[8]		=	0;
						def[9]		=	0;
						def[10]		=	$4;
						def[11]		=	0;
						def[12]		=	0;
						def[13]		=	0;
						def[14]		=	0;
						def[15]		=	1;
					}
				}
				|
				SCRL_MATRIX
				SCRL_IDENTIFIER_VALUE
				{
					float	*def	=	(float *) newVariable($2,TYPE_MATRIX,1,TRUE);

					if (def != NULL) {
						def[0]		=	1;
						def[1]		=	0;
						def[2]		=	0;
						def[3]		=	0;
						def[4]		=	0;
						def[5]		=	1;
						def[6]		=	0;
						def[7]		=	0;
						def[8]		=	0;
						def[9]		=	0;
						def[10]		=	1;
						def[11]		=	0;
						def[12]		=	0;
						def[13]		=	0;
						def[14]		=	0;
						def[15]		=	1;
					}
				}
				|
				SCRL_MATRIX
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				SCRL_EQUAL
				{
					float	*def	=	(float *) newVariable($2,TYPE_MATRIX,(int) $4,TRUE);

					if (def != NULL) {
						int	i;

						for (i=0;i<((int) $4)*16;i++)
							def[i]	=	0;

						currentData.currentArray = def;
					}

					currentData.numArrayItemsRemaining = (int) $4;
				}
				rsloMatrixArrayInitializer
				|
				SCRL_MATRIX
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					float	*def	=	(float *) newVariable($2,TYPE_MATRIX,(int) $4,TRUE);

					if (def != NULL) {
						int	i;

						for (i=0;i<((int) $4)*16;i++)
							def[i]	=	0;
					}
				}
				;


rsloMatrixArrayInitializer:
				SCRL_OPEN_SQR_PARANTHESIS
				rsloMatrixArrayInitializerItems
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					if(currentData.numArrayItemsRemaining){
						rsloerror("Wrong number of items in array initializer\n");
					}
				}
				;

rsloMatrixArrayInitializerItems:
				rsloMatrixArrayInitializerItems
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					if(currentData.numArrayItemsRemaining > 0){
						if(currentData.currentArray){
							currentData.currentArray[0] = $3;
							currentData.currentArray[1] = $4;
							currentData.currentArray[2] = $5;
							currentData.currentArray[3] = $6;
							currentData.currentArray[4] = $7;
							currentData.currentArray[5] = $8;
							currentData.currentArray[6] = $9;
							currentData.currentArray[7] = $10;
							currentData.currentArray[8] = $11;
							currentData.currentArray[9] = $12;
							currentData.currentArray[10] = $13;
							currentData.currentArray[11] = $14;
							currentData.currentArray[12] = $15;
							currentData.currentArray[13] = $16;
							currentData.currentArray[14] = $17;
							currentData.currentArray[15] = $18;

							currentData.currentArray += 16;
						}
						currentData.numArrayItemsRemaining--;
					}
					else{
						rsloerror("Wrong number of items in array initializer\n");
					}
				}
				|
				rsloMatrixArrayInitializerItems
				SCRL_FLOAT_VALUE
				{
					if(currentData.numArrayItemsRemaining > 0){
						if(currentData.currentArray){
							currentData.currentArray[0] = $2;
							currentData.currentArray[1] = 0;
							currentData.currentArray[2] = 0;
							currentData.currentArray[3] = 0;
							currentData.currentArray[4] = 0;
							currentData.currentArray[5] = $2;
							currentData.currentArray[6] = 0;
							currentData.currentArray[7] = 0;
							currentData.currentArray[8] = 0;
							currentData.currentArray[9] = 0;
							currentData.currentArray[10] = $2;
							currentData.currentArray[11] = 0;
							currentData.currentArray[12] = 0;
							currentData.currentArray[13] = 0;
							currentData.currentArray[14] = 0;
							currentData.currentArray[15] = 1;

							currentData.currentArray += 16;
						}
						currentData.numArrayItemsRemaining--;
					}
					else{
						rsloerror("Wrong number of items in array initializer\n");
					}
				}
				|
				;


rsloVariableDefinitions:
				SCRL_VARIABLES
				SCRL_COLON
				SCRL_NL
				rsloVariables
				;

rsloVariables:
				rsloVariables
				rsloVariable
				SCRL_NL
				|
				;

rsloVariable:
				rsloVariableBody
				|
				SCRL_RESIZABLE
				rsloVariableBody
				;

rsloVariableBody:
				rsloContainer
				rsloFloatVariable
				|
				rsloContainer
				rsloStringVariable
				|
				rsloContainer
				rsloColorVariable
				|
				rsloContainer
				rsloVectorVariable
				|
				rsloContainer
				rsloNormalVariable
				|
				rsloContainer
				rsloPointVariable
				|
				rsloContainer
				rsloMatrixVariable
				;


rsloFloatVariable:
				SCRL_FLOAT
				SCRL_IDENTIFIER_VALUE
				{
					newVariable($2,TYPE_FLOAT,1,FALSE);
				}
				|
				SCRL_FLOAT
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					newVariable($2,TYPE_FLOAT,(int) $4,FALSE);
				}
				;

rsloStringVariable:
				SCRL_STRING
				SCRL_IDENTIFIER_VALUE
				{
					newVariable($2,TYPE_STRING,1,FALSE);
				}
				|
				SCRL_STRING
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					newVariable($2,TYPE_STRING,(int) $4,FALSE);
				}
				;

rsloVectorVariable:
				SCRL_VECTOR
				SCRL_IDENTIFIER_VALUE
				{
					newVariable($2,TYPE_VECTOR,1,FALSE);
				}
				|
				SCRL_VECTOR
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					newVariable($2,TYPE_VECTOR,(int) $4,FALSE);
				}
				;

rsloColorVariable:
				SCRL_COLOR
				SCRL_IDENTIFIER_VALUE
				{
					newVariable($2,TYPE_COLOR,1,FALSE);
				}
				|
				SCRL_COLOR
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					newVariable($2,TYPE_COLOR,(int) $4,FALSE);
				}
				;

rsloNormalVariable:
				SCRL_NORMAL
				SCRL_IDENTIFIER_VALUE
				{
					newVariable($2,TYPE_NORMAL,1,FALSE);
				}
				|
				SCRL_NORMAL
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					newVariable($2,TYPE_NORMAL,(int) $4,FALSE);
				}
				;

rsloPointVariable:
				SCRL_POINT
				SCRL_IDENTIFIER_VALUE
				{
					newVariable($2,TYPE_POINT,1,FALSE);
				}
				|
				SCRL_POINT
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					newVariable($2,TYPE_POINT,(int) $4,FALSE);
				}
				;

rsloMatrixVariable:
				SCRL_MATRIX
				SCRL_IDENTIFIER_VALUE
				{
					newVariable($2,TYPE_MATRIX,1,FALSE);
				}
				|
				SCRL_MATRIX
				SCRL_IDENTIFIER_VALUE
				SCRL_OPEN_SQR_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_SQR_PARANTHESIS
				{
					newVariable($2,TYPE_MATRIX,(int) $4,FALSE);
				}
				;

rsloInit:			SCRL_INIT
				SCRL_NL
				{
					currentData.parsingInit	=	TRUE;
					newLabel(initLabel,FALSE);
				}
				rsloShaderLine
				;

rsloCode:			SCRL_CODE
				SCRL_NL
				{
					currentData.parsingInit	=	FALSE;
					newLabel(codeLabel,FALSE);
				}
				rsloShaderLine
				;

rsloShaderLine:
				rsloShaderLine
				rsloStatement
				SCRL_NL
				|
				rsloShaderLine
				rsloLabelDefinition
				SCRL_NL
				|
				rsloShaderLine
				rsloDSO
				SCRL_NL
				|
				;


rsloDSO:			SCRL_DSO
				SCRL_IDENTIFIER_VALUE
				{
					switch(currentData.passNumber) {
					case 1:
						currentData.numCode++;					// opcode
						break;
					case 2:
						strcpy(currentData.currentOpcode,$2);
						currentData.currentArgument					=	0;
						currentData.currentOpcodePlace->arguments	=	currentData.currentArgumentPlace;
						currentData.currentPrototype[0]				=	'~';
						currentData.opcodeUniform					=	TRUE;
						break;
					default:
						break;
					}
				}
				SCRL_OPEN_PARANTHESIS
				SCRL_TEXT_VALUE
				SCRL_CLOSE_PARANTHESIS
				rsloOperandList
				{
					switch(currentData.passNumber) {
					case 1:
						break;
					case 2:
						// Set the opcode here
						CDSO	*dso;

						flushPendingFloat();

						if ((dso = libshader::lookupDSO($2,$5)) != NULL) {
							// Save the DSO opcode
							if ($5[0] == 'o')	currentData.currentOpcodePlace->opcode		=	FUNCTION_DSO_VOID;
							else				currentData.currentOpcodePlace->opcode		=	FUNCTION_DSO;

							assert(currentData.opcodeUniform < 256);

							currentData.currentOpcodePlace->numArguments	=	(unsigned char) (currentData.currentArgument);
							currentData.currentOpcodePlace->uniform			=	(unsigned char) (currentData.opcodeUniform);
							currentData.currentOpcodePlace->dso				=	dso;
							currentData.currentOpcodePlace->callSite		=	0;
							currentData.currentOpcodePlace++;
						} else {
							rsloerror("Failed to locate DSO function\n");
						}
						break;
					default:
						break;
					}
				}
				;

rsloOpcode:
				SCRL_IDENTIFIER_VALUE
				{
					switch(currentData.passNumber) {
					case 1:
						currentData.numCode++;		// opcode
						strcpy(currentData.currentOpcode,$1);		// (pass 1 needs the name to recognise a call-site operand)
						break;
					case 2:
						strcpy(currentData.currentOpcode,$1);
						currentData.currentArgument					=	0;
						currentData.currentOpcodePlace->arguments	=	currentData.currentArgumentPlace;
						currentData.currentPrototype[0]				=	'~';
						currentData.opcodeUniform					=	TRUE;
						break;
					default:
						break;
					}
				}
				|
				SCRL_SURFACE
				{
					switch(currentData.passNumber) {
					case 1:
						currentData.numCode++;		// opcode
						strcpy(currentData.currentOpcode,"surface");
						break;
					case 2:
						strcpy(currentData.currentOpcode,"surface");
						currentData.currentArgument					=	0;
						currentData.currentOpcodePlace->arguments	=	currentData.currentArgumentPlace;
						currentData.currentPrototype[0]				=	'~';
						currentData.opcodeUniform					=	TRUE;
						break;
					default:
						break;
					}
				}
				|
				SCRL_DISPLACEMENT
				{
					switch(currentData.passNumber) {
					case 1:
						currentData.numCode++;		// opcode
						strcpy(currentData.currentOpcode,"displacement");
						break;
					case 2:
						strcpy(currentData.currentOpcode,"displacement");
						currentData.currentArgument					=	0;
						currentData.currentOpcodePlace->arguments	=	currentData.currentArgumentPlace;
						currentData.currentPrototype[0]				=	'~';
						currentData.opcodeUniform					=	TRUE;
						break;
					default:
						break;
					}
				}
				;

rsloOperandList:
				rsloOperand
				rsloOperandList
				{
				}
				|
				{
				}
				;

rsloStatement:
				rsloOpcode
				rsloOperandList
				{
					const unsigned short callSite	=	takeCallSite();

					setOpcode();

					// setOpcode() advanced currentOpcodePlace past the instruction it filled
					if (currentData.passNumber == 2 && currentData.currentOpcodePlace > currentData.code)
						currentData.currentOpcodePlace[-1].callSite	=	callSite;
				}
				;

rsloLabelDefinition:
				SCRL_LABEL_VALUE
				SCRL_COLON
				{
					newLabel($1,FALSE);
				}
				;

rsloOperand:
				SCRL_TEXT_VALUE
				{
					char	*str	=	$1;

					addStringReference(&str,1);
				}
				|
				SCRL_LABEL_VALUE
				{
					newLabel($1,TRUE);
				}
				|
				SCRL_IDENTIFIER_VALUE
				{
					addVariableReference($1);
				}
				|
				SCRL_FLOAT_VALUE
				{
					addFloatReference(&$1,1);
				}
				|
				SCRL_OPEN_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_PARANTHESIS
				{
					vector	tmp;

					tmp[0]	=	$2;
					tmp[1]	=	$4;
					tmp[2]	=	$6;

					addFloatReference(tmp,3);
				}
				|
				SCRL_OPEN_PARANTHESIS
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_COMMA
				SCRL_FLOAT_VALUE
				SCRL_CLOSE_PARANTHESIS
				{
					matrix	tmp;

					tmp[element(0,0)]	=	$2;
					tmp[element(0,1)]	=	$4;
					tmp[element(0,2)]	=	$6;
					tmp[element(0,3)]	=	$8;
					tmp[element(1,0)]	=	$10;
					tmp[element(1,1)]	=	$12;
					tmp[element(1,2)]	=	$14;
					tmp[element(1,3)]	=	$16;
					tmp[element(2,0)]	=	$18;
					tmp[element(2,1)]	=	$20;
					tmp[element(2,2)]	=	$22;
					tmp[element(2,3)]	=	$24;
					tmp[element(3,0)]	=	$26;
					tmp[element(3,1)]	=	$28;
					tmp[element(3,2)]	=	$30;
					tmp[element(3,3)]	=	$32;

					addFloatReference(tmp,16);
				}
				|
				SCRL_OPEN_PARANTHESIS
				SCRL_TEXT_VALUE
				SCRL_CLOSE_PARANTHESIS
				{
					strcpy(currentData.currentPrototype,$2);
				}
				;

%%

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wnull-dereference"
#include "lex.rslo.cpp"
#pragma GCC diagnostic pop

int	rsloLineno	=	0;

///////////////////////////////////////////////////////////////////////
// Function				:	rsloerror
// Description			:	Parser error function
// Return Value			:
// Comments				:
void	rsloerror(const char *s) {
	warning(CODE_BADFILE,"Error in shader \"%s\" (%d) (\"%s\") (v%d.%d.%d, .rslo format %d.%d.%d)\n",currentData.name,rsloLineno,s,VERSION_MAJOR,VERSION_MINOR,VERSION_PATCH,RSLO_FORMAT_MAJOR,RSLO_FORMAT_MINOR,RSLO_FORMAT_PATCH);
	currentData.numErrors++;
}


///////////////////////////////////////////////////////////////////////
// Function				:	rsloParseMutex
// Description			:	The parse lock (spec 052, E2). The parser's state is process-wide (flex and bison globals, currentData, the string
//							slots), so two threads that load a shader at the same time corrupt each other. The renderer never does it
//							(its one ShadingSystem serialises loads under its cache lock); the shading runtime library, with several
//							sessions, does. The lock order is the cache lock of ShadingSystem, then this lock, then the arena lock
//							(CArenaLockGuard).
// Return Value			:	The mutex
// Comments				:
static std::mutex	&rsloParseMutex() {
	static std::mutex	mutex;
	return mutex;
}

///////////////////////////////////////////////////////////////////////
// Function				:	parseShaderStream
// Description			:	Parse a shader from an open stream (spec 052, E6: the one body of both entries)
// Return Value			:	Parsed shader if successful; the stream is closed in every case
// Comments				:	`name` is what the diagnostics call the shader (the path, or the logical name of a buffer). The two guards are
//							declared before the first arenaBegin, outside its brace-matched scope, and held across both passes, so every
//							return releases them. The parse allocates from globalArena in both passes, and with no renderer nobody else
//							protects the arena.
static CShader	*parseShaderStream(const char *shaderName,const char *name,FILE *fin) {
	YY_BUFFER_STATE	oldState;

	std::lock_guard<std::mutex>	parseLock(rsloParseMutex());
	CArenaLockGuard				arenaLock;

	oldState				=	YY_CURRENT_BUFFER;
	rslo_switch_to_buffer(rslo_create_buffer( fin, YY_BUF_SIZE ) );

	rsloLineno				=	0;

	rsloin					=	fin;

	reset();
	currentData.name		=	name;
	currentData.passNumber	=	1;

	// The first pass
	arenaBegin(globalArena);
	rsloparse();
	arenaEnd(globalArena);

	if (currentData.numErrors != 0) {
		rslo_delete_buffer( YY_CURRENT_BUFFER );
		fclose(fin);
		rslo_switch_to_buffer( oldState );
		return NULL;
	}

	rsloLineno				=	0;

	fseek(fin,0,SEEK_SET);
	alloc();
	currentData.passNumber				=	2;
	currentStringSlots.clear();
	currentSpaces.clear();
	pendingSpace.clear();

	// The second pass
	arenaBegin(globalArena);
	rsloparse();
	arenaEnd(globalArena);

	if (currentData.numErrors != 0) {
		reset();
		rslo_delete_buffer( YY_CURRENT_BUFFER );
		fclose(fin);
		rslo_switch_to_buffer( oldState );
		return NULL;
	} else {
		CShader	*cShader	=	shaderCreate(shaderName);
		reset();
		rslo_delete_buffer( YY_CURRENT_BUFFER );
		fclose(fin);
		rslo_switch_to_buffer( oldState );
		return cShader;
	}
}

///////////////////////////////////////////////////////////////////////
// Function				:	parseShader
// Description			:	Parse a shader file
// Return Value			:	Parsed shader if successful
// Comments				:
CShader	*parseShader(const char *shaderName,const char *name) {
	FILE	*fin	=	fopen(name,"r");

	if (fin == NULL) return NULL;

	return parseShaderStream(shaderName,name,fin);
}

///////////////////////////////////////////////////////////////////////
// Function				:	parseShaderBuffer
// Description			:	Parse a shader held in memory (spec 052, E6): the bytes of an .rslo file, under a logical name
// Return Value			:	Parsed shader if successful
// Comments				:	The bytes are read through fmemopen, so the two passes of the parser (the second one starts with fseek) see a
//							stream as they do for a file; the caller keeps ownership of the bytes and they are not written
CShader	*parseShaderBuffer(const char *logicalName,const void *bytes,size_t length) {
	if (bytes == NULL || length == 0) return NULL;

	FILE	*fin	=	fmemopen(const_cast<void *>(bytes),length,"r");

	if (fin == NULL) return NULL;

	return parseShaderStream(logicalName,logicalName,fin);
}

///////////////////////////////////////////////////////////////////////
// Function				:	reset
// Description			:	Deallocate any previously allocated memory for the shader
// Return Value			:	-
// Comments				:
void	reset() {
	if (currentData.strings != NULL) {
		int	i;

		for (i=0;i<currentData.numStrings;i++)
			if (currentData.strings[i] != NULL)
				free(currentData.strings[i]);
	}


	if (currentData.definedVariables != NULL) {
		TRSLObjectVariable	*cVar,*nVar;

		for (cVar=currentData.definedVariables;cVar != NULL;) {
			nVar	=	cVar->next;
			delete cVar;
			cVar	=	nVar;

			// FIXME: Clear the parameter if not NULL
		}
	}


	if (currentData.labelDefinitions != NULL) {
		TRSLObjectLabel	*cLabel,*nLabel;

		for (cLabel=currentData.labelDefinitions;cLabel != NULL;) {
			nLabel	=	cLabel->next;
			delete cLabel;
			cLabel	=	nLabel;
		}
	}

	if (currentData.labelReferences != NULL) {
		TRSLObjectLabel	*cLabel,*nLabel;

		for (cLabel=currentData.labelReferences;cLabel != NULL;) {
			nLabel	=	cLabel->next;
			delete cLabel;
			cLabel	=	nLabel;
		}
	}

	if (currentData.memory != NULL)		delete [] currentData.memory;

	// Clear currentData
	memset(&currentData,0,sizeof(TShaderData));
}

///////////////////////////////////////////////////////////////////////
// Function				:	alloc
// Description			:	Allocate required space for the shader
// Return Value			:
// Comments				:
void	alloc() {
	char	*mem;

	currentData.memory	=	(char *) allocate_untyped(	currentData.numCode*sizeof(TCode)	+
														currentData.numArgument*sizeof(TArgument)	+
														currentData.constantSize +
														currentData.numConstants*sizeof(void *) +
														currentData.numVariables*sizeof(int) +
														currentData.numStrings*sizeof(char *));

	mem		=	currentData.memory;

	if (currentData.numCode != 0) {
		currentData.code						=	(TCode *) mem;
		currentData.currentOpcodePlace			=	currentData.code;
		mem										+=	currentData.numCode*sizeof(TCode);
	}

	if (currentData.numArgument != 0) {
		currentData.arguments					=	(TArgument *) mem;
		currentData.currentArgumentPlace		=	currentData.arguments;
		mem										+=	currentData.numArgument*sizeof(TArgument);
	}

	if (currentData.constantSize != 0) {
		currentData.constants					=	mem;
		mem										+=	currentData.constantSize;
	}

	if (currentData.numConstants != 0) {
		currentData.constantEntries				=	(void **) mem;
		mem										+=	currentData.numConstants*sizeof(void *);
	}

	if (currentData.numVariables != 0) {
		currentData.varyingSizes				=	(int *) mem;
		mem										+=	currentData.numVariables*sizeof(int);
	}

	if (currentData.numStrings != 0) {
		int	i;

		currentData.strings						=	(char **) mem;
		mem										+=	currentData.numStrings*sizeof(char *);

		for (i=0;i<currentData.numStrings;i++) {
			currentData.strings[i]				=	NULL;
		}
	}
}

///////////////////////////////////////////////////////////////////////
// Function				:	shaderCreate
// Description			:	Parse successful, allocate the shader
// Return Value			:
// Comments				:
CShader	*shaderCreate(const char *shaderName) {
	CShader	*cShader;

	// Sanity check for the shaders
	assert(currentData.numConstants		==	currentData.currentConstant);
	assert(currentData.numVariables		==	currentData.currentVariable);
	assert(currentData.numStrings		==	currentData.currentString);
	assert(currentData.constantSize		==	currentData.currentConstantSize);
	assert(currentData.varyingSize		==	currentData.currentVaryingSize);
	assert((currentData.currentOpcodePlace - currentData.code)			== currentData.numCode);
	assert((currentData.currentArgumentPlace - currentData.arguments)	== currentData.numArgument);

	// Fix the labels
	{
		TRSLObjectLabel	*cLabel,*nLabel;

		for (cLabel = currentData.labelReferences;cLabel != NULL;cLabel = cLabel->next) {
			for (nLabel = currentData.labelDefinitions;nLabel != NULL;nLabel = nLabel->next) {
				if (strcmp(cLabel->name,nLabel->name) == 0) {
					cLabel->argument->index	=	nLabel->index;
					break;
				}
			}

			if (nLabel == NULL) {
				rsloerror("Label not found");
				return NULL;
			}
		}

		for (cLabel = currentData.labelDefinitions;cLabel != NULL;cLabel = cLabel->next) {
			if (strcmp(cLabel->name,codeLabel) == 0) {
				currentData.codeEntryPoint	=	cLabel->index;
			}

			if (strcmp(cLabel->name,initLabel) == 0) {
				currentData.initEntryPoint	=	cLabel->index;
			}
		}
	}

	cShader								=	new CShader(shaderName);

	// What only the interpreter understands: the bytecode, the constant tables and the frame layout (spec 033)
	CRsloPayload	*payload			=	new CRsloPayload;

	payload->memory						=	currentData.memory;

	payload->codeArea					=	currentData.code;

	payload->constantEntries			=	currentData.constantEntries;
	payload->varyingSizes				=	currentData.varyingSizes;

	payload->strings					=	currentData.strings;

	payload->numStrings					=	currentData.numStrings;
	payload->numVariables				=	currentData.numVariables;
	payload->stringSlot					=	std::move(currentStringSlots);
	currentStringSlots.clear();

	payload->codeEntryPoint				=	currentData.codeEntryPoint;
	payload->initEntryPoint				=	currentData.initEntryPoint;

	cShader->parameterSpaces			=	std::move(currentSpaces);
	cShader->payload					=	payload;
	cShader->backend					=	&rsloBackend();

	cShader->usedParameters				=	currentData.usedParameters;
	cShader->timeGlobals				=	currentData.timeGlobals;
	cShader->lightVisibilityEvidence	=	currentData.visibilityEvidence != 0;
	cShader->languageVersion			=	currentData.languageVersion;

	cShader->type						=	currentData.shaderType;

	{
		TRSLObjectVariable	*cVar;
		int			numGlobals=0;

		cShader->parameters				=	NULL;
		while(currentData.definedVariables != NULL) {
			cVar							=	currentData.definedVariables;
			currentData.definedVariables	=	cVar->next;

			// Is this a parameter ?
			if (cVar->variable != NULL) {
				cVar->variable->next	=	cShader->parameters;
				cShader->parameters		=	cVar->variable;
				if (cVar->variable->storage == STORAGE_GLOBAL ||
					cVar->variable->storage == STORAGE_MUTABLEPARAMETER)
						numGlobals++;
			}

			// Delete the variable
			delete cVar;
		}

		payload->numGlobals	=	numGlobals;
	}

	cShader->analyse(payload->numGlobals);


	currentData.memory					=	NULL;
	currentData.code					=	NULL;
	currentData.constants				=	NULL;
	currentData.varyingSizes			=	NULL;
	currentData.strings					=	NULL;
	currentData.constantEntries			=	NULL;


	return cShader;
}


extern	void		convertColorFrom(float *out,const float *in,ECoordinateSystem s);

