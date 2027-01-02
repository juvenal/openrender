%{
// Spec 073: flex rescans the token it has so far each time it refills the buffer in the middle of one, so a token of many megabytes (a
// binary string up to 2^26 bytes is legal) costs the square of its length divided by the size of a read. The refill is therefore 1 MiB,
// not flex's 8192; the buffer a file starts with is the 16 KiB it always was. A filter's read returns what it has, never more, so a
// larger request waits for nothing. flex 2.6 defines its defaults (under #ifndef) after this block and flex 2.7 before it (without a
// guard): the #undef makes the two orders give the same scanner, and the macros are read where the scanner reads a file, after this
// block (the generated rib_generated.cpp holds the two values).
#undef YY_BUF_SIZE
#undef YY_READ_BUF_SIZE
#define YY_BUF_SIZE				16384
#define YY_READ_BUF_SIZE		1048576

#include "common/ribString.h"
#include "common/cancel.h"
#include "ribInputFilter.h"

// Saves information about a rib file
typedef struct TRibFile {
	int					ribLineno;
	const char			*ribFile;
	YY_BUFFER_STATE		ribState;
	FILE				*ribIn;		// the input the pushed file was being read from (spec 067: ribAbandonArchives)
	CRibInputFilter		*filter;	// the includer's input filter, with its own tables (spec 073)
	TRibFile			*next;
} TRibFile;

static	TRibFile			*ribStack	=	NULL;

// Spec 073: the filter of the file being read. Every file has one, so every text the scanner sees has come through it; it decodes the binary
// forms of RISpec 3.2 Appendix C and passes ASCII on untouched. ribErrorReported: the \002 rule has reported a binary error, and the parse error
// the grammar raises for the token it returns is not reported a second time (riberror).
static	CRibInputFilter		*ribFilter			=	NULL;
static	bool				ribErrorReported	=	false;

// A string may span lines (a backslash and a newline, RISpec 3.2): count them for the error messages
static inline void ribCountLines(const char *text,int &lineno) {
	for (; *text != '\0'; text++)
		if (*text == '\n')	lineno++;
}

// Tell flex how to define yylex for pure parser
#undef YY_DECL
#define YY_DECL int yylex( YYSTYPE *yylval )

#ifdef HAVE_ZLIB

// Input that cannot be read (damaged compressed data) is a severe error through the normal diagnostic path, which names the file and ends
// the process with 255; flex's own handler would print its text and end it with 2 (spec 067, M6). With the error ignored (-q, an error
// handler that returns) the scene ends where it could be read.
static void ribInputFailed(gzFile file) {
	int			errnum	=	Z_OK;
	const char	*text	=	gzerror(file,&errnum);

	fatal(CODE_BADFILE,"Cannot read the RIB input: %s\n",(text != NULL && text[0] != '\0') ? text : "the data is damaged");
}

// What the filter reads the file with. A read that blocks on a pipe or a terminal is ended by a cancel request (spec 067, R15): the scope makes
// SIGINT and SIGTERM interrupt it, and a failed read with the request set is the end of the input, not an error.
static int ribFilterSource(void *context,char *buffer,int maxLength) {
	/* flex's count is unsigned: test the signed result */
	int	ribRead	=	0;
	{	CInterruptibleRead	interruptible;
		if (!cancelRequested())
			ribRead	=	gzread((gzFile) context,buffer,maxLength);
	}
	if (ribRead < 0) {
		ribRead	=	0;
		if (!cancelRequested())
			ribInputFailed((gzFile) context);
	}
	return ribRead;
}

#else

static int ribFilterSource(void *context,char *buffer,int maxLength) {
	return (int) fread(buffer,1,(size_t) maxLength,(FILE *) context);
}

#endif

// The scanner reads what the filter makes of the file (spec 073)
#undef YY_INPUT
#define YY_INPUT(buf, retval, maxlen)	{																\
											retval	=	(ribFilter != NULL) ? ribFilter->read(buf,(int) maxlen) : 0;	\
										}

// The file name the filter's messages carry: "<stdin>" for standard input, "|N" for a descriptor, else the name as it was given
static const char *ribFilterNameFor(const char *fileName) {
	return (fileName[0] == '-') ? "<stdin>" : fileName;
}

