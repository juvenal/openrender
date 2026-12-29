/**
 * Project: openRender
 *
 * File: rslo.h
 *
 * Description:
 *   This file defines the interface for sdr.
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
//  File				:	rslo.h
//  Classes				:	CScriptContext
//  Description			:
//
////////////////////////////////////////////////////////////////////////

/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
//
//
//
//
//
//
//				Script compiler header file ...
//				This file handles most of the stuff
//
//
//				The script language is RenderMan Shading Language
//				However, I am making some modifications for a general
//				structure.
//
//
//
//				Note that the compiler is not designed for efficiency.
//				It may use a lot of memory and may do some unnecessary work.
//
//
//
//
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
#ifndef SCRIPTCOMPILER_H
#define SCRIPTCOMPILER_H
#include "common/containers.h" // Our useful list class
#include "common/global.h"     // The global header file
#include "common/os.h"
#include "expression.h" // Expressions
#include "ir.h"         // IRModule (for lastCompiledModule)
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// Forward definitions
class CSymbol;            // CSymbol class
class CVariable;          // CVariable class
class CParameter;         // CParameter class
class CFunction;          // CFunction class
class CFunctionPrototype; // A function prototype
class CStructType;        // A struct type of RSL 2.0 (spec 044): below
class CStructRegistry;    // The struct types in scope (structs.h)
class CScriptContext;     // The main shader context. Holds everything

namespace rslcapi {
    class IDiagSink;    // api/diagnostics.h
    struct SShaderFacts; // api/metadata.h
}

// Thrown by CScriptContext::fatal() (spec 043, FR-019): the compile is over, no object exists, and the caller's next compile
// starts clean. It replaces the exit(-1) the compiler used to end the process with. Carries nothing: the diagnostic was recorded.
struct CCompileAbort {};

// The lexer's fatal error (flex's YY_FATAL_ERROR is overridden to call this): records a diagnostic and throws CCompileAbort.
[[noreturn]] void rslcLexFatal(const char *message);

// Bit position definitions for the settings field of the CScriptContext
constexpr int COMPILER_SUPPRESS_WARNINGS = 1;
constexpr int COMPILER_SUPPRESS_ERRORS = 2;
constexpr int COMPILER_SUPPRESS_DEFINITIONS = 4;

////////////////////////////////////////////////////////////////
// Type constants, all the types are kept in an integer
// where the specific bit positions determine the type and scope of the type
constexpr int SLC_FLOAT = 1 << 0;  // Float
constexpr int SLC_VECTOR = 1 << 1; // A vector of 3 floats
constexpr int SLC_STRING = 1 << 2; // String
constexpr int SLC_MATRIX = 1 << 3; // Matrix
constexpr int SLC_NONE = 1 << 4;   // No type
constexpr int SLC_STRUCT = 1 << 5; // Marker (spec 044): the entry is a struct variable; its type is CVariable::structType. Outside both type masks, so no
                                   // test of a basic type changes. (The script types below are another family of masks: SLC_IMAGER is also bit 5 there.)

constexpr int SLC_RDONLY = 1 << 6; // Read only variable

constexpr int SLC_VNORMAL = 1 << 7; // Vector is a normal
constexpr int SLC_VVECTOR = 1 << 8; // Vector is a vector
constexpr int SLC_VPOINT = 1 << 9;  // Vector is a point
constexpr int SLC_VCOLOR = 1 << 10; // Vector is a color

constexpr int SLC_ARRAY = 1 << 11; // Variable is an array

constexpr int SLC_EXTERN = 1 << 12; // Variable is an extern

constexpr int SLC_UNIFORM = 1 << 13; // Variable is uniform
constexpr int SLC_VARYING = 1 << 14; // Variable is varying (used only to differentiate non uniform params)
                                     // Note 1<<15 was removed

constexpr int SLC_LOCKED = 1 << 16; // Variable is a locked temporary variable
constexpr int SLC_OUTPUT = 1 << 17; // Variable is output

constexpr int SLC_GLOBAL = 1 << 18;    // Variable is global
constexpr int SLC_PARAMETER = 1 << 19; // Variable is parameter

// Some masks that can be used to isolate specific postions of the type integer
constexpr int SLC_TYPE_MASK = SLC_FLOAT | SLC_VECTOR | SLC_STRING | SLC_MATRIX | SLC_NONE;
constexpr int SLC_SUB_TYPE_MASK = SLC_VNORMAL | SLC_VVECTOR | SLC_VPOINT | SLC_VCOLOR;

// The language level a compile runs at (spec 044): the values of OrRslcLanguage RSL1 and RSL2 (api/compile.cpp asserts it)
constexpr int SLC_LEVEL_RSL1 = 1;
constexpr int SLC_LEVEL_RSL2 = 2;

// Script types
constexpr int SLC_SURFACE = 1 << 0;        // The script is a RenderMan surface shader
constexpr int SLC_LIGHT = 1 << 1;          // The script is a RenderMan light source shader
constexpr int SLC_DISPLACEMENT = 1 << 2;   // The script is a RenderMan displacement shader
constexpr int SLC_VOLUME = 1 << 3;         // The script is a RenderMan volume shader
constexpr int SLC_TRANSFORMATION = 1 << 4; // The script is a RenderMan transformation shader (not supported yet)
constexpr int SLC_IMAGER = 1 << 5;         // The script is a RenderMan imager shader
constexpr int SLC_GENERIC = 1 << 6;        // The script is a generic script

// This structure is used to hold a linked list of search directories
struct TSearchpath {
        char *directory;
        TSearchpath *next;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CSymbol
// Description			:	This class is used as a base class for anything that has a name.
// Comments				:	The CFunction , CVariable , CParameter are derived
//							Note that the symbol name holds the name of the symbol (variable/function/...)
//							as it appears in the source code. Thus it may not be unique.
//							The defLineNo and defFileName holds the position of the definition
//							of this symbol. They can be NULL.
class CSymbol {
    public:
        CSymbol(const char *); // The parameter is the name of the symbol
        virtual ~CSymbol();
        CSymbol(const CSymbol &) = delete;
        CSymbol &operator=(const CSymbol &) = delete;

        char *symbolName;  // This is the name a variable refered in the original code
        int defLineNo;     // The line number where the symbol is defined
        char *defFileName; // The source file where the symbol is defined
};

///////////////////////////////////////////////////////////////////////
// Class				:	variable
// Description			:	This class designates a variable (or parameter)
// Comments				:	CParameter class is derived from this. The variableType
//							field is a 32 bit integer whose individual bits designate the type
//							and the scope of the variable. The meanings of the bit positions
//							are defined at the top of this file (constants that start with SLC_...)
//							The varName field holds the name of the variable in the final code.
//							So it has to be unique.
//							The numItems field holds the multiplicity of the variable.
//							This field is originally 1 but if the SLC_ARRAY bit of the variableType
//							is set, it should contain the number of items in the array.
//							The parent field can not be NULL. The script context will create a dummy function
//							that owns all variables (including global ones) at the beginning.
class CVariable : public CSymbol {
    public:
        // The parameters to constructor are:
        // The name of the variable (as it appears in the source code, must be unique)
        // A unique name for the variable that will be used during the code generation
        // The function owning this variable
        // The type of the variable
        // The multiplicity of the variable
        CVariable(const char *, int, int multiplicity = 1);
        ~CVariable() override;
        CVariable(const CVariable &) = delete;
        CVariable &operator=(const CVariable &) = delete;

        virtual char *codeName();

        int type;     // Type of the variable
        int numItems; // The number of items in the variable if its an array
        char *cName;  // The unique code name of the variable

        // Spec 044. The struct type of a variable marked SLC_STRUCT, null for every basic type
        const CStructType *structType = nullptr;
        // Spec 044. For a leaf of a struct variable: the type of the aggregate it belongs to and the leaf's number in it (a poisoned stand-in has none),
        // and where the aggregate was declared (the place an extern of another type is reported at)
        const CStructType *leafOfStruct = nullptr;
        int leafIndex = -1;
        CSourceLocation declaredAt;
        // The base of the code name when it is not the symbol's (the leaf of a struct variable: its symbol is the source spelling `s->a`, which is not a
        // name the object can hold); CScriptContext::addVariable makes it unique. Null for every other variable
        char *codeBase = nullptr;

        // Spec 044 (Phase 9). A resizable array (`T a[]`, `T a[n]`): `type` holds SLC_ARRAY and the element's storage, `numItems` is 1 (its length is a run-time
        // value, kept in the header the variable's slot holds). Of a formal `T v[]` (unsized) the actual decides; see arrayRoot() in arrays.h
        bool resizable = false;
        bool unsized = false;
        // The depth of varying regions at the declaration (contracts/language.md section 7), set each time the declaration's code is generated
        int declDepth = 0;
        // Of an `extern` array: the variable of the enclosing function it names, set when the call that inlines the function is generated
        CVariable *externTarget = nullptr;
        // Of a formal: where the call that gave it its actual is (the place a mismatch of the actual's kind is reported)
        CSourceLocation boundAt;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CStructType
// Description			:	A struct type of RSL 2.0 (spec 044, data-model.md)
// Comments				:	The types live in the CStructRegistry of the context (structs.h), which also computes `leaves` when the closing brace is read.
//							A type with an error is registered as broken, so that later uses give no second error.

// The constant default of a member: floats (a vector is three, a matrix sixteen), or strings. Empty is "no default given"
struct SMemberDefault {
        std::vector<float> numbers;
        std::vector<std::string> strings;
        bool operator==(const SMemberDefault &o) const { return numbers == o.numbers && strings == o.strings; }
};

// One member of a struct type, as declared
struct SMemberDecl {
        std::string name;
        int type = 0;                           // the basic type mask with the storage: SLC_UNIFORM (the default) or SLC_VARYING; 0 for a member of a struct type
        const CStructType *structType = nullptr; // the member's struct type, null for a basic type
        int arrayLength = 0;                    // 0: not an array
        SMemberDefault defaults;                // none for a member of a struct type
        CSourceLocation where;                  // not part of the identity of the type
};

// One basic-type member, reached through the members of nested structs and arrays: the unit the lowering gives one variable
struct SLeaf {
        std::string path; // `in->k`
        int type = 0;     // the member's own mask and storage
        bool array = false;
        int count = 1;    // the product of the array lengths on the way, the member's own included
        std::vector<float> numbers;      // the default of every item, element-major (the member's defaults repeat for each element)
        std::vector<std::string> strings;
};

class CStructType {
    public:
        std::string name;
        CSourceLocation where; // the definition's place
        int scope = 0;         // the depth of the scope it is registered in
        std::vector<SMemberDecl> members;
        std::vector<SLeaf> leaves;
        bool broken = false;   // a definition with an error
};

///////////////////////////////////////////////////////////////////////
// Class				:	CParameter
// Description			:	This class designates a function or script parameter.
// Comments				:	The parameterNumber field holds the position of the parameter in the parameter
//							list. (0 being the leftmost parameter). The defaultValue field holds the default
//							value of the parameter. The parent field can not be NULL.
class CParameter : public CVariable {
    public:
        // The constructor parameters are:
        // The name of the parameter as it appears in the source code
        // The function owning this parameter
        // The type of the parameter
        // The multiplicity of the parameter
        // The order of the parameter from left
        CParameter(const char *, int, int);
        ~CParameter() override;
        CParameter(const CParameter &) = delete;
        CParameter &operator=(const CParameter &) = delete;

        char *codeName() override;

        CVariable *mapping; // The variable having the value of the parameter
        char *defaultValue; // The default value of the parameter. This field is used only for the script parameters for the time being
        int savedType;      // The actual type of the parameter

        // Spec 044 (Phase 7). A struct formal, or the return value of a function that returns a struct, is one entry marked SLC_STRUCT whose `structType` is
        // the type and whose `structLeaves` are one formal per leaf member (spelled `p->a`, with the member's own storage), in the order of the type's leaves.
        // A call binds each to the leaf of its actual by reference. The entry owns its leaves
        std::vector<CParameter *> structLeaves;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CScopedGlobalRead
// Description			:	A reference, made inside a user function, to a global built-in variable that is valid
//							only in some shader types (L, Cl, Ol, ...), or to an extern that stands for one.
//							The shader type is not known while a function defined before the shader body is
//							parsed, so the reference is recorded on the function and checked when the function is
//							inlined (CFuncallExpression::getCode).
struct CScopedGlobalRead {
        std::string name;
        CSourceLocation where;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CFunction
// Description			:	This class holds the code and the environment belonging to a user defined function
// Comments				:	The function class holds a list of parameters to itself,
//							a list of variables defined in it, and a list of functions defined in it. Note that
//							every { } pair actually defines a function. Such blocks don't have any parameters.
//							addParameter / addVariable / addFunction functions MUST be used to insert new stuff
//							into the function and getVariable / getFunction must be used to query for a symbol.
//							(getXXX functions will also check the parent)
//							The parent function can be NULL only for the top level function (only one exists)
//							Note that functions are expanded as in-line, so they don't need unique names
//							to appear in the generated code
class CFunction : public CSymbol {
    public:
        // The parameters to the constructor are:
        // The name of the function as it appears in the source code
        // The function owning this function
        CFunction(const char *, CFunction *);
        ~CFunction();
        CFunction(const CFunction &) = delete;
        CFunction &operator=(const CFunction &) = delete;

        CParameter *addParameter(const char *, int, int); // Adds a parameter into the papameter list. Retuns NULL if a parameter with the same name exists
        CVariable *addVariable(const char *, int, int);   // Adds a variable into the variable list. Returns NULL if a variable with the same name exists
        CFunction *addFunction(const char *);             // Adds a function into the function list.

        [[nodiscard]] CVariable *getVariable(const char *, int probe = FALSE); // Gets the variable record associated with the name. Returns null if the variable doesn't exist
                                                                               // Gets the function associated with the name and the parameter list. Retuns NULL if not found
        [[nodiscard]] CFunction *getFunction(const char *, CList<CExpression *> *, int returnType = SLC_NONE);

        CExpression *initExpression;
        CExpression *code;

        bool isIlluminanceFrame = false; // the loop frame of an illuminance (GitHub #444): a break or continue count may not reach past it

        CParameter *returnValue;         // The return value
        int returnValueGiven;            // TRUE if the return value was given
        CList<CParameter *> *parameters; // List of parameters
        CList<CVariable *> *variables;   // List of variables
        CList<CFunction *> *functions;   // List of functions
        char *funcName;                  // Name of the function
        CFunction *parent;               // Parent function (in static scope)

        // References to scope-restricted globals made while the shader type was not known yet (see
        // CScopedGlobalRead), and whether they were checked already (a function is checked once, at its
        // first inlining)
        std::vector<CScopedGlobalRead> scopedReads;
        bool scopedReadsChecked = false;

        // Spec 044: the struct variables declared in this function (the aggregate symbols; each is owned by the context's struct registry, and its leaves are
        // in `variables`). getVariable finds `s` here, and a leaf by its spelling `s->a`
        std::vector<CVariable *> aggregates;

        // Spec 044 (Phase 7): the aggregate of the return value of a function that returns a struct (its leaves are the leaves of `returnValue`); a
        // `return` assigns to it. Owned by the context's struct registry. Null for every other function
        CVariable *returnAggregate = nullptr;
};

///////////////////////////////////////////////////////////////////////
// Class				:	CFunctionPrototype
// Description			:	This class holds the signature of a user defined function
// Comments				:	I may want to use this class to add functions exportable from other scripts etc.
//							This class encapsulates a predefined function prototype. Function prototypes
//							are used to designate built-in functions. This class provides functionality to
//							generate built-in function calls for a given parameter list.
//							The prototype string holds the actual signature of the function
//							e.g.:	f=f	means	float	my_function(float)
//									f=F	=		float	my_function(output float) or
//														my_function(float [])
//							Capitol letters mean that the parameter has be passed by reference otherwise
//							they are passed by value. Actually, screw this, all variables are passed
//							by value but since non-output variables are marked RD_ONLY, they won't be
//							changed anyway
class CFunctionPrototype : public CSymbol {
    public:
        // The constructor parameters are:
        // The name of the function as it appears in the source code
        // The prototype string
        // The script that this function can be called from
        CFunctionPrototype(const char *, const char *, int = SLC_GENERIC | SLC_SURFACE | SLC_LIGHT | SLC_DISPLACEMENT | SLC_TRANSFORMATION | SLC_IMAGER | SLC_VOLUME, int nonuniform = FALSE);
        ~CFunctionPrototype();
        CFunctionPrototype(const CFunctionPrototype &) = delete;
        CFunctionPrototype &operator=(const CFunctionPrototype &) = delete;

        // Returns TRUE if the given function matches perfectly to this
        [[nodiscard]] int perfectMatch(const char *, CList<CExpression *> *, int dt = SLC_NONE);
        // Returns TRUE if these two functions are compatible
        [[nodiscard]] int match(const char *, CList<CExpression *> *, int dt = SLC_NONE);
        // Returns the function call code

        char *prototype;       // The prototype of the function (e.g.: "f=f" for sin)
        int compatibleShaders; // A list of compatible shader types
        int functionType;      // Type of the function
        int nonuniform;        // TRUE if want to force non-uniformity
        int dso;               // TRUE if the function is defined in a DSO
};

///////////////////////////////////////////////////////////////////////
// Class				:	CScriptContext
// Description			:	This class is used to hold information about the file being compiled
// Comments				:	The main compiler manager class.
class CScriptContext {
        typedef void (*dsoCallbackFunction)(char *name, char *prototype);

    public:
        CScriptContext(int s = 0);
        ~CScriptContext();
        CScriptContext(const CScriptContext &) = delete;
        CScriptContext &operator=(const CScriptContext &) = delete;

        // Add global junk
        CFunctionPrototype *addBuiltInFunction(const char *, const char *, int, int nonuniform = FALSE);
        void addGlobalVariable(const char *, int, int);
        int compile(FILE *, char *outName = nullptr); // All mighty compile function
        void construct(int settings);                 // The constructor's work (a failure there releases what was built: destroyMembers)
        void destroyMembers();                        // The destructor's work, null-safe

        // The following two functions are
        // used to search the context for a function
        // or a variable
        [[nodiscard]] CFunction *getFunction(const char *, CList<CExpression *> *);
        [[nodiscard]] CVariable *getVariable(const char *);

        void define(CSymbol *);      // Define a symbol here
        void printDefine(CSymbol *); // Print the definition of a symbol

        [[nodiscard]] CVariable *lockRegister(int, int numItems = 1); // Allocate a temporary register
        void releaseRegister(CVariable *);                            // Deallocate a temporary register

        [[nodiscard]] CParameter *newParameter(const char *, int, int); // Create a new parameter to the topmost function
        [[nodiscard]] CVariable *newVariable(const char *, int, int);   // Create a new variable to the topmost function
        [[nodiscard]] CFunction *newFunction(const char *);             // Create a function to the topmost function
        void newLabel(char *);                                          // Create a unique label
        void addVariable(CVariable *);                                  // Create a unique name for the variable
        void addVariable(CVariable *, const char *base);                // ... from a base other than its symbol (a leaf's generated name)

        CFunction *popFunction(); // Pop the topmost function in the function stack

        void uniformParameters();                 // Make all the parameters uniform
        void restoreParameters();                 // Restore all the parameters to their original types
        void generateCode(const char *);          // Prints the generated code into a file (nothing is created when the compile has errors)
        void generateCode(FILE *);                // Prints the generated code into a stream the caller owns (ignored when emitJIT: the IR is retained)
        int compileToStream(FILE *in, FILE *out); // compile(), writing the .rslo text to `out`; FALSE (nothing written) on errors
        bool prepareCode();                       // The checks and the variable collection that precede the output; false when the compile has errors
        void writeCode(FILE *out);                // The output proper (generateCode's second half)

        void enumerateDso(const char *); // Find a DSO and add it into the library

        void error(const char *, ...);                            // Compiler error
        void errorAt(const CSourceLocation &, const char *, ...); // Compiler error at a recorded position (not the lexer's)
        void warningAt(const CSourceLocation &, const char *, ...); // Compiler warning at a recorded position (spec 060, FR-020)
        void warning(const char *, ...);                          // Compiler warning
        [[noreturn]] void fatal(const char *, ...);               // Fatal compiler error: records the diagnostic and throws CCompileAbort
        [[noreturn]] void fatalbailout();                         // Fatal compiler error, standard error message

        // The same with the diagnostic category named (OrRslcCategory: OR_RSLC_CATEGORY_SYNTAX for the lexer and parser, ...IO for
        // a file that cannot be written); error() and warning() are the semantic ones.
        void errorCat(int category, const char *, ...);
        void warningCat(int category, const char *, ...);

        void desire(int); // Desire a particular type
        int undesire();   // Return back to the previous desired type
        int desired();    // Return the desired type

        // Where diagnostics go (spec 043). nullptr is the legacy sink, which prints each record as the compiler always did, so every
        // internal user keeps its output; the API installs a collector.
        rslcapi::IDiagSink *diagSink = nullptr;
        // FR-032: the preprocessor reported an error. The source is still parsed (every diagnostic is produced) but no object is written.
        bool suppressObject = false;
        // Record the IR pass trace (OR_RSLC_FLAG_DUMP_IR); the OPENRENDER_DUMP_IR environment variable still turns it on until
        // Phase 3 removes the environment read.
        bool dumpIR = false;

        int compileError;       // The number of compiler errors
        int compileWarning;     // The number of compiler warnings
        int settings;           // The compiler settings
        int legacyRSLObjectExt; // Force .sdr output extension

        CFunction *rootFunction;                // The topmost function
        CFunction *shaderFunction;              // The shader function
        CList<CVariable *> *variables;          // List of all the variables
        CList<CVariable *> *temporaryRegisters; // List of temporary registers
        int numTemporaryRegisters;              // Number of temporary registers
        int numLabels;                          // Number of labels

        CList<CFunction *> *functionStack;        // The current function stack
        CList<CFunction *> *runtimeFunctionStack; // The runtime function stack
        CFunction *lastFunction;                  // The stack top in the function stack

        CList<char *> *allocatedStrings; // A list of all the allocated strings
                                         // (So that we can deallocated them later at once)
                                         // FIXME: This structure can also be used to prune the allocated strings in
                                         // the middle of compilation if the allocated strings are not needed anymore.
                                         // I may want to add this functionality later.
        TSearchpath *dsoPath;            // Points to the DSO path

        // collectingVariables: true during the variable-collection traversal
        // (formerly "passNo == 0") that populates the variables list before
        // code is emitted.  false during actual code emission.
        bool collectingVariables;
        // The number of illuminance bodies the code being generated is inside (spec 060, FR-021): incremented by CIlluminationLoop::getCode around its body. Functions are
        // inlined at their call sites, so the depth follows calls: a function called only inside illuminance is always at depth 1 or more
        int illuminanceDepth = 0;

        // Spec 044. All per compile: the context is made anew for each one, so a compile that fails half way leaves nothing for the next (FR-027)
        int lastToken = 0;      // the token the scanner returned last (the scanner reads it to tell a variable from a struct type name)
        int hiddenCounter = 0;  // the numbers of the hidden variables the front end makes (`__ctor3`)
        int languageLevel = SLC_LEVEL_RSL1; // set by the pipeline before the parse (api/detect.cpp applyLevel)
        bool layer1Used = false;            // set by the first layer-1 construct the parser accepts; never cleared; selects the stamp and checked accesses
        std::unique_ptr<CStructRegistry> structTypes; // the struct types in scope (a stack of scopes, structs.h); made by construct()
        // The number of varying regions the code being generated is inside (language.md section 7): the branches of an `if` or `?:` and the body of a loop
        // whose condition is not uniform, a loop with a varying break, illuminance, illuminate, solar, gather and its else. It follows inlined calls
        int varyingDepth = 0;
        // True while the code of a shader parameter's default (the Init section) is generated (R19): no layer-1 opcode may appear there, and an array access in it stays
        // the unchecked one. Set by prepareCode()'s collection traversal and by the IR builder around the same expression.
        bool generatingInit = false;
        int lineNo;          // The current line no
        int statementLineNo; // The line number we started parsing
        char *sourceFile;    // The current source file

        char *shaderName; // The name of the shader
        int shaderType;   // The type of the shader

        CList<CFunctionPrototype *> *builtinFunctions; // List of all the built-in functions
        CList<CVariable *> *globalVariables;           // List of all global variables

        // The stuff below is used to keep track of the type context information so that
        // We can figure out what variable type we want to have for "texture" or "noise" like calls
        // The management routines are extremely ugly
        int desiredType; // The desired type in the current context
        CList<int> *desiredTypeStack;

        // The following stuff is used to manage the
        // parameter lists that are passed to functions
        // (somewhat ugly)
        CList<CVariable *> *variableList; // Internal stuff
        CList<CList<CExpression *> *> *actualParameterStack;
        CList<CExpression *> *actualParameters;

        // The positions of the light constructs' keywords, recorded by the grammar's start rules and read by
        // the node that is built at the end of the construct (spec 059)
        std::vector<CSourceLocation> constructLocations;
        int markConstructLocation();             // Record the lexer's position, return its index
        CSourceLocation currentLocation() const; // The lexer's position now
        const CSourceLocation &constructLocation(int i) const { return constructLocations[i]; }

        // Maps each global built-in variable name to the bitmask of shader types
        // in which it is valid (SLC_SURFACE, SLC_LIGHT, etc.).  Zero means valid
        // in all contexts.  Populated by addGlobalVariable(); checked in getVariable().
        std::unordered_map<std::string, int> globalVarScope;

        // Set by oshader when --jit is requested.  If true, compile() retains
        // the optimized IRModule in lastCompiledModule so the caller can emit .slo.
        bool emitJIT = false;
        std::unique_ptr<IRModule> lastCompiledModule; // populated when emitJIT == true

        // Spec 043 (FR-022): when set, writeCode() records the shader's parameters here at the moment it prints the .rslo "#!parameters:" section, the
        // state both formats describe (a later pass makes the parameters uniform and restores them, so the facts are not read from the finished context).
        rslcapi::SShaderFacts *factsOut = nullptr;
};

// thread_local: each compiler thread owns its own context pointer.
// Defined in the Bison grammar prologue (sl.y) and set at the start of
// CScriptContext::compile().
extern thread_local CScriptContext *rslo;
extern void addDSO(char *, char *);

// The names of the shader types in the messages of the construct, global and builtin checks (spec 059):
// shaderTypeName(SLC_DISPLACEMENT) is "displacement"; shaderTypeWithArticle() is "a displacement" or "an imager";
// shaderMaskText(SLC_SURFACE | SLC_VOLUME) is "surface and volume" (a list reads "a, b and c").
const char *shaderTypeName(int shaderType);
std::string shaderTypeWithArticle(int shaderType);
std::string shaderMaskText(int mask);

#endif
