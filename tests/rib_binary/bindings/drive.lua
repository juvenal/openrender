-- drive.lua: spec 073 (binary RIB) test support, not a test. Runs a list of calls through the Lua binding (src/lua/prman.lua).
--
--   drive.lua <calls> <out> [<modes>]
--
-- The list and its typed arguments are described in drive.py, which reads the same file. <modes>, when given, receives a line for each
-- way the binding opens its output. DRIVE_NO_PACK=1 in the environment removes string.pack, as a Lua older than 5.3 has it.
local here = debug.getinfo(1, "S").source:sub(2):match("(.*[/\\])") or "./"
package.path = (os.getenv("PRMAN_LUA_DIR") or (here .. "../../../src/lua")) .. "/?.lua;" .. package.path

local calls, out, modes_file = arg[1], arg[2], arg[3]

local function split(text, separator)
    local parts = {}
    local from = 1
    while true do
        local at = text:find(separator, from, true)
        if not at then
            parts[#parts + 1] = text:sub(from)
            return parts
        end
        parts[#parts + 1] = text:sub(from, at - 1)
        from = at + #separator
    end
end

local parse
function parse(text)
    local kind, rest = text:match("^(%a):(.*)$")
    if kind == "f" then
        if rest == "inf" then return 1 / 0 end
        if rest == "-inf" then return -1 / 0 end
        local value = tonumber(rest)
        if value == 0 and rest:sub(1, 1) == "-" then return -0.0 end
        return value + 0.0
    elseif kind == "i" then
        return math.tointeger(tonumber(rest))
    elseif kind == "s" then
        return (rest:gsub("@OUT@", function() return out end))
    elseif kind == "n" then
        return nil
    elseif kind == "a" then
        local list = {}
        if rest ~= "" then
            for _, element in ipairs(split(rest, ",")) do list[#list + 1] = parse(element) end
        end
        return list
    elseif kind == "d" then
        local key, value = rest:match("^([^=]*)=(.*)$")
        return { [key] = parse(value) }
    end
    error("drive.lua: cannot read the argument " .. text)
end

local lines = {}
for line in io.lines(calls) do lines[#lines + 1] = line end

if os.getenv("DRIVE_NO_PACK") == "1" then string.pack = nil end

local modes = modes_file and io.open(modes_file, "w") or nil
if modes then
    local real_open, real_popen = io.open, io.popen
    io.open = function(name, mode, ...)
        modes:write("open ", mode or "r", "\n")
        modes:flush()
        return real_open(name, mode, ...)
    end
    io.popen = function(command, mode, ...)
        modes:write("popen ", mode or "r", "\n")
        modes:flush()
        return real_popen(command, mode, ...)
    end
end

local Ri = require("prman").Ri
local ri = Ri:new()
for _, line in ipairs(lines) do
    if line:match("%S") and line:sub(1, 1) ~= "#" then
        local fields = split(line, "\t")
        local args = {}
        for i = 2, #fields do args[i - 1] = parse(fields[i]) end
        ri[fields[1]](ri, table.unpack(args, 1, #fields - 1))
    end
end