%}
%option never-interactive
%option noyywrap
%option nounput noinput 
%option nodefault
%%
	ribErrorReported	=	false;
Declare												return RIB_DECLARE;
FrameBegin											return RIB_FRAME_BEGIN;
FrameEnd											return RIB_FRAME_END;
WorldBegin											return RIB_WORLD_BEGIN;
WorldEnd											return RIB_WORLD_END;
Format												return RIB_FORMAT;
FrameAspectRatio									return RIB_FRAME_ASPECT_RATIO;
ScreenWindow										return RIB_SCREEN_WINDOW;
CropWindow											return RIB_CROP_WINDOW;
Projection											return RIB_PROJECTION;
Clipping											return RIB_CLIPPING;
ClippingPlane										return RIB_CLIPPING_PLANE;
DepthOfField										return RIB_DEPTH_OF_FIELD;
Shutter												return RIB_SHUTTER;
PixelVariance										return RIB_PIXEL_VARIANCE;
PixelSamples										return RIB_PIXEL_SAMPLES;
PixelFilter											return RIB_PIXEL_FILTER;
Exposure											return RIB_EXPOSURE;
Imager												return RIB_IMAGER;
Quantize											return RIB_QUANTIZE;
Display												return RIB_DISPLAY;
DisplayChannel										return RIB_DISPLAYCHANNEL;
Hider												return RIB_HIDER;
Integrator											return RIB_INTEGRATOR;
Bxdf												return RIB_BXDF;
Pattern												return RIB_PATTERN;
ColorSamples										return RIB_COLOR_SAMPLES;
RelativeDetail										return RIB_RELATIVE_DETAIL;
Option												return RIB_OPTION;

AttributeBegin										return RIB_ATTRIBUTE_BEGIN;
AttributeEnd										return RIB_ATTRIBUTE_END;
Color												return RIB_COLOR;
Opacity												return RIB_OPACITY;
TextureCoordinates									return RIB_TEXTURE_COORDINATES;
LightSource											return RIB_LIGHT_SOURCE;
AreaLightSource										return RIB_AREA_LIGHT_SOURCE;
Illuminate											return RIB_ILLUMINATE;
Surface												return RIB_SURFACE;
Atmosphere											return RIB_ATMOSPHERE;
Interior											return RIB_INTERIOR;
Exterior											return RIB_EXTERIOR;
ShadingRate											return RIB_SHADING_RATE;
ShadingInterpolation								return RIB_SHADING_INTERPOLATION;
Matte												return RIB_MATTE;
Bound												return RIB_BOUND;
Detail												return RIB_DETAIL;
DetailRange											return RIB_DETAIL_RANGE;
GeometricApproximation								return RIB_GEOMETRIC_APPROXIMATION;
GeometricRepresentation								return RIB_GEOMETRIC_REPRESENTATION;
Orientation											return RIB_ORIENTATION;
ReverseOrientation									return RIB_REVERSE_ORIENTATION;
Sides												return RIB_SIDES;

Identity											return RIB_IDENTITY;
Transform											return RIB_TRANSFORM;
ConcatTransform										return RIB_CONCAT_TRANSFORM;
Perspective											return RIB_PERSPECTIVE;
Translate											return RIB_TRANSLATE;
Rotate												return RIB_ROTATE;
Scale												return RIB_SCALE;
Skew												return RIB_SKEW;
Deformation											return RIB_DEFORMATION;
Displacement										return RIB_DISPLACEMENT;
CoordinateSystem									return RIB_COORDINATE_SYSTEM;
CoordSysTransform									return RIB_COORDINATE_SYS_TRANSFORM;

TransformBegin										return RIB_TRANSFORM_BEGIN;
TransformEnd										return RIB_TRANSFORM_END;

Attribute											return RIB_ATTRIBUTE;

Polygon												return RIB_POLYGON;
GeneralPolygon										return RIB_GENERAL_POLYGON;
PointsPolygons										return RIB_POINTS_POLYGONS;
PointsGeneralPolygons								return RIB_POINTS_GENERAL_POLYGONS;
Basis												return RIB_BASIS;
Patch												return RIB_PATCH;
PatchMesh											return RIB_PATCH_MESH;
NuPatch												return RIB_NU_PATCH;
TrimCurve											return RIB_TRIM_CURVE;

