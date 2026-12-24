-- For screenshots: five made-up mods and their messages, all written for the same two corners.
-- Ctrl+Q: with and without CanvasAPI, to take both pictures from one spot. Ctrl+W: a settings panel.
local hasCanvas, Canvas = pcall(require, "canvasapi")
local MESSAGE = { toast = true, label = "Pickups" }
local with, settings = true, false
local time, changed = 0, 0

vise.on_tick(function(dt)
    time += dt
    local ctrl = vise.input.is_down("CTRL")
    if ctrl and vise.input.just_pressed("Q") then with, changed = not with, time end
    if ctrl and vise.input.just_pressed("W") then settings = not settings end
end)

local ui = vise.ui
local u = 1 -- everything below is written for 1080 lines
local function box(x, y, w, h, c, a, round) ui.draw_rect(x, y, w, h, c[1], c[2], c[3], c[4] * a, round * u) end
local function text(x, y, s, size, c, a, bold, align)
    ui.draw_text_px(x, y, s, size * u, c[1], c[2], c[3], (c[4] or 1) * a, if bold then 1 else 0, align or 0)
end
local WHITE, SOFT = { 1, 1, 1 }, { 0.71, 0.75, 0.8 }
local INK, PAPER = { 0.11, 0.12, 0.15, 0.94 }, { 0.96, 0.94, 0.91, 0.96 }
local AMBER, BROWN = { 0.95, 0.78, 0.39, 0.96 }, { 0.2, 0.15, 0.04 }
local GREEN, MOSS, LEAF = { 0.15, 0.23, 0.18, 0.94 }, { 0.08, 0.14, 0.1, 1 }, { 0.5, 0.75, 0.42, 1 }
local CORAL, PLUM = { 0.89, 0.53, 0.35, 1 }, { 0.35, 0.24, 0.61, 0.96 }
local NIGHT, MINT = { 0.06, 0.09, 0.11, 0.96 }, { 0.31, 0.82, 0.71 }

-- key, width, height, at the bottom, drawing, options
local mods = {
    { "show_quest", 340, 118, false, function(x, y, a, w, h)
        box(x, y, w, h, AMBER, a, 4)
        text(x + 18 * u, y + 14 * u, "Deliver the car", 24, BROWN, a, true)
        text(x + 18 * u, y + 48 * u, "Reach the marina", 20, BROWN, a)
        text(x + 18 * u, y + 78 * u, "1.5 miles to go", 20, BROWN, a)
    end, { label = "Quest log", priority = 1 } },
    { "show_radio", 340, 92, false, function(x, y, a, w, h)
        box(x, y, w, h, INK, a, 14)
        box(x + 14 * u, y + 14 * u, 64 * u, 64 * u, CORAL, a, 8)
        box(x + 26 * u, y + 26 * u, 40 * u, 40 * u, INK, a, 20)
        box(x + 40 * u, y + 40 * u, 12 * u, 12 * u, CORAL, a, 6)
        text(x + 94 * u, y + 18 * u, "Harbor FM", 25, WHITE, a, true)
        text(x + 94 * u, y + 50 * u, "Night Drive", 20, SOFT, a)
    end, { label = "Harbor FM", priority = 3 } },
    { "show_clock", 250, 62, false, function(x, y, a, w, h)
        box(x, y, w, h, PAPER, a, 31)
        text(x + 34 * u, y + 15 * u, "18:42", 30, INK, a, true)
        text(x + 136 * u, y + 20 * u, "Friday", 22, INK, a)
    end, { label = "Clock", priority = 2 } },
    { "show_trip", 300, 96, true, function(x, y, a, w, h)
        box(x, y, w, h, NIGHT, a, 18)
        text(x + 20 * u, y + 14 * u, "Trip", 20, SOFT, a)
        text(x + 20 * u, y + 42 * u, "12.8 mi", 34, WHITE, a, true)
        text(x + w - 20 * u, y + 52 * u, "24 min", 22, MINT, a, false, 2)
    end, { label = "Trip", priority = 1 } },
    { "show_fuel", 260, 56, true, function(x, y, a, w, h)
        box(x, y, w, h, GREEN, a, 8)
        text(x + 18 * u, y + 16 * u, "Fuel", 22, WHITE, a, true)
        box(x + 78 * u, y + 21 * u, 164 * u, 14 * u, MOSS, a, 7)
        box(x + 78 * u, y + 21 * u, 105 * u, 14 * u, LEAF, a, 7)
    end, { label = "Fuel" } },
}
local messages = { "Picked up: Toolbox", "Garage unlocked" }
local rows = { { "Units", "mph" }, { "Size", "100%" }, { "Color", "Mint" }, { "Position", "Bottom right" }, { "Fade when parked", "On" }, { "Night mode", "Automatic" }, { "Sound", "Off" } }

ui.on_hud(function()
    local vw, vh = ui.viewport_size()
    u = vh / 1080
    if settings then
        local x, y, w = vw - 620 * u, 24 * u, 596 * u
        box(x, y, w, vh - 48 * u, NIGHT, 1, 26)
        text(x + 38 * u, y + 40 * u, "Trip settings", 38, WHITE, 1, true)
        for i, row in rows do
            local top = y + (70 + i * 66) * u
            text(x + 38 * u, top, row[1], 25, WHITE, 1)
            text(x + w - 38 * u, top, row[2], 25, MINT, 1, false, 2)
        end
    end
    local function place(key, w, h, low, draw, options)
        w, h = w * u, h * u
        local x, y, a = vw - w - 24 * u, if low then vh - h - 24 * u else 24 * u, 1
        if with and hasCanvas then x, y, a = Canvas.place(key, x, y, w, h, options) end
        draw(x, y, a, w, h)
    end
    for _, m in mods do place(m[1], m[2], m[3], m[4], m[5], m[6]) end
    for i, line in if settings then {} else messages do
        place("show_message_" .. i, 320, 54, false, function(x, y, a, w, h)
            box(x, y, w, h, PLUM, a, 10)
            text(x + 18 * u, y + 14 * u, line, 23, WHITE, a, true)
        end, MESSAGE)
    end
    if time - changed < 1.2 and changed > 0 then -- gone again before the picture is taken
        text(vw / 2, vh * 0.12, if with then "With CanvasAPI" else "Without CanvasAPI", 34, WHITE, 1, true, 1)
    end
end)
