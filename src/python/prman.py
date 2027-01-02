import gzip
import io
import math
import os
import sys
import struct
import subprocess
import shlex
import time


def _warn(text):
    sys.stderr.write("prman.py: warning: " + text + "\n")


def _bytes(text):
    return text.encode("utf-8", "surrogateescape")


class _RibEncoder:
    """RIB in its binary encoding (RISpec 3.2 Appendix C) for the calls of a binding.

    It makes the choices of the C writer (src/ri/output/ribBinaryEncoder.cpp, specs/073-binary-rib/contracts/binary-encoding.md section 5), which
    the Lua binding makes too, so that both write the same bytes for the same calls. The type of a value is the type it has here: an integer is an
    integer token, a float an integer token when it is integral and fits in 32 bits and a single otherwise (never a double), an array of floats one
    float array, an array with an integer or a string the bracket form. A request is defined at its first use, a string of 4 bytes or more at its
    second. The tables are the writer's own: one encoder is made for each Begin.
    """

    _MAX_REQUESTS = 256
    _ONE_BYTE_TOKENS = 256
    _MAX_TOKENS = 256 + 65536
    _MAX_REQUEST_LETTERS = 40
    _SHORT_STRING = 15

    def __init__(self):
        self._requests = {}
        self._tokens = {}
        self._seen_once = set()
        self._out = bytearray()

    def take(self):
        data = bytes(self._out)
        self._out.clear()
        return data

    @staticmethod
    def _length_bytes(length):
        if length < 1 << 8:
            return 1
        if length < 1 << 16:
            return 2
        if length < 1 << 24:
            return 3
        return 4

    def _string(self, data):
        if len(data) <= self._SHORT_STRING:
            self._out.append(0o220 + len(data))
        else:
            width = self._length_bytes(len(data))
            self._out.append(0o240 + width - 1)
            self._out += len(data).to_bytes(width, "big")
        self._out += data

    def string(self, text):
        """A string: in full the first time, defined as a token at its second use, a token after that."""
        data = _bytes(text)
        if len(data) >= 4:
            token = self._tokens.get(data)
            if token is None and len(self._tokens) < self._MAX_TOKENS and data in self._seen_once:
                self._seen_once.discard(data)
                token = len(self._tokens)
                self._tokens[data] = token
                if token < self._ONE_BYTE_TOKENS:
                    self._out += bytes((0o315, token))
                else:
                    self._out.append(0o316)
                    self._out += (token - self._ONE_BYTE_TOKENS).to_bytes(2, "big")
                self._string(data)
            elif token is None and len(self._tokens) < self._MAX_TOKENS and len(self._seen_once) < self._MAX_TOKENS:
                self._seen_once.add(data)
            if token is not None:
                if token < self._ONE_BYTE_TOKENS:
                    self._out += bytes((0o317, token))
                else:
                    self._out.append(0o320)
                    self._out += (token - self._ONE_BYTE_TOKENS).to_bytes(2, "big")
                return
        self._string(data)

    def request(self, name):
        code = self._requests.get(name)
        if code is None and len(self._requests) < self._MAX_REQUESTS and name.isascii() and name.isalpha() and len(name) <= self._MAX_REQUEST_LETTERS:
            code = len(self._requests)
            self._requests[name] = code
            self._out += bytes((0o314, code))
            self._string(name.encode("ascii"))
        if code is not None:
            self._out += bytes((0o246, code))
        else:
            self._out += _bytes(name) + b" "

    @staticmethod
    def _single_bytes(value):
        try:
            return struct.pack(">f", value)
        except OverflowError:
            return struct.pack(">f", math.copysign(math.inf, value))

    def _single(self, value):
        self._out.append(0o244)
        self._out += self._single_bytes(value)

    def _integer(self, value):
        width = 1 if -128 <= value <= 127 else 2 if -32768 <= value <= 32767 else 3 if -8388608 <= value <= 8388607 else 4
        self._out.append(0o200 + width - 1)
        self._out += value.to_bytes(width, "big", signed=True)

    @staticmethod
    def _as_float(value):
        try:
            return float(value)
        except OverflowError:
            return math.copysign(math.inf, value)

    def scalar(self, value):
        """A number that is not in an array: an integer token when it is integral, in 32 bits and not negative zero, else a single."""
        if isinstance(value, int):
            if -2147483648 <= value <= 2147483647:
                self._integer(int(value))
            else:
                self._single(self._as_float(value))
            return
        if math.isfinite(value) and value == math.floor(value) and not (value == 0 and math.copysign(1.0, value) < 0) \
                and -2147483648.0 <= value <= 2147483647.0:
            self._integer(int(value))
        else:
            self._single(value)

    def array(self, items):
        """[...]: one float array when every element is a float, else the bracket form."""
        items = list(items)
        if items and all(isinstance(x, float) for x in items):
            width = self._length_bytes(len(items))
            self._out.append(0o310 + width - 1)
            self._out += len(items).to_bytes(width, "big")
            for x in items:
                self._out += self._single_bytes(x)
            return
        self._out += b"["
        for x in items:
            if isinstance(x, (int, float)):
                self.scalar(x)
            else:
                self.string(x if isinstance(x, str) else str(x))
        self._out += b"]"

    def value(self, arg):
        if isinstance(arg, str):
            self.string(arg)
        elif isinstance(arg, (int, float)):
            self.scalar(arg)
        elif isinstance(arg, (list, tuple)):
            self.array(arg)
        elif isinstance(arg, dict):
            for key, val in arg.items():
                self.string(str(key))
                if isinstance(val, (list, tuple)):
                    self.array(val)
                else:
                    self.array([] if val is None else [val])
        else:
            self.string(str(arg))