Sphere												return RIB_SPHERE;
Cone												return RIB_CONE;
Cylinder											return RIB_CYLINDER;
Hyperboloid											return RIB_HYPERBOLOID;
Paraboloid											return RIB_PARABOLOID;
Disk												return RIB_DISK;
Torus												return RIB_TORUS;
Curves												return RIB_CURVES;
Points												return RIB_POINTS;
SubdivisionMesh										return RIB_SUBDIVISION_MESH;
HierarchicalSubdivisionMesh							return RIB_HIERARCHICAL_SUBDIVISION_MESH;
Blobby												return RIB_BLOBBY;
Geometry											return RIB_GEOMETRY;

Procedural											return RIB_PROCEDURAL;

SolidBegin											return RIB_SOLID_BEGIN;
SolidEnd											return RIB_SOLID_END;

ObjectBegin											return RIB_OBJECT_BEGIN;
ObjectEnd											return RIB_OBJECT_END;

ObjectInstance										return RIB_OBJECT_INSTANCE;

MotionBegin											return RIB_MOTION_BEGIN;
MotionEnd											return RIB_MOTION_END;

MakeTexture											return RIB_MAKE_TEXTURE;
MakeBrickMap										return RIB_MAKE_BRICKMAP;
MakeBump											return RIB_MAKE_BUMP;
MakeLatLongEnvironment								return RIB_MAKE_LAT_LONG_ENVIRONMENT;
MakeCubeFaceEnvironment								return RIB_MAKE_CUBE_FACE_ENVIRONMENT;
MakeShadow											return RIB_MAKE_SHADOW;

ArchiveRecord										return RIB_ARCHIVE_RECORD;

ArchiveBegin										return RIB_ARCHIVE_BEGIN;
ArchiveEnd											return RIB_ARCHIVE_END;

Resource											return RIB_RESOURCE;
ResourceBegin										return RIB_RESOURCE_BEGIN;
ResourceEnd											return RIB_RESOURCE_END;

IfBegin												return RIB_IFBEGIN;
IfEnd												return RIB_IFEND;
ElseIf												return RIB_ELSEIF;
Else												return RIB_ELSE;


ReadArchive[ \t]*\"([^\"\\]|\\(.|\n))*\"							{
														// The name is as long as the token: a name of any length fits (spec 073, FR-014)
														std::vector<char>	nameBuffer((size_t) ribleng + 1);
														char			*fileName	=	nameBuffer.data();
														char			*start	=	strchr(ribtext,'\"');
														char			location[OS_MAX_PATH_LENGTH];
														COptions		*options;

														assert(start != NULL);

														strcpy(fileName,start+1);

														fileName[strlen(fileName)-1]	=	'\0';
																					ribDecodeString(fileName);
																					ribCountLines(ribtext,ribLineno);

														options		=	renderMan ? renderMan->getOptions() : NULL;

														// Look for the file at the usual locations. A context that
														// doesn't track a real COptions (see CRiInterface::getOptions())
														// degrades to no search path here, rather than crashing --
														// an explicit relative/absolute archive path still resolves,
														// since that's the branch of locateFile() that never touches
														// the search path at all. A name that cannot fit a path (OS_MAX_PATH_LENGTH,
														// the size of the buffers the search fills) names no file.
														if (strlen(fileName) < OS_MAX_PATH_LENGTH && riLocateFile(location,fileName,options ? options->archivePath : NULL,TRUE) == TRUE) {
															FILE	*in;

															info(CODE_RESOLUTION,"\"%s\" -> \"%s\"\n",fileName,location);

#ifdef HAVE_ZLIB
															in = (FILE *) gzopen( location, "r" );
#else
															in = fopen( location, "r" );
#endif

															if (in != NULL) {
																TRibFile	*newFile	=	new TRibFile;

																newFile->ribLineno		=	ribLineno;
																newFile->ribState		=	YY_CURRENT_BUFFER;
																newFile->ribIn			=	ribin;
																newFile->ribFile		=	ribFile;
																newFile->filter			=	ribFilter;
																newFile->next			=	ribStack;
																ribStack				=	newFile;

																ribFile					=	strdup(fileName);
																ribLineno				=	1;																
																ribin					=	in;
																ribFilter				=	new CRibInputFilter(ribFilterSource,in,fileName,ribPlainFileSize(location));
																rib_switch_to_buffer(rib_create_buffer( ribin, YY_BUF_SIZE ) );
																BEGIN(INITIAL);
															} else {
																error(CODE_NOFILE,"Failed to open \"%s\"\n",location);
															}
														} else {
															error(CODE_NOFILE,"Failed to find \"%s(.rib)\"\n",fileName);
														}
													}

