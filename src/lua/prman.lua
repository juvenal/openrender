local prman = {}

local Ri = {}
Ri.__index = Ri

-- Standard Tokens
Ri.FRAMEBUFFER = "framebuffer"
Ri.FILE = "file"
Ri.RGB = "rgb"
Ri.RGBA = "rgba"
Ri.RGBZ = "rgbz"
Ri.RGBAZ = "rgbaz"
Ri.A = "a"
Ri.Z = "z"
Ri.AZ = "az"
Ri.PERSPECTIVE = "perspective"
Ri.ORTHOGRAPHIC = "orthographic"
Ri.HIDDEN = "hidden"
Ri.PAINT = "paint"
Ri.CONSTANT = "constant"
Ri.SMOOTH = "smooth"
Ri.FLATNESS = "flatness"
Ri.FOV = "fov"
Ri.AMBIENTLIGHT = "ambientlight"
Ri.POINTLIGHT = "pointlight"
Ri.DISTANTLIGHT = "distantlight"
Ri.SPOTLIGHT = "spotlight"
Ri.INTENSITY = "intensity"
Ri.LIGHTCOLOR = "lightcolor"
Ri.FROM = "from"
Ri.TO = "to"
Ri.CONEANGLE = "coneangle"
Ri.CONEDELTAANGLE = "conedeltaangle"
Ri.BEAMDISTRIBUTION = "beamdistribution"
Ri.MATTE = "matte"
Ri.METAL = "metal"
Ri.SHINYMETAL = "shinymetal"
Ri.PLASTIC = "plastic"
Ri.PAINTEDPLASTIC = "paintedplastic"
Ri.KA = "ka"
Ri.KD = "kd"
Ri.KS = "ks"
Ri.ROUGHNESS = "roughness"
Ri.KR = "kr"
Ri.TEXTURENAME = "texturename"
Ri.SPECULARCOLOR = "specularcolor"
Ri.DEPTHCUE = "depthcue"
Ri.FOG = "fog"
Ri.BUMPY = "bumpy"
Ri.MINDISTANCE = "mindistance"
Ri.BACKGROUND = "background"
Ri.DISTANCE = "distance"
Ri.AMPLITUDE = "amplitude"
Ri.RASTER = "raster"
Ri.SCREEN = "screen"
Ri.CAMERA = "camera"
Ri.WORLD = "world"
Ri.OBJECT = "object"
Ri.INSIDE = "inside"
Ri.OUTSIDE = "outside"
Ri.LH = "lh"
Ri.RH = "rh"
Ri.P = "P"
Ri.PZ = "Pz"
Ri.PW = "Pw"
Ri.N = "N"
Ri.NP = "Np"
Ri.CS = "Cs"
Ri.OS = "Os"
Ri.S = "s"
Ri.T = "t"
Ri.ST = "st"
Ri.BILINEAR = "bilinear"
Ri.BICUBIC = "bicubic"
Ri.PRIMITIVE = "primitive"
Ri.INTERSECTION = "intersection"
Ri.UNION = "union"
Ri.DIFFERENCE = "difference"
Ri.PERIODIC = "periodic"
Ri.NOWRAP = "nowrap"
Ri.NONPERIODIC = "nonperiodic"
Ri.CLAMP = "clamp"
Ri.BLACK = "black"
Ri.IGNORE = "ignore"
Ri.PRINT = "print"
Ri.ABORT = "abort"
Ri.HANDLER = "handler"
Ri.ORIGIN = "origin"
Ri.IDENTIFIER = "identifier"
Ri.NAME = "name"
Ri.COMMENT = "comment"
Ri.STRUCTURE = "structure"
Ri.VERBATIM = "verbatim"
Ri.LINEAR = "linear"
Ri.CUBIC = "cubic"
Ri.WIDTH = "width"
Ri.CONSTANTWIDTH = "constantwidth"
Ri.CATMULLCLARK = "catmull-clark"
Ri.HOLE = "hole"
Ri.CREASE = "crease"
Ri.CORNER = "corner"
Ri.INTERPOLATEBOUNDARY = "interpolateboundary"
Ri.CURRENT = "current"
Ri.SHADER = "shader"
Ri.EYE = "eye"
Ri.NDC = "NDC"

