%option never-interactive
%option noyywrap
%option nounput noinput
%{
// The characters no rule matches (flex's default rule) go through the engine-text sink (spec 052, E12): a library that writes nothing to the process's
// streams takes them as a record; with no thread sink they are written to stdout exactly as flex's own ECHO writes them. NOT `%option nodefault`: that
// makes the scanner call yy_fatal_error, which exits the process.
#include "common/diagnostics.h"
#undef ECHO
#define ECHO engineText(ENGINE_TEXT_SCANNER, rslotext, (size_t)rsloleng, stdout)
%}
%%
\#\!parameters										return SCRL_PARAMETERS;
\#\!variables										return SCRL_VARIABLES;
output												return SCRL_OUTPUT;
uniform												return SCRL_UNIFORM;
varying												return SCRL_VARYING;
float												return SCRL_FLOAT;
color												return SCRL_COLOR;
vector												return SCRL_VECTOR;
normal												return SCRL_NORMAL;
point												return SCRL_POINT;
matrix												return SCRL_MATRIX;
string												return SCRL_STRING;

surface												return SCRL_SURFACE;
displacement										return SCRL_DISPLACEMENT;
imager												return SCRL_IMAGER;
light												return SCRL_LIGHTSOURCE;
volume												return SCRL_VOLUME;
generic												return SCRL_GENERIC;

DSO													return SCRL_DSO;

\#\!Init\:											return SCRL_INIT;
\#\!Code\:											return SCRL_CODE;

\.													return SCRL_DOT;
\:													return SCRL_COLON;
\=													return SCRL_EQUAL;
\(													return SCRL_OPEN_PARANTHESIS;
\)													return SCRL_CLOSE_PARANTHESIS;
\[													return SCRL_OPEN_SQR_PARANTHESIS;
\]													return SCRL_CLOSE_SQR_PARANTHESIS;
\,													return SCRL_COMMA;

\#\!version[ ]+[0-9]+\.[0-9]+\.[0-9]+\n				{	int	r,b,a;	sscanf(rslotext+9,"%d.%d.%d",&r,&b,&a);	formatVersionLine(r,b,a);	if (formatVersionVerdict(r,b,RSLO_FORMAT_MAJOR,RSLO_FORMAT_MINOR) == EFormatVerdict::Unreadable) {	char text[256];	rsloFormatMismatchText(text,sizeof(text),r,b,a);	rsloerror(text);	} else if (formatVersionVerdict(r,b,RSLO_FORMAT_MAJOR,RSLO_FORMAT_MINOR) == EFormatVerdict::NewerMinor) {	char text[320];	rsloFormatNewerMinorText(text,sizeof(text),r,b,a);	if (currentData.passNumber == 1) warning(CODE_BADFILE,"Shader \"%s\": %s\n",currentData.name,text);	}	}
\#\!format[ ]+[0-9]+\.[0-9]+\n					{	formatMarkerLine(rslotext+8);	}
resizable/[ \t]+(uniform|varying)					{	resizableWord();	return SCRL_RESIZABLE;	}
\#\!name[ ]+\"[^\"]*\"\n							{	/* Shader identity comes from the caller (parseShader), not the file body. */	}
\"[^\"]*\"											{   rslolval.string	=	rstrdup(rslotext+1,globalArena);	rslolval.string[strlen(rslolval.string)-1] = '\0'; osProcessEscapes(rslolval.string); return SCRL_TEXT_VALUE;}
[a-zA-Z\_][a-zA-Z0-9\_]*							{	rslolval.string	=	rstrdup(rslotext,globalArena); return SCRL_IDENTIFIER_VALUE; }
\#\![a-zA-Z][a-zA-Z0-9\_]*							{	rslolval.string	=	rstrdup(rslotext,globalArena); return SCRL_LABEL_VALUE; }
(-([0-9]*\.[0-9]+)([eE][+-]?[0-9]+)?)				{	sscanf(rslotext,"%f",&rslolval.real); return SCRL_FLOAT_VALUE; }
(-([0-9]+\.[0-9]*)([eE][+-]?[0-9]+)?)				{	sscanf(rslotext,"%f",&rslolval.real); return SCRL_FLOAT_VALUE; }
(-([0-9]+)([eE][+-]?[0-9]+)?)						{	sscanf(rslotext,"%f",&rslolval.real); return SCRL_FLOAT_VALUE; }
(([0-9]*\.[0-9]+)([eE][+-]?[0-9]+)?)				{	sscanf(rslotext,"%f",&rslolval.real); return SCRL_FLOAT_VALUE; }
(([0-9]+\.[0-9]*)([eE][+-]?[0-9]+)?)				{	sscanf(rslotext,"%f",&rslolval.real); return SCRL_FLOAT_VALUE; }
(([0-9]+)([eE][+-]?[0-9]+)?)						{	sscanf(rslotext,"%f",&rslolval.real); return SCRL_FLOAT_VALUE; }
[\t ]												;


\n													{	extern int rsloLineno; rsloLineno++; return SCRL_NL;	}
%%
