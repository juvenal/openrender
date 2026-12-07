%{
/**
 * Project: openRender
 *
 * File: variable.y
 *
 * Description:
 *   Parse a variable declaration.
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
//  File				:	variable.y
//  Classes				:	-
//  Description			:	Parse a variable declaration
//
////////////////////////////////////////////////////////////////////////
#undef alloca
#include	<math.h>

#include	"global.h"
#include	"containers.h"
#include	"variable.h"

// Some forward definitions
		void							varerror(const char *);		// Forward definition for stupid yacc
		int								varlex(void );				// Forward definition for stupid yacc

		static							CVariable		*currentVariable;
		static							const char		*currentName;
		static							const char		*currentDecl;

		// Spec 034: set by parseReference() only (see variable.l): the synthetic token that selects the reference rule, and
		// whether the word "reference" is still a keyword (true until the first one is read)
		static							int				varStartToken		=	0;
		static							int				varReferenceKeyword	=	0;
%}
%union varval {
	float	real;
}
%token	VAR_GLOBAL
%token	VAR_CONSTANT
%token	VAR_UNIFORM
%token	VAR_VARYING
%token	VAR_FACEVARYING
%token	VAR_VERTEX
%token	VAR_INTEGER
%token	VAR_VECTOR
%token	VAR_COLOR
%token	VAR_NORMAL
%token	VAR_POINT
%token	VAR_HTPOINT
%token	VAR_MATRIX
%token	VAR_MPOINT
%token	VAR_DOUBLE
%token	VAR_STRING
%token	VAR_OPEN
%token	VAR_CLOSE
%token	VAR_REFMODE
%token	VAR_REFERENCE
%token<real>	VAR_FLOAT
%token	VAR_IDENTIFIER
%%
start:	varStorage
		varType
		varItems
		varName
		{
		}
		|
		VAR_REFMODE
		VAR_REFERENCE
		varType
		varItems
		VAR_IDENTIFIER
		{
			// "reference <type> <name>" and "reference <type>[n] <name>": the value is one string whatever the type, so
			// numFloats is 1 and numItems is the array length (an array parses so that the consumer check can refuse it
			// by name); no class keyword, no global marker and no empty name
			currentVariable->container	=	CONTAINER_REFERENCE;
			currentVariable->storage	=	STORAGE_NONE;
			currentVariable->numFloats	=	1;
		}
		;

varGlobalMarker:	
			VAR_GLOBAL
			{
				currentVariable->storage	=	STORAGE_GLOBAL;
			}
			|
			{
				currentVariable->storage	=	STORAGE_NONE;
			}
			;

varStorage:	varGlobalMarker
			VAR_CONSTANT
			{
				currentVariable->container	=	CONTAINER_CONSTANT;
			}
			|
			varGlobalMarker
			VAR_UNIFORM
			{
				currentVariable->container	=	CONTAINER_UNIFORM;
			}
			|
			varGlobalMarker
			VAR_VARYING
			{
				currentVariable->container	=	CONTAINER_VARYING;
			}
			|
			varGlobalMarker
			VAR_FACEVARYING
			{
				currentVariable->container	=	CONTAINER_FACEVARYING;
			}
			|
			varGlobalMarker
			VAR_VERTEX
			{
				currentVariable->container	=	CONTAINER_VERTEX;
			}
			|
			varGlobalMarker
			{
				currentVariable->container	=	CONTAINER_VERTEX;		// The defa
			}
			;

varType:	VAR_INTEGER
			{
				currentVariable->type			=	TYPE_INTEGER;
				currentVariable->numFloats		=	1;
			}
			|
			VAR_FLOAT
			{
				currentVariable->type			=	TYPE_FLOAT;
				currentVariable->numFloats		=	1;
			}
			|
			VAR_VECTOR
			{
				currentVariable->type			=	TYPE_VECTOR;
				currentVariable->numFloats		=	3;
			}
			|
			VAR_COLOR
			{
				currentVariable->type			=	TYPE_COLOR;
				currentVariable->numFloats		=	3;
			}
			|
			VAR_NORMAL
			{
				currentVariable->type			=	TYPE_NORMAL;
				currentVariable->numFloats		=	3;
			}
			|
			VAR_POINT
			{
				currentVariable->type			=	TYPE_POINT;
				currentVariable->numFloats		=	3;
			}
			|
			VAR_MATRIX
			{
				currentVariable->type			=	TYPE_MATRIX;
				currentVariable->numFloats		=	16;
			}
			|
			VAR_MPOINT
			{
				// Sixteen floats per item in the scene description; what a
				// shader bound to it receives is a point (spec 015,
				// FR-020). Declaring it as three floats here would read a
				// per-blob matrix array as if it were points.
				currentVariable->type			=	TYPE_MPOINT;
				currentVariable->numFloats		=	16;
			}
			|
			VAR_HTPOINT
			{
				currentVariable->type			=	TYPE_QUAD;
				currentVariable->numFloats		=	4;
			}
			|
			VAR_DOUBLE
			{
				currentVariable->type			=	TYPE_DOUBLE;
				currentVariable->numFloats		=	2;
			}
			|
			VAR_STRING
			{
				currentVariable->type			=	TYPE_STRING;
				currentVariable->numFloats		=	1;
			}
			;

varName:	VAR_IDENTIFIER
			|
			{
				strcpy(currentVariable->name,"");
			}
			;

varItems:	VAR_OPEN
			VAR_FLOAT
			VAR_CLOSE
			{
				currentVariable->numItems	=	(int) $2;
				currentVariable->numFloats	*=	currentVariable->numItems;
			}
			|
			{
				currentVariable->numItems	=	1;
			}
			;
%%

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wnull-dereference"
#include	"lex.var.cpp"
#pragma GCC diagnostic pop

static	int	numErrors	=	0;

void	varerror(const char *) {
	//error(CODE_BADTOKEN,"Variable declaration error \"%s\" \"%s\"\n",(currentName == NULL ? "NULL" : currentName),currentDecl);
	numErrors++;
}


///////////////////////////////////////////////////////////////////////
// Function				:	sfParseVariable
// Description			:	Parse a variable but do not commit it into the global variables
// Return Value			:
// Comments				:
int	parseVariable(CVariable *var,const char *name,const char *decl) {
	CVariable		*savedVariable;
	const char		*savedName;
	const char		*savedDecl;

	YY_BUFFER_STATE savedState	=	YY_CURRENT_BUFFER;
	YY_BUFFER_STATE	newState;

	numErrors		=	0;

	savedVariable	=	currentVariable;
	savedName		=	currentName;
	savedDecl		=	currentDecl;

	currentVariable	=	var;
	if (name != NULL)
		currentName		=	name;
	currentDecl		=	decl;

	newState	=	var_scan_string(decl);
	varparse();
	var_delete_buffer(newState);

	var_switch_to_buffer( savedState );

	currentVariable	=	savedVariable;
	currentName		=	savedName;
	currentDecl		=	savedDecl;

	if (numErrors == 0) {
		if (name != NULL)	strcpy(var->name,name);
		return TRUE;
	}

	return FALSE;
}

///////////////////////////////////////////////////////////////////////
// Function				:	parseReference
// Description			:	Parse an inline reference declaration "reference <type> <name>" (spec 034)
// Return Value			:	TRUE if decl is one (container CONTAINER_REFERENCE, the target type, numItems, numFloats 1, the name)
// Comments				:	parseVariable() never accepts one: the word is a keyword only here, at the head of the declaration
int	parseReference(CVariable *var,const char *decl) {
	CVariable		*savedVariable;
	const char		*savedName;
	const char		*savedDecl;
	const int		savedStart		=	varStartToken;
	const int		savedKeyword	=	varReferenceKeyword;

	YY_BUFFER_STATE savedState	=	YY_CURRENT_BUFFER;
	YY_BUFFER_STATE	newState;

	numErrors		=	0;

	savedVariable	=	currentVariable;
	savedName		=	currentName;
	savedDecl		=	currentDecl;

	currentVariable	=	var;
	currentDecl		=	decl;
	strcpy(var->name,"");

	varStartToken		=	VAR_REFMODE;
	varReferenceKeyword	=	1;

	newState	=	var_scan_string(decl);
	varparse();
	var_delete_buffer(newState);

	var_switch_to_buffer( savedState );

	varStartToken		=	savedStart;
	varReferenceKeyword	=	savedKeyword;

	currentVariable	=	savedVariable;
	currentName		=	savedName;
	currentDecl		=	savedDecl;

	return numErrors == 0 ? TRUE : FALSE;
}