-- Filters
Ri.BOXFILTER = "box"
Ri.TRIANGLEFILTER = "triangle"
Ri.GAUSSIANFILTER = "gaussian"
Ri.SINCFILTER = "sinc"
Ri.CATMULLROMFILTER = "catmull-rom"
Ri.BLACKMANHARRISFILTER = "blackman-harris"
Ri.MITCHELLFILTER = "mitchell"
Ri.BESSELFILTER = "bessel"
Ri.DISKFILTER = "disk"

-- Other constants
Ri.RI_FALSE = 0
Ri.RI_TRUE = 1
Ri.RI_INFINITY = 1.0e38
Ri.RI_EPSILON = 1.0e-10
Ri.RI_NULL = nil
Ri.VERSION = "1.0.0"

function Ri:new()
    local obj = {
        _stream = nil,
        _is_pipe = false,
        _indent = 0,
        _light_count = 0,
        _object_count = 0,
        _encoder = nil,     -- the binary encoder of the Begin that is open, or nil for text
        _style = nil,       -- the ascii style of the open text writer (a set of names), or nil for the two-space indent of the bindings
        _rib_options = {}   -- what Option("rib", ...) set, for the next Begin
    }
    setmetatable(obj, self)
    return obj
end

local is_array   -- defined below, with the text writer

local function warn(text)
    io.stderr:write("prman.lua: warning: " .. text .. "\n")
end

-- RIB in its binary encoding (RISpec 3.2 Appendix C) for the calls of a binding (spec 073, FR-026). It makes the choices of the C writer
-- (src/ri/output/ribBinaryEncoder.cpp, specs/073-binary-rib/contracts/binary-encoding.md section 5), which the Python binding makes too, so that both
-- write the same bytes for the same calls. The type of a value is the type it has here (math.type): an integer is an integer token, a float an
-- integer token when it is integral and fits in 32 bits and a single otherwise (never a double), an array of floats one float array, an array with an
-- integer or a string the bracket form. A request is defined at its first use, a string of 4 bytes or more at its second. The tables are the writer's
-- own: one encoder is made for each Begin. It needs string.pack, so it is Lua 5.3 or newer.
local Encoder = {}
Encoder.__index = Encoder

local MAX_REQUESTS = 256
local ONE_BYTE_TOKENS = 256
local MAX_TOKENS = 256 + 65536
local MAX_REQUEST_LETTERS = 40
local SHORT_STRING = 15

local function new_encoder()
    return setmetatable({
        requests = {}, num_requests = 0,
        tokens = {}, num_tokens = 0,
        seen_once = {}, num_seen_once = 0,
        out = {}
    }, Encoder)
end

function Encoder:take()
    local data = table.concat(self.out)
    self.out = {}
    return data
end

local function length_bytes(length)
    if length < 256 then return 1 end
    if length < 65536 then return 2 end
    if length < 16777216 then return 3 end
    return 4
end

