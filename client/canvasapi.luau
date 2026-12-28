--!strict
-- CanvasAPI for scripts: shares the screen with other mods. Goes in scripts/lib.
--
--   local Canvas = require("canvasapi")
--   local x, y = Canvas.place("my_mod", wantedX, wantedY, w, h) -- each frame, then draw at x, y
--
-- Not calling place() means hidden. Without CanvasAPI installed you get wantedX, wantedY
-- back. Units are overlay pixels, as in vise.ui.viewport_size(). A third result, alpha, is
-- under 1 while the element fades for lack of room; at 0, x and y are off the screen. That is
-- also so on an element's first frame or two, until its place is known.
export type Options = {
    toast: boolean?, -- a short message: stacked after permanent elements
    priority: number?, -- starting order, the player can change it
    max_w: number?, -- room to reserve up front
    max_h: number?,
    label: string?, -- its name in the CanvasAPI menu
}
type Item = {
    x: number, y: number, w: number, h: number, extra: string, opts: Options?,
    wire: string, -- its key as it is sent
    seen: number, idle: number, born: number, on: boolean, changed: boolean, fresh: boolean,
    fx: number, fy: number, fa: number, -- where the slide started
    dx: number, dy: number, da: number, -- where it goes, added to the wanted place
    t: number,
}
local Canvas = {}
local SLIDE, OFF = 0.2, -20000
local PATIENCE = 0.5 -- how long something new stays unseen at most, waiting for its place
local items: { [string]: Item } = {}
local byWire: { [string]: Item } = {}
local clock, beat, heard = 0, 0, -99
local now_ms = vise.perf and vise.perf.now_ms
local function now(): number
    return if now_ms then now_ms() / 1000 else clock
end
local loaded = now()
local ticked = 0 -- time in which ticks came: while they stand still, no answer is expected

-- The script that uses this, so that the plugin does not arrange its drawing a second
-- time. Error messages start with the file they come from; level by level, up to the caller.
local FILE = ""
local function nameCaller()
    for level = 2, 8 do
        local _, text = pcall(function() error("", level) end)
        local name = string.match(tostring(text), "([^/\\:%[%]\"]+%.luau)")
        if name and name ~= "canvasapi.luau" then
            FILE = string.gsub(name, "[|;\"\\]", "")
            return
        end
    end
end
local function send(body: string)
    pcall(vise.events.emit, "canvasapi.v1.in", FILE .. ";" .. body)
end
local function clean(s: string): string
    return string.sub(string.gsub(s, "[%c|;\"\\]", " "), 1, 90)
end
-- A key that can be sent and saved. One that has to be changed for that gets a number, to stay apart from others.
local function usable(key: string): string
    if #key > 0 and #key <= 90 and not string.find(key, "[%c|;\"\\]") and not string.find(key, "^%s") and not string.find(key, "%s$") then
        return key
    end
    local sum = 5381
    for i = 1, #key do sum = (sum * 33 + string.byte(key, i)) % 4294967296 end
    return "_" .. string.sub(string.gsub(key, "[^%w_ ]", "_"), 1, 70) .. string.format("_%.0f", sum)
end
local function extras(o: Options?): string
    if not o then return "|0|0|0|0|" end
    return string.format("|%d|%d|%.0f|%.0f|%s", if o.toast then 1 else 0, o.priority or 0, o.max_w or 0, o.max_h or 0,
        if o.label then clean(o.label) else "")
end
local function spot(it: Item, t: number): (number, number, number)
    local k = math.clamp((t - it.t) / SLIDE, 0, 1)
    if k >= 1 then
        if it.da == 0 then return OFF, OFF, 0 end
        return it.dx, it.dy, it.da
    end
    k = 1 - (1 - k) ^ 3
    return it.fx + (it.dx - it.fx) * k, it.fy + (it.dy - it.fy) * k, it.fa + (it.da - it.fa) * k
end

