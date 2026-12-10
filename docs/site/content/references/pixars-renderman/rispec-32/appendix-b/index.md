---
title: "Appendix B - RenderMan Shading Language Syntax Summary"
draft: true
sidebar: references
weight: 18
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

[Declarations](#Declarations) \| [Statements](#Statements) \| [Expressions](#Expressions) \| [Preprocessor](#Preprocessor)

\

This summary of the Shading Language syntax is intended more for aiding comprehension than as an exact description of the language.

### <span id="Declarations">B.1 Declarations</span>

Shading Language source files consist of definitions:

\
    *definitions:*\
          *shader definition*\
          *function definition*\
\
    *shader definition:*\
          *shader type identifier (\[formals\])* { *statements* }\
\
    *function definition:*\
          *\[type\] identifier ( \[formals\] )* { *statements* }\
\
    *shader type:*\
          light\
          surface\
          volume\
          displacement\
          imager\
\
    *formals:*\
          *formal variable definitions*\
          *formals ; formal variable definitions*\
\
    *formal variable definitions:*\
          *\[outputspec\] typespec def expressions*\
\
    *variables:*\
          *variable definitions ;*\
          *variables variable definitions ;*\
\
    *variable definitions:*\
          *\[externspec\] typespec def expressions*\
\
    *typespec:*\
          *\[detail\] type*\
\
    *def expressions:*\
          *def expression*\
          *def expressions , def expression*\
\
    *def expression:*\
          *identifier \[def init\]*\
\
    *def init:*\
          *= expression*\
\
    *type:*\
          float\
          string\
          color\
          point\
          vector\
          normal\
          matrix\
          void\
\
    *detail:*\
          varying\
          uniform\
\
    *outputspec:*\
          output\
\
    *externspec:*\
          extern

### <span id="Statements">B.2 Statements</span>

\
    *statements:*\
          *statements statement*\
\
    *statement:*\
          *variable definitions ;*\
          *assignexpression ;*\
          *procedurecall ;*\
          return *expression ;*\
          *loop modstmt ;*\
          if *relation statement*\
          if *relation statement* else *statement*\
          *loop control statement*\
\
    *loop control:*\
          while *relation*\
          for *( expression ; relation ; expression )*\
          solar *( \[expressionlist\] )*\
          illuminate *( \[expressionlist\] )*\
          illuminance *( \[expressionlist\] )*\
\
    *loop modstmt:*\
          *loop mod \[integer\]*\
\
    *loop mod:*\
          break\
          continue

### <span id="Expressions">B.3 Expressions</span>

The basic expressions are:

\
    *expressionlist:*\
          *expression \[* , *expressionlist \]*\
\
    *expression:*\
          *primary*\
          *expression binop expression*\
          - *expression*\
          *relation* ? *expression* : *expression*\
          *typecast expression*\
\
    *primary:*\
          *number*\
          *stringconstant*\
          *texture*\
          *identifier*\
          *identifier \[arrayindex\]*\
          *procedurecall*\
          *assignexpression*\
          *triple*\
          *sixteentuple*\
\
    *arrayindex:*\
          \[ *expression* \]\
\
    *triple:*\
          ( *expression* , *expression* , *expression* )\
\
    *sixteentuple:*\
          ( *expression* , *expression* , *expression* , *expression* ,\
                *expression* , *expression* , *expression* , *expression* ,\
                *expression* , *expression* , *expression* , *expression* ,\
                *expression* , *expression* , *expression* , *expression* )\
\
    *typecast:*\
          float\
          string\
          color *\[spacetype\]*\
          point *\[spacetype\]*\
          vector *\[spacetype\]*\
          normal *\[spacetype\]*\
          matrix *\[spacetype\]*\
\
    *spacetype:*\
          *stringconstant*\
\
    *relation:*\
          ( *relation* )\
          *expression relop expression*\
          *relation logop relation*\
          ! *relation*\
\
    *assignexpression:*\
          *identifier asgnop expression*\
          *identifier \[arrayindex\] asgnop expression*\
\
    *procedurecall:*\
          *identifier* ( *\[proc arguments\]* )\
\
    *proc arguments:*\
          *expression*\
          *proc arguments* , *expression*\
\
    *texture:*\
          *texture type* ( *texture filename \[channel\] \[texture arguments\]* )\
\
    *texture type:*\
          texture\
          environment\
          shadow\
\
    *texture filename:*\
          *expression*\
\
    *channel:*\
          \[ *expression* \]\
\
    *texture arguments:*\
          , *expression*\
          *texture arguments* , *expression*

The primary-expression operators

\
    ( )

have highest priority and group left-to-right. The unary operators

\
    -  !

have priority below the primary operators but higher than any binary or relational operator and group right-to-left. Binary, relational, and logical operators all group left-to-right and have priority decreasing as indicated:

\
    *binop*:\
          .\
          /      \*\
          ^\
          +     -\
    *relop*:\
          >     >=   \<     \<=\
          ==    !=\
    *logop*:\
          &&\
          \|\|

The conditional operator groups right-to-left

\
    ?   :

Assignment operators all have the same priority and all group right-to-left.

\
    *asgnop*:\
          =     +=    -=     \*=    /=

Logical expressions have the value 1 for true, 0 for false. As in C, a non-zero logical expression is deemed to be true. In general, logical expressions are only defined for scalar types. The exception is == and != which are defined for every type.

### <span id="Preprocessor">B.4 Preprocessor</span>

Shading Language compilers will respect ANSI C preprocessor directives, including:

\
    \#define *identifier token-string*\
    \#define *identifier* ( *identifier , ... , identifier* ) *token string*\
    \#undef *identifier*\
    \#include "*filename*"\
    \#include \<*filename*\>\
    \#if *constant-expression*\
    \#ifdef *identifier*\
    \#ifndef *identifier*\
    \#else\
    \#endif\
    \#line *constant identifier*\
    \#pragma *token-string*

The behaviors of these preprocessor directives should be identical to that expected from an ANSI C compiler, and it is reasonable to assume that a Shading Language compiler may use whatever compliant ANSI C preprocessor is available on a system. It should, therefore, not be assumed that the preprocessor truly understands the semantics of the Shading Language. For example, simple constant floating-point or boolean expressions that can be evaluated at compile time may be used for *constant-expression*, but not expression involving vectors or other types specific to the Shading Language.

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 2005 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.

{{< pixar-permission >}}