function Encoder:put(...)
    local out = self.out
    for _, piece in ipairs({...}) do
        out[#out + 1] = piece
    end
end

function Encoder:long_string(data)
    if #data <= SHORT_STRING then
        self:put(string.char(144 + #data))   -- 0220
    else
        local width = length_bytes(#data)
        self:put(string.char(160 + width - 1), string.pack(">I" .. width, #data))   -- 0240
    end
    self:put(data)
end

-- A string: in full the first time, defined as a token at its second use, a token after that
function Encoder:string(data)
    if #data >= 4 then
        local token = self.tokens[data]
        if token == nil and self.num_tokens < MAX_TOKENS and self.seen_once[data] then
            self.seen_once[data] = nil
            self.num_seen_once = self.num_seen_once - 1
            token = self.num_tokens
            self.tokens[data] = token
            self.num_tokens = self.num_tokens + 1
            if token < ONE_BYTE_TOKENS then
                self:put(string.char(205, token))                                   -- 0315
            else
                self:put(string.char(206), string.pack(">I2", token - ONE_BYTE_TOKENS))   -- 0316
            end
            self:long_string(data)
        elseif token == nil and self.num_tokens < MAX_TOKENS and self.num_seen_once < MAX_TOKENS then
            self.seen_once[data] = true
            self.num_seen_once = self.num_seen_once + 1
        end
        if token ~= nil then
            if token < ONE_BYTE_TOKENS then
                self:put(string.char(207, token))                                   -- 0317
            else
                self:put(string.char(208), string.pack(">I2", token - ONE_BYTE_TOKENS))   -- 0320
            end
            return
        end
    end
    self:long_string(data)
end

function Encoder:request(name)
    local code = self.requests[name]
    if code == nil and self.num_requests < MAX_REQUESTS and name:match("^[A-Za-z]+$") and #name <= MAX_REQUEST_LETTERS then
        code = self.num_requests
        self.requests[name] = code
        self.num_requests = self.num_requests + 1
        self:put(string.char(204, code))                                            -- 0314
        self:long_string(name)
    end
    if code ~= nil then
        self:put(string.char(166, code))                                            -- 0246
    else
        self:put(name .. " ")
    end
end

local function single_bytes(value)
    -- string.pack rounds to the nearest single and gives an infinity for a value too large for one
    return string.pack(">f", value)
end

function Encoder:single(value)
    self:put(string.char(164), single_bytes(value))                                 -- 0244
end

function Encoder:integer(value)
    local width = 4
    if value >= -128 and value <= 127 then width = 1
    elseif value >= -32768 and value <= 32767 then width = 2
    elseif value >= -8388608 and value <= 8388607 then width = 3 end
    self:put(string.char(128 + width - 1), string.pack(">i" .. width, value))      -- 0200
end

-- A number that is not in an array: an integer token when it is integral, in 32 bits and not negative zero, else a single
function Encoder:scalar(value)
    if math.type(value) == "integer" then
        if value >= -2147483648 and value <= 2147483647 then
            self:integer(value)
        else
            self:single(value + 0.0)
        end
        return
    end
    if value == value and value ~= math.huge and value ~= -math.huge and value == math.floor(value)
            and not (value == 0 and 1 / value < 0) and value >= -2147483648.0 and value <= 2147483647.0 then
        self:integer(math.tointeger(value))
    else
        self:single(value)
    end
end

-- [...]: one float array when every element is a float, else the bracket form
function Encoder:array(items)
    local all_floats = #items > 0
    for _, x in ipairs(items) do
        if math.type(x) ~= "float" then all_floats = false end
    end
    if all_floats then
        local width = length_bytes(#items)
        self:put(string.char(200 + width - 1), string.pack(">I" .. width, #items))  -- 0310
        for _, x in ipairs(items) do
            self:put(single_bytes(x))
        end
        return
    end
    self:put("[")
    for _, x in ipairs(items) do
        if type(x) == "number" then
            self:scalar(x)
        else
            self:string(tostring(x))
        end
    end
    self:put("]")
end

function Encoder:value(arg)
    local kind = type(arg)
    if kind == "string" then
        self:string(arg)
    elseif kind == "number" then
        self:scalar(arg)
    elseif kind == "table" then
        if is_array(arg) then
            self:array(arg)
        else
            -- A parameter list: a name and its values, whose value is an array even when it is one number or one string
            for k, v in pairs(arg) do
                self:string(tostring(k))
                if type(v) == "table" and is_array(v) then
                    self:array(v)
                elseif type(v) == "table" then
                    self:array({})
                else
                    self:array({v})
                end
            end
        end
    else
        self:string(tostring(arg))
    end
end

function is_array(t)
    if type(t) ~= "table" then return false end
    local i = 0
    for _ in pairs(t) do
        i = i + 1
        if t[i] == nil then return false end
    end
    return i > 0
end

function Ri:_to_rib(arg)
    if arg == nil then
        return ""
    end
    if type(arg) == "string" then
        return '"' .. arg .. '"'
    end
    if type(arg) == "number" then
        return tostring(arg)
    end
    if type(arg) == "table" then
        if is_array(arg) then
            -- String elements have to keep their quotes. RIB has no
            -- unquoted string token, so an array of names -- a blobby's
            -- depth files, a subdivision mesh's tags -- is a parse error
            -- without them, and an *empty* string simply vanished into the
            -- separator (spec 015, FR-005).
            local res = {}
            for _, v in ipairs(arg) do
                if type(v) == "string" then
                    table.insert(res, '"' .. v .. '"')
                else
                    table.insert(res, tostring(v))
                end
            end
            return "[" .. table.concat(res, " ") .. "]"
        else
            -- Dictionary (parameter list)
            local res = {}
            for k, v in pairs(arg) do
                table.insert(res, '"' .. k .. '"')
                local val = self:_to_rib(v)
                if val:sub(1, 1) ~= "[" then
                    val = "[" .. val .. "]"
                end
                table.insert(res, val)
            end
            return table.concat(res, " ")
        end
    end
    return tostring(arg)
end

-- The output controls (spec 073): the values each takes. An Option("rib", ...) sets one, the environment variable is read when there is none, and
-- Begin resolves them
local CONTROLS = {
    format = {values = {ascii = true, binary = true}, names = "ascii, binary", variable = "RIFORMAT"},
    compression = {values = {none = true, gzip = true}, names = "none, gzip", variable = "RICOMPRESSION"},
    asciistyle = {names = "indented, wide", variable = "RIASCIISTYLE"},
}

-- "format" or "string format": the control a key of Option("rib", ...) names, or nil
local function control_named(key)
    local words = {}
    for word in tostring(key):gmatch("%S+") do words[#words + 1] = word end
    if #words == 2 and words[1] == "string" then table.remove(words, 1) end
    if #words == 1 and CONTROLS[words[1]] then return words[1] end
    return nil
end

-- the value of a control, or nil when it is not one: a name, and for asciistyle a set of names ("indented", "wide" or both, separated by commas)
local function parse_control(control, value)
    if control == "asciistyle" then
        local set = {}
        for name in (value .. ","):gmatch("%s*([^,]-)%s*,") do
            if name ~= "indented" and name ~= "wide" then return nil end
            set[name] = true
        end
        return set
    end
    if CONTROLS[control].values[value] then return value end
    return nil
end

function Ri:_set_control(control, value)
    if type(value) == "table" and #value == 1 then value = value[1] end
    local parsed = type(value) == "string" and parse_control(control, value) or nil
    if parsed == nil then
        warn('Option "rib": "' .. tostring(value) .. '" is not a value of ' .. control .. ' (' .. CONTROLS[control].names
             .. '): the option is ignored')
    else
        self._rib_options[control] = parsed
    end
end

-- The option, else the environment variable, else nil (the default)
function Ri:_resolve_control(control)
    if self._rib_options[control] ~= nil then return self._rib_options[control] end
    local variable = CONTROLS[control].variable
    local value = os.getenv(variable)
    if value == nil or value == "" then return nil end
    local parsed = parse_control(control, value)
    if parsed == nil then
        warn("the environment variable " .. variable .. ' is "' .. value .. '", which is not '
             .. (control == "asciistyle" and "a list of " or "one of ") .. CONTROLS[control].names .. ": the default is used")
    end
    return parsed
end

-- No style is set: two spaces a block, as the bindings have always written. A style has the C writer's meaning: a tab a block for `indented`,
-- flush left otherwise (`wide` changes nothing)
function Ri:_indentation()
    if self._style == nil then return string.rep("  ", self._indent) end
    if self._style.indented then return string.rep("\t", self._indent) end
    return ""
end

function Ri:_write(cmd, ...)
    if not self._stream then return end
    local args = {...}
    if self._encoder then
        self._encoder:request(cmd)
        for _, a in ipairs(args) do
            self._encoder:value(a)
        end
        self._stream:write(self._encoder:take())
        self._stream:flush()
        return
    end
    local rib_args = {}
    for _, a in ipairs(args) do
        local r = self:_to_rib(a)
        if r ~= "" then
            table.insert(rib_args, r)
        end
    end
    local line = self:_indentation() .. cmd .. " " .. table.concat(rib_args, " ")
    self._stream:write(line:gsub("%s+$", "") .. "\n")
    self._stream:flush()
end

-- 4.1.1 Graphics State
local function write_header(stream, version)
    stream:write("##RenderMan RIB-Structure 1.1\n")
    stream:write("##Creator openRender " .. version .. "\n")
    stream:write("##CreationDate " .. os.date("%a %b %d %H:%M:%S %Y") .. "\n")
end

function Ri:Begin(name, options)
    local binary = self:_resolve_control("format") == "binary"
    local compress = self:_resolve_control("compression") == "gzip"
    self._style = self:_resolve_control("asciistyle")
    self._encoder = nil
    -- Lua has no gzip: it is one warning and an uncompressed file. Binary output needs string.pack (Lua 5.3): an older Lua writes text, with one warning
    if compress then
        warn("compression \"gzip\" is not available in Lua, which has no gzip: the output is not compressed")
    end
    if binary then
        if string.pack then
            self._encoder = new_encoder()
        else
            warn('format "binary" needs string.pack (Lua 5.3 or newer): the output is text')
            binary = false
        end
    end
    local mode = binary and "wb" or "w"
    if name == nil or name == "" or name == "render" then
        self._stream = io.stdout
    elseif name:match("%.rib$") then
        self._stream = io.open(name, mode)
    else
        -- Command mode. A name such as "scene.rib.gz" is a command, as it has always been (GitHub #319, open: it is not a choice of spec 073)
        local cmd = name
        if options and options ~= "" then
            cmd = cmd .. " " .. options
        end
        self._stream = io.popen(cmd, "w")
        self._is_pipe = true
    end
    write_header(self._stream, self.VERSION)
end

function Ri:End()
    if self._stream and self._stream ~= io.stdout then
        self._stream:close()
        self._stream = nil
        self._is_pipe = false
    end
    self._encoder = nil
end

function Ri:FrameBegin(number)
    self:_write("FrameBegin", number)
    self._indent = self._indent + 1
end

function Ri:FrameEnd()
    self._indent = self._indent - 1
    self:_write("FrameEnd")
end

function Ri:WorldBegin()
    self:_write("WorldBegin")
    self._indent = self._indent + 1
end

function Ri:WorldEnd()
    self._indent = self._indent - 1
    self:_write("WorldEnd")
end

-- 4.1.1 Camera Options
function Ri:Format(xres, yres, aspect)
    self:_write("Format", xres, yres, aspect)
end

function Ri:FrameAspectRatio(aspect)
    self:_write("FrameAspectRatio", aspect)
end

function Ri:ScreenWindow(left, right, bottom, top)
    self:_write("ScreenWindow", left, right, bottom, top)
end

function Ri:CropWindow(xmin, xmax, ymin, ymax)
    self:_write("CropWindow", {xmin, xmax, ymin, ymax})
end

function Ri:Projection(name, parameterlist)
    self:_write("Projection", name, parameterlist)
end

function Ri:Clipping(near, far)
    self:_write("Clipping", near, far)
end

function Ri:ClippingPlane(x, y, z, nx, ny, nz)
    self:_write("ClippingPlane", x, y, z, nx, ny, nz)
end

function Ri:DepthOfField(fstop, focallength, focaldistance)
    self:_write("DepthOfField", fstop, focallength, focaldistance)
end

function Ri:Shutter(smin, smax)
    self:_write("Shutter", smin, smax)
end

-- 4.1.2 Display Options
function Ri:Display(name, type, mode, parameterlist)
    self:_write("Display", name, type, mode, parameterlist)
end

function Ri:PixelVariance(variation)
    self:_write("PixelVariance", variation)
end

function Ri:PixelSamples(xsamples, ysamples)
    self:_write("PixelSamples", xsamples, ysamples)
end

function Ri:PixelFilter(filterfunc, xwidth, ywidth)
    self:_write("PixelFilter", filterfunc, xwidth, ywidth)
end

function Ri:Exposure(gain, gamma)
    self:_write("Exposure", gain, gamma)
end

function Ri:Imager(name, parameterlist)
    self:_write("Imager", name, parameterlist)
end

function Ri:Quantize(type_str, one, qmin, qmax, ampl)
    self:_write("Quantize", type_str, one, qmin, qmax, ampl)
end

function Ri:DisplayChannel(channel, parameterlist)
    self:_write("DisplayChannel", channel, parameterlist)
end

-- 4.1.3 Additional Options
function Ri:Hider(type_str, parameterlist)
    self:_write("Hider", type_str, parameterlist)
end

function Ri:Integrator(name_str, parameterlist)
    self:_write("Integrator", name_str, parameterlist)
end

function Ri:ColorSamples(nRGB, RGBn)
    self:_write("ColorSamples", nRGB, RGBn)
end

function Ri:RelativeDetail(relativedetail)
    self:_write("RelativeDetail", relativedetail)
end

function Ri:Option(name, parameterlist)
    if name == "rib" and type(parameterlist) == "table" and not is_array(parameterlist) and next(parameterlist) ~= nil then
        -- format, compression and asciistyle are the writer's own controls: they are kept for the next Begin and are not written
        local rest, any = {}, false
        for key, value in pairs(parameterlist) do
            local control = control_named(key)
            if control == nil then
                rest[key] = value
                any = true
            else
                self:_set_control(control, value)
            end
        end
        if not any then return end
        parameterlist = rest
    end
    self:_write("Option", name, parameterlist)
end

-- 4.2 Attributes
function Ri:AttributeBegin()
    self:_write("AttributeBegin")
    self._indent = self._indent + 1
end

function Ri:AttributeEnd()
    self._indent = self._indent - 1
    self:_write("AttributeEnd")
end

function Ri:Color(Cs)
    self:_write("Color", Cs)
end

function Ri:Opacity(Os)
    self:_write("Opacity", Os)
end

function Ri:TextureCoordinates(s1, t1, s2, t2, s3, t3, s4, t4)
    self:_write("TextureCoordinates", {s1, t1, s2, t2, s3, t3, s4, t4})
end

-- 4.2.3 Light Sources
function Ri:LightSource(name, parameterlist)
    self._light_count = self._light_count + 1
    self:_write("LightSource", name, self._light_count, parameterlist)
    return self._light_count
end

function Ri:AreaLightSource(name, parameterlist)
    self._light_count = self._light_count + 1
    self:_write("AreaLightSource", name, self._light_count, parameterlist)
    return self._light_count
end

function Ri:Illuminate(light, onoff)
    self:_write("Illuminate", light, onoff)
end

-- 4.2.4 Surface Shading
function Ri:Surface(name, parameterlist)
    self:_write("Surface", name, parameterlist)
end

-- Bxdf "name" "handle" <parameters>: the handle is left out when it is nil (spec 035). Written as two calls because a nil in the middle of
-- _write's argument list would end it.
function Ri:Bxdf(name_str, handle_str, parameterlist)
    if handle_str ~= nil then
        self:_write("Bxdf", name_str, handle_str, parameterlist)
    else
        self:_write("Bxdf", name_str, parameterlist)
    end
end

-- Pattern "name" "handle" <parameters>: the handle is mandatory (spec 034), so a missing or empty one raises here and the helper never writes a
-- statement the parser rejects. A reference parameter is an ordinary entry: { ["reference color Kd"] = "chk:Cout" }
function Ri:Pattern(name_str, handle_str, parameterlist)
    if handle_str == nil or handle_str == "" then
        error("Pattern \"" .. tostring(name_str) .. "\": the handle is mandatory, a reference could never name the node", 2)
    end
    self:_write("Pattern", name_str, handle_str, parameterlist)
end

function Ri:Atmosphere(name, parameterlist)
    self:_write("Atmosphere", name, parameterlist)
end

function Ri:Interior(name, parameterlist)
    self:_write("Interior", name, parameterlist)
end

function Ri:Exterior(name, parameterlist)
    self:_write("Exterior", name, parameterlist)
end

function Ri:ShadingRate(size)
    self:_write("ShadingRate", size)
end

function Ri:ShadingInterpolation(type_str)
    self:_write("ShadingInterpolation", type_str)
end

function Ri:Matte(onoff)
    self:_write("Matte", onoff)
end

-- 4.2.10 Bound
function Ri:Bound(bound)
    self:_write("Bound", bound)
end

function Ri:Detail(bound)
    self:_write("Detail", bound)
end

function Ri:DetailRange(minvis, lowtran, uptran, maxvis)
    self:_write("DetailRange", {minvis, lowtran, uptran, maxvis})
end

function Ri:GeometricApproximation(type_str, value)
    self:_write("GeometricApproximation", type_str, value)
end

function Ri:Orientation(orientation)
    self:_write("Orientation", orientation)
end

function Ri:ReverseOrientation()
    self:_write("ReverseOrientation")
end

function Ri:Sides(nsides)
    self:_write("Sides", nsides)
end

-- 4.3 Transformations
function Ri:Identity()
    self:_write("Identity")
end

function Ri:Transform(transform)
    self:_write("Transform", transform)
end

function Ri:ConcatTransform(transform)
    self:_write("ConcatTransform", transform)
end

function Ri:Perspective(fov)
    self:_write("Perspective", fov)
end

function Ri:Translate(dx, dy, dz)
    self:_write("Translate", dx, dy, dz)
end

function Ri:Rotate(angle, dx, dy, dz)
    self:_write("Rotate", angle, dx, dy, dz)
end

function Ri:Scale(sx, sy, sz)
    self:_write("Scale", sx, sy, sz)
end

function Ri:Skew(angle, dx1, dy1, dz1, dx2, dy2, dz2)
    self:_write("Skew", angle, dx1, dy1, dz1, dx2, dy2, dz2)
end

function Ri:Displacement(name, parameterlist)
    self:_write("Displacement", name, parameterlist)
end

function Ri:CoordinateSystem(space)
    self:_write("CoordinateSystem", space)
end

function Ri:CoordSysTransform(space)
    self:_write("CoordSysTransform", space)
end

function Ri:TransformBegin()
    self:_write("TransformBegin")
    self._indent = self._indent + 1
end

function Ri:TransformEnd()
    self._indent = self._indent - 1
    self:_write("TransformEnd")
end

-- 4.4 Implementation-specific Attributes
function Ri:Attribute(name, parameterlist)
    self:_write("Attribute", name, parameterlist)
end

-- 5 Geometric Primitives
function Ri:Polygon(parameterlist)
    self:_write("Polygon", parameterlist)
end

function Ri:GeneralPolygon(nvertices, parameterlist)
    self:_write("GeneralPolygon", nvertices, parameterlist)
end

function Ri:PointsPolygons(nvertices, vertices, parameterlist)
    self:_write("PointsPolygons", nvertices, vertices, parameterlist)
end

function Ri:PointsGeneralPolygons(nloops, nvertices, vertices, parameterlist)
    self:_write("PointsGeneralPolygons", nloops, nvertices, vertices, parameterlist)
end

function Ri:Basis(ubasis, ustep, vbasis, vstep)
    self:_write("Basis", ubasis, ustep, vbasis, vstep)
end

function Ri:Patch(type_str, parameterlist)
    self:_write("Patch", type_str, parameterlist)
end

function Ri:PatchMesh(type_str, nu, uwrap, nv, vwrap, parameterlist)
    self:_write("PatchMesh", type_str, nu, uwrap, nv, vwrap, parameterlist)
end

function Ri:NuPatch(nu, uorder, uknot, umin, umax, nv, vorder, vknot, vmin, vmax, parameterlist)
    self:_write("NuPatch", nu, uorder, uknot, umin, umax, nv, vorder, vknot, vmin, vmax, parameterlist)
end

function Ri:TrimCurve(ncurves, order, knot, min, max, n, u, v, w)
    self:_write("TrimCurve", ncurves, order, knot, min, max, n, u, v, w)
end

function Ri:Sphere(radius, zmin, zmax, thetamax, parameterlist)
    self:_write("Sphere", radius, zmin, zmax, thetamax, parameterlist)
end

function Ri:Cone(height, radius, thetamax, parameterlist)
    self:_write("Cone", height, radius, thetamax, parameterlist)
end

function Ri:Cylinder(radius, zmin, zmax, thetamax, parameterlist)
    self:_write("Cylinder", radius, zmin, zmax, thetamax, parameterlist)
end

function Ri:Hyperboloid(point1, point2, thetamax, parameterlist)
    self:_write("Hyperboloid", point1, point2, thetamax, parameterlist)
end

function Ri:Paraboloid(rmax, zmin, zmax, thetamax, parameterlist)
    self:_write("Paraboloid", rmax, zmin, zmax, thetamax, parameterlist)
end

function Ri:Disk(height, radius, thetamax, parameterlist)
    self:_write("Disk", height, radius, thetamax, parameterlist)
end

function Ri:Torus(majorrad, minorrad, phimin, phimax, thetamax, parameterlist)
    self:_write("Torus", majorrad, minorrad, phimin, phimax, thetamax, parameterlist)
end

function Ri:Points(parameterlist)
    self:_write("Points", parameterlist)
end

function Ri:Curves(type_str, nvertices, wrap, parameterlist)
    self:_write("Curves", type_str, nvertices, wrap, parameterlist)
end

function Ri:SubdivisionMesh(scheme, nvertices, vertices, tags, nargs, intargs, floatargs, parameterlist)
    tags = tags or {}
    nargs = nargs or {}
    intargs = intargs or {}
    floatargs = floatargs or {}
    self:_write("SubdivisionMesh", scheme, nvertices, vertices, tags, nargs, intargs, floatargs, parameterlist)
end

function Ri:HierarchicalSubdivisionMesh(scheme, nvertices, vertices, tags, nargs, intargs, floatargs, overrideFaceIndex, overrideLevel, overrideTags, overrideValues, parameterlist)
    tags = tags or {}
    nargs = nargs or {}
    intargs = intargs or {}
    floatargs = floatargs or {}
    overrideFaceIndex = overrideFaceIndex or {}
    overrideLevel = overrideLevel or {}
    overrideTags = overrideTags or {}
    overrideValues = overrideValues or {}
    self:_write("HierarchicalSubdivisionMesh", scheme, nvertices, vertices, tags, nargs, intargs, floatargs, overrideFaceIndex, overrideLevel, overrideTags, overrideValues, parameterlist)
end

function Ri:Blobby(nleaf, code, floats, strings, parameterlist)
    self:_write("Blobby", nleaf, code, floats, strings, parameterlist)
end

function Ri:Procedural(procname, args, bound)
    self:_write("Procedural", procname, args, bound)
end

function Ri:Geometry(name, parameterlist)
    self:_write("Geometry", name, parameterlist)
end

function Ri:SolidBegin(operation)
    self:_write("SolidBegin", operation)
    self._indent = self._indent + 1
end

function Ri:SolidEnd()
    self._indent = self._indent - 1
    self:_write("SolidEnd")
end

function Ri:ObjectBegin()
    self._object_count = self._object_count + 1
    self:_write("ObjectBegin", self._object_count)
    self._indent = self._indent + 1
    return self._object_count
end

function Ri:ObjectEnd()
    self._indent = self._indent - 1
    self:_write("ObjectEnd")
end

function Ri:ObjectInstance(handle)
    self:_write("ObjectInstance", handle)
end

-- 6 Motion
function Ri:MotionBegin(times)
    self:_write("MotionBegin", times)
    self._indent = self._indent + 1
end

function Ri:MotionEnd()
    self._indent = self._indent - 1
    self:_write("MotionEnd")
end

-- 7 External Resources
function Ri:MakeTexture(picturename, texturename, swrap, twrap, filterfunc, swidth, twidth, parameterlist)
    self:_write("MakeTexture", picturename, texturename, swrap, twrap, filterfunc, swidth, twidth, parameterlist)
end

function Ri:MakeLatLongEnvironment(picturename, texturename, filterfunc, swidth, twidth, parameterlist)
    self:_write("MakeLatLongEnvironment", picturename, texturename, filterfunc, swidth, twidth, parameterlist)
end

function Ri:MakeCubeFaceEnvironment(px, nx, py, ny, pz, nz, texturename, fov, filterfunc, swidth, twidth, parameterlist)
    self:_write("MakeCubeFaceEnvironment", px, nx, py, ny, pz, nz, texturename, fov, filterfunc, swidth, twidth, parameterlist)
end

function Ri:MakeShadow(picturename, texturename, parameterlist)
    self:_write("MakeShadow", picturename, texturename, parameterlist)
end

function Ri:MakeBrickMap(src, dest, parameterlist)
    self:_write("MakeBrickMap", src, dest, parameterlist)
end

function Ri:ErrorHandler(handler)
    self:_write("ErrorHandler", handler)
end

function Ri:ReadArchive(name, callback, parameterlist)
    self:_write("ReadArchive", name, parameterlist)
end

function Ri:ArchiveBegin(name, parameterlist)
    self:_write("ArchiveBegin", name, parameterlist)
    self._indent = self._indent + 1
end

function Ri:ArchiveEnd()
    self._indent = self._indent - 1
    self:_write("ArchiveEnd")
end

function Ri:ArchiveRecord(type_str, message)
    if self._encoder and self._stream and (type_str == self.COMMENT or type_str == self.STRUCTURE or type_str == self.VERBATIM) then
        -- Comments and verbatim text are text in a binary file too, as the C writer writes them
        local prefix = (type_str == self.COMMENT) and "#" or (type_str == self.STRUCTURE) and "##" or ""
        self._stream:write(prefix .. message .. "\n")
        self._stream:flush()
    elseif type_str == self.COMMENT then
        self:_write("#", message)
    elseif type_str == self.VERBATIM then
        if self._stream then
            self._stream:write(message .. "\n")
        end
    else
        self:_write("ArchiveRecord", type_str, message)
    end
end

function Ri:IfBegin(expr, parameterlist)
    self:_write("IfBegin", expr, parameterlist)
    self._indent = self._indent + 1
end

function Ri:ElseIf(expr, parameterlist)
    self._indent = self._indent - 1
    self:_write("ElseIf", expr, parameterlist)
    self._indent = self._indent + 1
end

function Ri:Else()
    self._indent = self._indent - 1
    self:_write("Else")
    self._indent = self._indent + 1
end

function Ri:IfEnd()
    self._indent = self._indent - 1
    self:_write("IfEnd")
end

function Ri:Resource(handle, type_str, parameterlist)
    self:_write("Resource", handle, type_str, parameterlist)
end

function Ri:ResourceBegin()
    self:_write("ResourceBegin")
    self._indent = self._indent + 1
end

function Ri:ResourceEnd()
    self._indent = self._indent - 1
    self:_write("ResourceEnd")
end

function Ri:Declare(name, declaration)
    self:_write("Declare", name, declaration)
    return name
end

prman.Ri = Ri
return prman
