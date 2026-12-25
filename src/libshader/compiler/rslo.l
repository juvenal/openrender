%option never-interactive
%option noyywrap
%option nounistd
%option noinput
%option nounput
%option warn
%{
// The flex skeleton's fatal path (a buffer that cannot be allocated, an internal inconsistency) used to print on stderr and exit the
// process. It records a diagnostic and ends the compile with CCompileAbort instead (spec 043, FR-019). ECHO is never reached (the
// last rule matches any character) and writes nowhere.
#define YY_FATAL_ERROR(msg) rslcLexFatal(msg)
#define ECHO ((void)0)

// Spec 044: the scanner is wrapped so that the parser's context knows the token returned last (a struct type name is a type unless a declaration
// is in progress: `float S = 1;` and `struct S` name something, they do not use the type)
#define YY_DECL int rslclex_scan(void)
int rslclex_scan(void); // declared first: -Wmissing-declarations (GCC) wants a previous declaration of the scanner function
#include "structs.h"
static int rslcStructIdentifier(const char *text);
%}
%%
surface											return SL_SURFACE;
displacement									return SL_DISPLACEMENT;
light											return SL_LIGHT;
volume											return SL_VOLUME;
transformation									return SL_TRANSFORMATION;
imager											return SL_IMAGER;

float											return SL_FLOAT;
color											return SL_COLOR;
point											return SL_POINT;
vector											return SL_VECTOR;
normal											return SL_NORMAL;
matrix											return SL_MATRIX;
string											return SL_STRING;

void											return SL_VOID;
output											return SL_OUTPUT;
for												return SL_FOR;
while											return SL_WHILE;
if												return SL_IF;
gather											return SL_GATHER;
else											return SL_ELSE;
break											return SL_BREAK;
uniform											return SL_UNIFORM;
varying											return SL_VARIABLE;
continue										return SL_CONTINUE;
illuminance										return SL_ILLUMINANCE;
illuminate										return SL_ILLUMINATE;
solar											return SL_SOLAR;
return											return SL_RETURN;
extern											return SL_EXTERN;
struct											{	if (rslo->languageLevel != SLC_LEVEL_RSL2) { char *token = strdup(rslctext); rslclval.string = token; rslo->allocatedStrings->push(token); return SL_IDENTIFIER_VALUE; } return SL_STRUCT; }

texture											return SL_TEXTURE;
shadow											return SL_SHADOW;
environment										return SL_ENVIRONMENT;
bump											return SL_BUMP;

PI												return SL_FCN_PI;

\"[^\"]*\"										{	char	*token	=	strdup(rslctext);	rslclval.string = token;	    rslo->allocatedStrings->push(token); return SL_TEXT_VALUE;	}
[a-zA-Z\_][a-zA-Z0-9\_]*([ \t\r\n]*\-\>[ \t\r\n]*[a-zA-Z\_][a-zA-Z0-9\_]*)+	{
												// Spec 044: `s->mid->leaf` is one identifier at the RSL 2.0 level, spelled without the blanks. At RSL 1 the rule is not there
												if (rslo->languageLevel != SLC_LEVEL_RSL2)	REJECT;
												{	std::string path;	for (const char *c = rslctext; *c != 0; ++c)	if (*c != ' ' && *c != '\t' && *c != '\r' && *c != '\n')	path += *c;
													for (const char *c = rslctext; *c != 0; ++c)	if (*c == '\n')	rslo->lineNo++;
													char *token = strdup(path.c_str());	rslclval.string = token;	rslo->allocatedStrings->push(token);	return SL_IDENTIFIER_VALUE;	}
											}
\-\>											{	if (rslo->languageLevel != SLC_LEVEL_RSL2)	REJECT;	return SL_ARROW;	}
[a-zA-Z\_][a-zA-Z0-9\_]*						{	char	*token	=	strdup(rslctext);	rslclval.string = token;	    rslo->allocatedStrings->push(token); return rslcStructIdentifier(token);			}
(([0-9]*\.[0-9]+)([eE][+-]?[0-9]+)?)f?			{	char	*token	=	strdup(rslctext);	rslclval.string = token;	    rslo->allocatedStrings->push(token); return SL_FLOAT_VALUE;				}
(([0-9]+\.[0-9]*)([eE][+-]?[0-9]+)?)f?			{	char	*token	=	strdup(rslctext);	rslclval.string = token;	    rslo->allocatedStrings->push(token); return SL_FLOAT_VALUE;				}
(([0-9]+)([eE][+-]?[0-9]+)?)f?					{	char	*token	=	strdup(rslctext);	rslclval.string = token;	    rslo->allocatedStrings->push(token); return SL_FLOAT_VALUE;				}