ErrorHandler										return RIB_ERROR_HANDLER;

version												return RIB_VERSION;
[0-9]+\.[0-9]+\.[0-9]+								return RIB_VERSION_STRING;

\[													return RIB_ARRAY_BEGIN;
\]													return RIB_ARRAY_END;

\"([^\"\\]|\\(.|\n))*\"								{   ribCountLines(ribtext,ribLineno); yylval->string	=	rstrdup(ribtext+1,globalArena);	if (yylval->string[0] != '\0') yylval->string[strlen(yylval->string)-1] = '\0'; /* a string that starts with a NUL copies as empty: nothing to cut (GitHub #538) */ ribDecodeString(yylval->string); return RIB_TEXT;}
[+-]?([0-9]+|([0-9]*(\.[0-9]+)?)([eE][+-]?[0-9]+)?)	{	/*sscanf(ribtext,"%f",&yylval->real);*/ yylval->real = (float) atof(ribtext); return RIB_FLOAT; }
[+-]?([0-9]+|([0-9]+(\.[0-9]*)?)([eE][+-]?[0-9]+)?)	{	/*sscanf(ribtext,"%f",&yylval->real);*/ yylval->real = (float) atof(ribtext); return RIB_FLOAT; }

\001[0-9a-f]{8}										{	// a number the filter decoded: the bit pattern of the float (spec 073)
														unsigned int	bits	=	(unsigned int) strtoul(ribtext+1,NULL,16);
														memcpy(&yylval->real,&bits,sizeof(float));
														return RIB_FLOAT;
													}
\002													{	// an error the filter found: its record is the oldest in the queue (spec 073)
														SRibFilterError	filterError;

														if (ribFilter != NULL && ribFilter->popError(filterError)) {
															ribReportFilterError(ribFilter->name(),filterError);
															if (filterError.kind == RIBERR_NUL_STRING)	;	// a warning: the string was delivered
															else	{
																// the grammar raises its parse error for this token: the report above is the message
																ribErrorReported	=	true;
																return RIB_UNKNOWN_CHARACTER;
															}
														} else {
															return RIB_UNKNOWN_CHARACTER;
														}
													}
[\t\r ]												;
#\!.*												{	yylval->string	=	rstrdup(ribtext+2,globalArena);	return RIB_STRUCTURE_COMMENT;	}
#.*													;
\n													{	ribLineno++; }
<<EOF>>												{
														if (ribStack == NULL) {
															yyterminate();
														} else 	{
															TRibFile	*nextFile	=	ribStack->next;
															rib_delete_buffer( YY_CURRENT_BUFFER );
#ifdef HAVE_ZLIB
															gzclose((gzFile)ribin);
#else
															fclose(ribin);
#endif
															free((char *) ribFile);
															rib_switch_to_buffer(ribStack->ribState);
															delete ribFilter;
															ribFilter	=	ribStack->filter;
															ribLineno	=	ribStack->ribLineno;
															ribFile		=	ribStack->ribFile;
															delete ribStack;
															ribStack	=	nextFile;
														}
													}
\377												{	// Terminate parsing for a runprogram
														if (ribStack == NULL) {
															yyterminate();
														} else 	{
															TRibFile	*nextFile	=	ribStack->next;
															rib_delete_buffer( YY_CURRENT_BUFFER );
															
#ifdef HAVE_ZLIB
															gzclose((gzFile)ribin);
#else
															fclose(ribin);
#endif

															free((char *) ribFile);
															rib_switch_to_buffer(ribStack->ribState);
															delete ribFilter;
															ribFilter	=	ribStack->filter;
															ribLineno	=	ribStack->ribLineno;
															ribFile		=	ribStack->ribFile;
															delete ribStack;
															ribStack	=	nextFile;
														}
													}
.													{	// GitHub #373: no other rule matches this character; flex's default rule would echo it to stdout, so the parser gets it as a bad token
														return RIB_UNKNOWN_CHARACTER;
													}
%%