function Canvas.place(key: string, x: number, y: number, w: number, h: number, opts: Options?): (number, number, number)
    local t = now()
    local it = items[key]
    if not it then
        it = { x = 0, y = 0, w = 0, h = 0, extra = extras(opts), opts = opts,
            wire = usable(key), seen = t, idle = 0, born = t,
            on = false, changed = false, fresh = true,
            fx = 0, fy = 0, fa = 1, dx = 0, dy = 0, da = 1, t = -9 }
        items[key], byWire[it.wire] = it, it
        if FILE == "" then nameCaller() end
    end
    it.seen, it.idle = t, 0
    if x ~= it.x or y ~= it.y or w ~= it.w or h ~= it.h or not it.on then
        if not it.on then
            it.on, it.fresh, it.born = true, true, t
        end
        it.x, it.y, it.w, it.h, it.changed = x, y, w, h, true
    end
    if opts ~= it.opts then -- the same table, or none, costs nothing
        local extra = extras(opts)
        if extra ~= it.extra then it.extra, it.changed = extra, true end
        it.opts = opts
    end
    if heard < 0 and t - loaded < PATIENCE / 2 then return OFF, OFF, 0 end -- is there anybody? Asked, not answered yet
    if heard < ticked - 5 then return x, y, 1 end -- nobody is arranging
    -- Its place comes with the next tick. Drawn where it wants until then, it would flash over what is there.
    if it.fresh and t - it.born < PATIENCE then return OFF, OFF, 0 end
    local dx, dy, a = spot(it, t)
    return x + dx, y + dy, a
end
-- Optional: at once instead of after a fifth of a second without place().
function Canvas.hide(key: string)
    local it = items[key]
    if it and it.on then it.seen, it.idle = -99, 99 end
end
-- Shows a notice when this project has a newer release than version. Call it once, at the top of the
-- script. url is the project's address, https://github.com/owner/project.
function Canvas.update(name: string, version: string, url: string)
    local function part(s: string): string return string.sub(string.gsub(s, "[%c|\"\\]", " "), 1, 200) end
    pcall(vise.events.emit, "canvasapi.v1.update", part(name) .. "|" .. part(version) .. "|" .. part(url))
end
-- Shows a ready-made message and keeps it in the history of the F11 menu. Call it once for each message.
-- mod is your mod's name; title or text may be "". seconds: leave it out for as long as it takes to read,
-- or give -1 to put the message in the history only.
function Canvas.toast(mod: string, title: string, text: string?, seconds: number?)
    local function part(s: any, most: number): string
        s = tostring(s)
        if #s <= most then return s end
        while most > 0 and bit32.band(string.byte(s, most + 1), 0xC0) == 0x80 do most -= 1 end -- whole characters
        return string.sub(s, 1, most)
    end
    local m, t = part(mod, 48), part(title or "", 120)
    pcall(vise.events.emit, "canvasapi.v1.toast",
        string.format("%d|%d|%.2f|", #m, #t, seconds or 0) .. m .. t .. part(text or "", 400))
end
-- Whether CanvasAPI is installed and answering.
function Canvas.active(): boolean
    return heard >= ticked - 5
end

vise.events.on("canvasapi.v1.out", function(text)
    if type(text) ~= "string" then return end
    local t = now()
    if heard < ticked - 5 then -- it has just started: tell it everything
        for _, it in items do it.changed = true end
    end
    heard = ticked
    local first = true
    for row in string.gmatch(text, "[^;]+") do
        if first then
            first = false
            continue
        end
        local key, dx, dy, shown = string.match(row, "^([^|]+)|([^|]+)|([^|]+)|(%d)")
        local it = if key then byWire[key] else nil
        if it then
            local a = if shown == "1" then 1 else 0
            local fx, fy, fa = spot(it, t)
            it.dx, it.dy, it.da = tonumber(dx) or 0, tonumber(dy) or 0, a
            if it.fresh or fa <= 0 then -- not on the screen yet: nothing to slide from
                fx, fy, fa = it.dx, it.dy, if it.fresh then a else 0
            end
            it.fx, it.fy, it.fa, it.t = fx, fy, fa, if it.fresh then t - 1 else t
            it.fresh = false
        end
    end
end)
vise.on_tick(function(dt)
    clock += dt
    beat += dt
    ticked += math.min(dt, 0.25)
    local t, alive = now(), beat >= 1
    if alive then beat = 0 end
    local out: { string } = {}
    for key, it in items do
        it.idle += 1
        if alive and it.fresh then it.changed = true end -- no answer yet: ask again
        if not it.on then
            if t - it.seen > 30 then items[key], byWire[it.wire] = nil, nil end
        elseif t - it.seen > 0.2 and it.idle > 3 then -- not only a slow frame
            it.on = false
            table.insert(out, "h|" .. it.wire)
        elseif it.changed then
            it.changed = false
            table.insert(out, string.format("p|%s|%.1f|%.1f|%.1f|%.1f%s", it.wire, it.x, it.y, it.w, it.h, it.extra))
        elseif alive then
            table.insert(out, "a|" .. it.wire)
        end
    end
    if #out > 0 then send(table.concat(out, ";")) end
end)
vise.on_unload(function()
    local out: { string } = {}
    for _, it in items do
        if it.on then table.insert(out, "h|" .. it.wire) end
    end
    if #out > 0 then send(table.concat(out, ";")) end
end)
send("hello")
return Canvas