\,												return SL_COMMA;
\:												return SL_COLON;
\?												return SL_QUESTION;
\;												return SL_SEMI_COLON;

\+\+											return SL_INCREMENT;
\-\-											return SL_DECREMENT;
\+\=											return SL_INCREMENT_BY;
\-\=											return SL_DECREMENT_BY;
\*\=											return SL_MULTIPLY_BY;
\/\=											return SL_DIVIDE_BY;

\<\=											return SL_COMP_LESS_EQUAL;
\>\=											return SL_COMP_GREATER_EQUAL;
\<												return SL_COMP_LESS;
\>												return SL_COMP_GREATER;
\=\=											return SL_COMP_EQUAL;
\!\=											return SL_COMP_DIFFERENT;
\&\&											return SL_AND;
\|\|											return SL_OR;
\!												return SL_NOT;
\+												return SL_PLUS;
\-												return SL_MINUS;
\=												return SL_EQUAL;
\*												return SL_MULTIPLY;
\/												return SL_DIVIDE;
\^												return SL_CROSS;
\.												return SL_DOT;

\(												return SL_OPEN_PARANTHESIS;
\)												return SL_CLOSE_PARANTHESIS;
\{												return SL_OPEN_CRL_PARANTHESIS;
\}												return SL_CLOSE_CRL_PARANTHESIS;
\[												return SL_OPEN_SQR_PARANTHESIS;
\]												return SL_CLOSE_SQR_PARANTHESIS;

^\#line[ ][0-9]+[ ]\"[^\"]*\"					{ char tmp[OS_MAX_PATH_LENGTH]; sscanf(rslctext+6,"%d \"%s\"",&rslo->lineNo,tmp); rslo->lineNo--; tmp[strlen(tmp)-1] = '\0';  if (rslo->sourceFile != nullptr) free(rslo->sourceFile); rslo->sourceFile = strdup(tmp);}
^\#line[ ][0-9]+[^\n]*							{ sscanf(rslctext+6,"%d",&rslo->lineNo); rslo->lineNo--; }
^\#pragma[ ]nolint[^\n]*						;
^\#[^\n]*										{ rslo->warningCat(OR_RSLC_CATEGORY_SYNTAX, "Skipping unknown preprocessor directive \"%s\"\n",rslctext); }
[ \r\t]+										;

\n												{ rslo->lineNo++; }
.												{ rslo->errorCat(OR_RSLC_CATEGORY_SYNTAX, "Stray '%c' in shader\n",rslctext[0]); }
%%


// flex's own fatal handler is superseded by YY_FATAL_ERROR above; naming it here keeps -Werror=unused-function quiet.
[[maybe_unused]] static void (*const rslcFlexFatalUnused)(const char *) = &yy_fatal_error;

// Spec 044: the identifier is the name of a struct type (token SL_STRUCT_TYPE) when the compile is at the RSL 2.0 level, the name is a visible struct, no
// variable of that name hides it and the token before is not the start of a declaration of the name itself (`float S`, `struct S`, the name of a function)
static int rslcStructIdentifier(const char *text) {
    if (rslo->languageLevel != SLC_LEVEL_RSL2)
        return SL_IDENTIFIER_VALUE;

    switch (rslo->lastToken) {
        case SL_FLOAT:
        case SL_COLOR:
        case SL_POINT:
        case SL_VECTOR:
        case SL_NORMAL:
        case SL_MATRIX:
        case SL_STRING:
        case SL_VOID:
        case SL_STRUCT:
        case SL_STRUCT_TYPE:
            return SL_IDENTIFIER_VALUE;
        default:
            break;
    }

    return lexIsStructTypeName(text) ? SL_STRUCT_TYPE : SL_IDENTIFIER_VALUE;
}

int rslclex(void) {
    const int token = rslclex_scan();

    rslo->lastToken = token;
    return token;
}