class Ri:
    # Standard Tokens
    FRAMEBUFFER = "framebuffer"
    FILE = "file"
    RGB = "rgb"
    RGBA = "rgba"
    RGBZ = "rgbz"
    RGBAZ = "rgbaz"
    A = "a"
    Z = "z"
    AZ = "az"
    PERSPECTIVE = "perspective"
    ORTHOGRAPHIC = "orthographic"
    HIDDEN = "hidden"
    PAINT = "paint"
    CONSTANT = "constant"
    SMOOTH = "smooth"
    FLATNESS = "flatness"
    FOV = "fov"
    AMBIENTLIGHT = "ambientlight"
    POINTLIGHT = "pointlight"
    DISTANTLIGHT = "distantlight"
    SPOTLIGHT = "spotlight"
    INTENSITY = "intensity"
    LIGHTCOLOR = "lightcolor"
    FROM = "from"
    TO = "to"
    CONEANGLE = "coneangle"
    CONEDELTAANGLE = "conedeltaangle"
    BEAMDISTRIBUTION = "beamdistribution"
    MATTE = "matte"
    METAL = "metal"
    SHINYMETAL = "shinymetal"
    PLASTIC = "plastic"
    PAINTEDPLASTIC = "paintedplastic"
    KA = "ka"
    KD = "kd"
    KS = "ks"
    ROUGHNESS = "roughness"
    KR = "kr"
    TEXTURENAME = "texturename"
    SPECULARCOLOR = "specularcolor"
    DEPTHCUE = "depthcue"
    FOG = "fog"
    BUMPY = "bumpy"
    MINDISTANCE = "mindistance"
    BACKGROUND = "background"
    DISTANCE = "distance"
    AMPLITUDE = "amplitude"
    RASTER = "raster"
    SCREEN = "screen"
    CAMERA = "camera"
    WORLD = "world"
    OBJECT = "object"
    INSIDE = "inside"
    OUTSIDE = "outside"
    LH = "lh"
    RH = "rh"
    P = "P"
    PZ = "Pz"
    PW = "Pw"
    N = "N"
    NP = "Np"
    CS = "Cs"
    OS = "Os"
    S = "s"
    T = "t"
    ST = "st"
    BILINEAR = "bilinear"
    BICUBIC = "bicubic"
    PRIMITIVE = "primitive"
    INTERSECTION = "intersection"
    UNION = "union"
    DIFFERENCE = "difference"
    PERIODIC = "periodic"
    NOWRAP = "nowrap"
    NONPERIODIC = "nonperiodic"
    CLAMP = "clamp"
    BLACK = "black"
    IGNORE = "ignore"
    PRINT = "print"
    ABORT = "abort"
    HANDLER = "handler"
    ORIGIN = "origin"
    IDENTIFIER = "identifier"
    NAME = "name"
    COMMENT = "comment"
    STRUCTURE = "structure"
    VERBATIM = "verbatim"
    LINEAR = "linear"
    CUBIC = "cubic"
    WIDTH = "width"
    CONSTANTWIDTH = "constantwidth"
    CATMULLCLARK = "catmull-clark"
    HOLE = "hole"
    CREASE = "crease"
    CORNER = "corner"
    INTERPOLATEBOUNDARY = "interpolateboundary"
    CURRENT = "current"
    SHADER = "shader"
    EYE = "eye"
    NDC = "NDC"

    # Filters
    BOXFILTER = "box"
    TRIANGLEFILTER = "triangle"
    GAUSSIANFILTER = "gaussian"
    SINCFILTER = "sinc"
    CATMULLROMFILTER = "catmull-rom"
    BLACKMANHARRISFILTER = "blackman-harris"
    MITCHELLFILTER = "mitchell"
    BESSELFILTER = "bessel"
    DISKFILTER = "disk"

    # Other constants
    RI_FALSE = 0
    RI_TRUE = 1
    RI_INFINITY = 1.0e38
    RI_EPSILON = 1.0e-10
    RI_NULL = None
    VERSION = "1.0.0"

    # The output controls (spec 073): the values each takes, the first being the default. An Option("rib", ...) sets one, the environment variable
    # named next to it is read when there is none, and Begin resolves them
    _CONTROLS = {
        "format": (("ascii", "binary"), "RIFORMAT"),
        "compression": (("none", "gzip"), "RICOMPRESSION"),
        "asciistyle": (("indented", "wide"), "RIASCIISTYLE"),
    }

    def __init__(self):
        self._stream = None
        self._proc = None
        self._indent = 0
        self._light_count = 0
        self._object_count = 0
        self._encoder = None       # the binary encoder of the Begin that is open, or None for text
        self._style = None         # the ascii style of the open text writer, or None for the two-space indent of the bindings
        self._compressed = False
        self._closers = []
        self._rib_options = {}     # what Option("rib", ...) set, for the next Begin

    def _to_rib(self, arg):
        if arg is None:
            return ""
        if isinstance(arg, str):
            # Tokens should be quoted if they are names/paths, but some keywords might not be.
            # However, RI C Bind passes strings for tokens. RIB usually quotes them.
            return f'"{arg}"'
        if isinstance(arg, (int, float)):
            return str(arg)
        if isinstance(arg, (list, tuple)):
            # String elements have to keep their quotes. RIB has no
            # unquoted string token, so an array of names -- a blobby's
            # depth files, a subdivision mesh's tags -- is a parse error
            # without them, and an *empty* string simply vanished into the
            # separator (spec 015, FR-005).
            return "[" + " ".join(
                '"%s"' % x if isinstance(x, str) else str(x) for x in arg) + "]"
        if isinstance(arg, dict):
            res = []
            for k, v in arg.items():
                res.append(f'"{k}"')
                val = self._to_rib(v)
                if not val.startswith("["):
                    val = f"[{val}]"
                res.append(val)
            return " ".join(res)
        return str(arg)

    def _write(self, cmd, *args):
        if not self._stream:
            return

        if self._encoder is not None:
            self._encoder.request(cmd)
            for a in args:
                if a is not None:
                    self._encoder.value(a)
            self._emit(self._encoder.take())
            return

        rib_args = [self._to_rib(a) for a in args if a is not None]
        line = self._indentation() + cmd + " " + " ".join(rib_args)
        self._stream.write(line.rstrip() + "\n")
        if not self._compressed and hasattr(self._stream, "flush"):
            self._stream.flush()

    def _indentation(self):
        # No style is set: two spaces a block, as the bindings have always written. A style has the C writer's meaning: a tab a block for `indented`,
        # flush left otherwise (`wide` changes nothing)
        if self._style is None:
            return "  " * self._indent
        return "\t" * self._indent if "indented" in self._style else ""

    def _emit(self, data):
        # Bytes of a binary writer, one statement at a time; a compressed stream is flushed when it is closed
        self._stream.write(data)
        if not self._compressed:
            self._stream.flush()

    # The output controls
    @classmethod
    def _control_named(cls, key):
        # "format" or "string format"
        words = str(key).split()
        if len(words) == 2 and words[0] == "string":
            words = words[1:]
        return words[0] if len(words) == 1 and words[0] in cls._CONTROLS else None

    @staticmethod
    def _style_of(value):
        # "indented", "wide" or both, separated by commas; None for anything else
        names = [name.strip() for name in value.split(",")]
        if all(name in ("indented", "wide") for name in names):
            return frozenset(names)
        return None

    def _parse_control(self, control, value):
        choices = self._CONTROLS[control][0]
        if control == "asciistyle":
            return self._style_of(value)
        return value if value in choices else None

    def _set_control(self, control, value):
        if isinstance(value, (list, tuple)) and len(value) == 1:
            value = value[0]
        parsed = self._parse_control(control, value) if isinstance(value, str) else None
        if parsed is None:
            _warn('Option "rib": "%s" is not a value of %s (%s): the option is ignored'
                  % (value, control, ", ".join(self._CONTROLS[control][0])))
        else:
            self._rib_options[control] = parsed

    def _resolve_control(self, control):
        # The option, else the environment variable, else None (the default)
        if control in self._rib_options:
            return self._rib_options[control]
        choices, variable = self._CONTROLS[control]
        value = os.environ.get(variable)
        if not value:
            return None
        parsed = self._parse_control(control, value)
        if parsed is None:
            what = "a list of" if control == "asciistyle" else "one of"
            _warn('the environment variable %s is "%s", which is not %s %s: the default is used'
                  % (variable, value, what, ", ".join(choices)))
        return parsed

    def Option(self, name, parameterlist=None):
        if name == "rib" and isinstance(parameterlist, dict) and parameterlist:
            # format, compression and asciistyle are the writer's own controls: they are kept for the next Begin and are not written
            rest = {}
            for key, value in parameterlist.items():
                control = self._control_named(key)
                if control is None:
                    rest[key] = value
                else:
                    self._set_control(control, value)
            if not rest:
                return
            parameterlist = rest
        self._write("Option", name, parameterlist)

    # 4.1.1 Graphics State
    def _write_header(self):
        if self._encoder is not None:
            self._emit(("##RenderMan RIB-Structure 1.1\n"
                        f"##Creator openRender {self.VERSION}\n"
                        f"##CreationDate {time.asctime()}\n").encode("ascii"))
            return
        self._stream.write("##RenderMan RIB-Structure 1.1\n")
        self._stream.write(f"##Creator openRender {self.VERSION}\n")
        self._stream.write(f"##CreationDate {time.asctime()}\n")

    def Begin(self, name=None, options=""):
        binary = self._resolve_control("format") == "binary"
        self._compressed = self._resolve_control("compression") == "gzip"
        self._style = self._resolve_control("asciistyle")
        self._encoder = _RibEncoder() if binary else None
        self._closers = []
        if binary or self._compressed:
            self._stream = self._open_bytes(name, options, binary)
        elif name is None or name == "" or name == "render":
            self._stream = sys.stdout
        elif name.endswith(".rib"):
            self._stream = open(name, "w")
        else:
            # Command mode (e.g., "orender", "prman")
            cmd = name
            if options:
                cmd += " " + options
            self._proc = subprocess.Popen(
                shlex.split(cmd),
                stdin=subprocess.PIPE,
                text=True,
                bufsize=1
            )
            self._stream = self._proc.stdin
        self._write_header()

    def _open_bytes(self, name, options, binary):
        # A binary or a compressed writer: the file is opened "wb" (through the gzip module when it is compressed), standard output is its buffer,
        # and the pipe to a command is not a text pipe. Compressed text is written through a UTF-8 text layer over the gzip stream
        if name is None or name == "" or name == "render":
            sys.stdout.flush()
            target = sys.stdout.buffer
        elif name.endswith(".rib"):
            target = None
        else:
            cmd = name
            if options:
                cmd += " " + options
            self._proc = subprocess.Popen(shlex.split(cmd), stdin=subprocess.PIPE)
            target = self._proc.stdin
        if target is None:
            stream = gzip.open(name, "wb") if self._compressed else open(name, "wb")
            self._closers.append(stream)
        elif self._compressed:
            stream = gzip.GzipFile(fileobj=target, mode="wb")
            self._closers.append(stream)
        else:
            stream = target
        if not binary:
            stream = io.TextIOWrapper(stream, encoding="utf-8", write_through=True)
            self._closers.insert(0, stream)
        return stream

    def End(self):
        for closer in self._closers:
            closer.close()
        self._closers = []
        if self._proc:
            if self._proc.stdin:
                self._proc.stdin.close()
            self._proc.wait()
            self._proc = None
            self._stream = None
        elif self._stream and self._stream != sys.stdout:
            if self._stream is sys.stdout.buffer:
                self._stream.flush()
            else:
                self._stream.close()
            self._stream = None
        self._encoder = None

    def FrameBegin(self, number):
        self._write("FrameBegin", number)
        self._indent += 1

    def FrameEnd(self):
        self._indent -= 1
        self._write("FrameEnd")

    def WorldBegin(self):
        self._write("WorldBegin")
        self._indent += 1

    def WorldEnd(self):
        self._indent -= 1
        self._write("WorldEnd")

    # 4.1.1 Camera Options
    def Format(self, xres, yres, aspect):
        self._write("Format", xres, yres, aspect)

    def FrameAspectRatio(self, aspect):
        self._write("FrameAspectRatio", aspect)

    def ScreenWindow(self, left, right, bottom, top):
        self._write("ScreenWindow", left, right, bottom, top)

    def CropWindow(self, xmin, xmax, ymin, ymax):
        self._write("CropWindow", [xmin, xmax, ymin, ymax])

    def Projection(self, name, parameterlist=None):
        self._write("Projection", name, parameterlist)

    def Clipping(self, near, far):
        self._write("Clipping", near, far)

    def ClippingPlane(self, x, y, z, nx, ny, nz):
        self._write("ClippingPlane", x, y, z, nx, ny, nz)

    def DepthOfField(self, fstop, focallength, focaldistance):
        self._write("DepthOfField", fstop, focallength, focaldistance)

    def Shutter(self, smin, smax):
        self._write("Shutter", smin, smax)

    # 4.1.2 Display Options
    def Display(self, name, type, mode, parameterlist=None):
        self._write("Display", name, type, mode, parameterlist)

    def PixelVariance(self, variation):
        self._write("PixelVariance", variation)

    def PixelSamples(self, xsamples, ysamples):
        self._write("PixelSamples", xsamples, ysamples)

    def PixelFilter(self, filterfunc, xwidth, ywidth):
        self._write("PixelFilter", filterfunc, xwidth, ywidth)

    def Exposure(self, gain, gamma):
        self._write("Exposure", gain, gamma)

    def Imager(self, name, parameterlist=None):
        self._write("Imager", name, parameterlist)

    def Quantize(self, type, one, qmin, qmax, ampl):
        self._write("Quantize", type, one, qmin, qmax, ampl)

    def DisplayChannel(self, channel, parameterlist=None):
        self._write("DisplayChannel", channel, parameterlist)

    # 4.1.3 Additional Options
    def Hider(self, type, parameterlist=None):
        self._write("Hider", type, parameterlist)

    def Integrator(self, name, parameterlist=None):
        self._write("Integrator", name, parameterlist)

    def ColorSamples(self, nRGB, RGBn):
        self._write("ColorSamples", nRGB, RGBn)

    def RelativeDetail(self, relativedetail):
        self._write("RelativeDetail", relativedetail)

    # 4.2 Attributes
    def AttributeBegin(self):
        self._write("AttributeBegin")
        self._indent += 1

    def AttributeEnd(self):
        self._indent -= 1
        self._write("AttributeEnd")

    def Color(self, Cs):
        self._write("Color", Cs)

    def Opacity(self, Os):
        self._write("Opacity", Os)

    def TextureCoordinates(self, s1, t1, s2, t2, s3, t3, s4, t4):
        self._write("TextureCoordinates", [s1, t1, s2, t2, s3, t3, s4, t4])

    # 4.2.3 Light Sources
    def LightSource(self, name, parameterlist=None):
        self._light_count += 1
        self._write("LightSource", name, self._light_count, parameterlist)
        return self._light_count

    def AreaLightSource(self, name, parameterlist=None):
        self._light_count += 1
        self._write("AreaLightSource", name, self._light_count, parameterlist)
        return self._light_count

    def Illuminate(self, light, onoff):
        self._write("Illuminate", light, onoff)

    # 4.2.4 Surface Shading
    def Surface(self, name, parameterlist=None):
        self._write("Surface", name, parameterlist)

    def Bxdf(self, name, handle=None, parameterlist=None):
        # Bxdf "name" "handle" <parameters>: the handle is left out when it is None (spec 035)
        self._write("Bxdf", name, handle, parameterlist)

    def Pattern(self, name, handle, parameterlist=None):
        # Pattern "name" "handle" <parameters>: the handle is mandatory (spec 034), so a missing or empty one raises here and the helper never writes a
        # statement the parser rejects. A reference parameter is an ordinary entry: {"reference color Kd": "chk:Cout"}
        if handle is None or handle == "":
            raise ValueError("Pattern %r: the handle is mandatory, a reference could never name the node" % (name,))
        self._write("Pattern", name, handle, parameterlist)

    def Atmosphere(self, name, parameterlist=None):
        self._write("Atmosphere", name, parameterlist)

    def Interior(self, name, parameterlist=None):
        self._write("Interior", name, parameterlist)

    def Exterior(self, name, parameterlist=None):
        self._write("Exterior", name, parameterlist)

    def ShadingRate(self, size):
        self._write("ShadingRate", size)

    def ShadingInterpolation(self, type):
        self._write("ShadingInterpolation", type)

    def Matte(self, onoff):
        self._write("Matte", onoff)

    # 4.2.10 Bound
    def Bound(self, bound):
        self._write("Bound", bound)

    def Detail(self, bound):
        self._write("Detail", bound)

    def DetailRange(self, minvis, lowtran, uptran, maxvis):
        self._write("DetailRange", [minvis, lowtran, uptran, maxvis])

    def GeometricApproximation(self, type, value):
        self._write("GeometricApproximation", type, value)

    def Orientation(self, orientation):
        self._write("Orientation", orientation)

    def ReverseOrientation(self):
        self._write("ReverseOrientation")

    def Sides(self, nsides):
        self._write("Sides", nsides)

    # 4.3 Transformations
    def Identity(self):
        self._write("Identity")

    def Transform(self, transform):
        self._write("Transform", transform)

    def ConcatTransform(self, transform):
        self._write("ConcatTransform", transform)

    def Perspective(self, fov):
        self._write("Perspective", fov)

    def Translate(self, dx, dy, dz):
        self._write("Translate", dx, dy, dz)

    def Rotate(self, angle, dx, dy, dz):
        self._write("Rotate", angle, dx, dy, dz)

    def Scale(self, sx, sy, sz):
        self._write("Scale", sx, sy, sz)

    def Skew(self, angle, dx1, dy1, dz1, dx2, dy2, dz2):
        self._write("Skew", angle, dx1, dy1, dz1, dx2, dy2, dz2)

    def Displacement(self, name, parameterlist=None):
        self._write("Displacement", name, parameterlist)

    def CoordinateSystem(self, space):
        self._write("CoordinateSystem", space)

    def CoordSysTransform(self, space):
        self._write("CoordSysTransform", space)

    def TransformBegin(self):
        self._write("TransformBegin")
        self._indent += 1

    def TransformEnd(self):
        self._indent -= 1
        self._write("TransformEnd")

    # 4.4 Implementation-specific Attributes
    def Attribute(self, name, parameterlist=None):
        self._write("Attribute", name, parameterlist)

    # 5 Geometric Primitives
    def Polygon(self, parameterlist=None):
        self._write("Polygon", parameterlist)

    def GeneralPolygon(self, nvertices, parameterlist=None):
        self._write("GeneralPolygon", nvertices, parameterlist)

    def PointsPolygons(self, nvertices, vertices, parameterlist=None):
        self._write("PointsPolygons", nvertices, vertices, parameterlist)

    def PointsGeneralPolygons(self, nloops, nvertices, vertices, parameterlist=None):
        self._write("PointsGeneralPolygons", nloops, nvertices, vertices, parameterlist)

    def Basis(self, ubasis, ustep, vbasis, vstep):
        self._write("Basis", ubasis, ustep, vbasis, vstep)

    def Patch(self, type, parameterlist=None):
        self._write("Patch", type, parameterlist)

    def PatchMesh(self, type, nu, uwrap, nv, vwrap, parameterlist=None):
        self._write("PatchMesh", type, nu, uwrap, nv, vwrap, parameterlist)

    def NuPatch(self, nu, uorder, uknot, umin, umax, nv, vorder, vknot, vmin, vmax, parameterlist=None):
        self._write("NuPatch", nu, uorder, uknot, umin, umax, nv, vorder, vknot, vmin, vmax, parameterlist)

    def TrimCurve(self, ncurves, order, knot, min, max, n, u, v, w):
        self._write("TrimCurve", ncurves, order, knot, min, max, n, u, v, w)

    def Sphere(self, radius, zmin, zmax, thetamax, parameterlist=None):
        self._write("Sphere", radius, zmin, zmax, thetamax, parameterlist)

    def Cone(self, height, radius, thetamax, parameterlist=None):
        self._write("Cone", height, radius, thetamax, parameterlist)

    def Cylinder(self, radius, zmin, zmax, thetamax, parameterlist=None):
        self._write("Cylinder", radius, zmin, zmax, thetamax, parameterlist)

    def Hyperboloid(self, point1, point2, thetamax, parameterlist=None):
        self._write("Hyperboloid", point1, point2, thetamax, parameterlist)

    def Paraboloid(self, rmax, zmin, zmax, thetamax, parameterlist=None):
        self._write("Paraboloid", rmax, zmin, zmax, thetamax, parameterlist)

    def Disk(self, height, radius, thetamax, parameterlist=None):
        self._write("Disk", height, radius, thetamax, parameterlist)

    def Torus(self, majorrad, minorrad, phimin, phimax, thetamax, parameterlist=None):
        self._write("Torus", majorrad, minorrad, phimin, phimax, thetamax, parameterlist)

    def Points(self, parameterlist=None):
        self._write("Points", parameterlist)

    def Curves(self, type, nvertices, wrap, parameterlist=None):
        self._write("Curves", type, nvertices, wrap, parameterlist)

    def SubdivisionMesh(self, scheme, nvertices, vertices, tags=None, nargs=None, intargs=None, floatargs=None, parameterlist=None):
        if tags is None: tags = []
        if nargs is None: nargs = []
        if intargs is None: intargs = []
        if floatargs is None: floatargs = []
        self._write("SubdivisionMesh", scheme, nvertices, vertices, tags, nargs, intargs, floatargs, parameterlist)

    def Blobby(self, nleaf, code, floats, strings, parameterlist=None):
        self._write("Blobby", nleaf, code, floats, strings, parameterlist)

    def Procedural(self, procname, args, bound):
        self._write("Procedural", procname, args, bound)

    def Geometry(self, name, parameterlist=None):
        self._write("Geometry", name, parameterlist)

    def SolidBegin(self, operation):
        self._write("SolidBegin", operation)
        self._indent += 1

    def SolidEnd(self):
        self._indent -= 1
        self._write("SolidEnd")

    def ObjectBegin(self):
        self._object_count += 1
        self._write("ObjectBegin", self._object_count)
        self._indent += 1
        return self._object_count

    def ObjectEnd(self):
        self._indent -= 1
        self._write("ObjectEnd")

    def ObjectInstance(self, handle):
        self._write("ObjectInstance", handle)

    # 6 Motion
    def MotionBegin(self, times):
        self._write("MotionBegin", times)
        self._indent += 1

    def MotionEnd(self):
        self._indent -= 1
        self._write("MotionEnd")

    # 7 External Resources
    def MakeTexture(self, picturename, texturename, swrap, twrap, filterfunc, swidth, twidth, parameterlist=None):
        self._write("MakeTexture", picturename, texturename, swrap, twrap, filterfunc, swidth, twidth, parameterlist)

    def MakeLatLongEnvironment(self, picturename, texturename, filterfunc, swidth, twidth, parameterlist=None):
        self._write("MakeLatLongEnvironment", picturename, texturename, filterfunc, swidth, twidth, parameterlist)

    def MakeCubeFaceEnvironment(self, px, nx, py, ny, pz, nz, texturename, fov, filterfunc, swidth, twidth, parameterlist=None):
        self._write("MakeCubeFaceEnvironment", px, nx, py, ny, pz, nz, texturename, fov, filterfunc, swidth, twidth, parameterlist)

    def MakeShadow(self, picturename, texturename, parameterlist=None):
        self._write("MakeShadow", picturename, texturename, parameterlist)

    def MakeBrickMap(self, src, dest, parameterlist=None):
        self._write("MakeBrickMap", src, dest, parameterlist)

    def ErrorHandler(self, handler):
        self._write("ErrorHandler", handler)

    def ReadArchive(self, name, callback=None, parameterlist=None):
        # Callback is handled on the C side, for RIB we just write the command
        self._write("ReadArchive", name, parameterlist)

    def ArchiveBegin(self, name, parameterlist=None):
        self._write("ArchiveBegin", name, parameterlist)
        self._indent += 1

    def ArchiveEnd(self):
        self._indent -= 1
        self._write("ArchiveEnd")

    def ArchiveRecord(self, type, message):
        if self._encoder is not None and self._stream:
            # Comments and verbatim text are text in a binary file too, as the C writer writes them
            prefix = {self.COMMENT: "#", self.STRUCTURE: "##", self.VERBATIM: ""}.get(type)
            if prefix is None:
                self._write("ArchiveRecord", type, message)
            else:
                self._emit(_bytes(prefix + message + "\n"))
        elif type == self.COMMENT:
            self._write("#", message)
        elif type == self.VERBATIM:
            if self._stream:
                self._stream.write(message + "\n")
        else:
            self._write("ArchiveRecord", type, message)

    def IfBegin(self, expr, parameterlist=None):
        self._write("IfBegin", expr, parameterlist)
        self._indent += 1

    def ElseIf(self, expr, parameterlist=None):
        self._indent -= 1
        self._write("ElseIf", expr, parameterlist)
        self._indent += 1

    def Else(self):
        self._indent -= 1
        self._write("Else")
        self._indent += 1

    def IfEnd(self):
        self._indent -= 1
        self._write("IfEnd")

    def Resource(self, handle, type, parameterlist=None):
        self._write("Resource", handle, type, parameterlist)

    def ResourceBegin(self):
        self._write("ResourceBegin")
        self._indent += 1

    def ResourceEnd(self):
        self._indent -= 1
        self._write("ResourceEnd")

    # Helper for token declaration
    def Declare(self, name, declaration):
        self._write("Declare", name, declaration)
        return name
