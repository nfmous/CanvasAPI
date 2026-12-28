-- CanvasAPI demo: a panel that stays and changes size, short messages in two corners, and now and then
-- a ready-made message, which CanvasAPI draws and keeps in the history of its menu.
-- F11 opens the CanvasAPI menu: "Persistent on top" says which of the two keeps the edge.
local Canvas = require("canvasapi")
local PANEL, LOW_PANEL = { label = "Demo panel" }, { label = "Demo panel, low" }
local MESSAGE = { toast = true, label = "Demo messages" }
local W, LINE = 260, 22
local time, count, ready, messages = 0, 0, 0, {}

vise.on_tick(function(dt)
    time += dt
    if time > count * 1.5 then -- a new message, in one corner and then the other
        count += 1
        local low = count % 2 == 0
        table.insert(messages, { key = "demo_message_" .. count, text = "Message " .. count, till = time + 5, low = low })
    end
    if Canvas.toast and time > ready * 12 + 3 then
        ready += 1
        Canvas.toast("CanvasAPI demo", "Ready-made number " .. ready, "One call with a title and a text. F11, Message history lists them all.")
    end
    if messages[1] and time > messages[1].till then table.remove(messages, 1) end
end)

vise.ui.on_hud(function()
    local vw, vh = vise.ui.viewport_size()
    local left = vw - W - 24

    -- Persistent: one place each, asked for on every frame.
    local rows = 2 + math.floor(time / 4) % 3
    local h = 20 + rows * LINE
    local x, y, a = Canvas.place("demo_panel", left, 24, W, h, PANEL)
    vise.ui.draw_rect(x, y, W, h, 0.08, 0.1, 0.16, 0.85 * a, 10)
    for i = 1, rows do
        vise.ui.draw_text(x + 14, y + 10 + (i - 1) * LINE, "Demo panel, row " .. i, 1, 1, 1, a)
    end
    x, y, a = Canvas.place("demo_panel_low", left, vh - 24 - 42, W, 42, LOW_PANEL)
    vise.ui.draw_rect(x, y, W, 42, 0.08, 0.1, 0.16, 0.85 * a, 10)
    vise.ui.draw_text(x + 14, y + 12, "Demo panel, low", 1, 1, 1, a)

    -- Messages: all of a corner want the same place, and are stacked.
    for _, m in messages do
        x, y, a = Canvas.place(m.key, left, if m.low then vh - 24 - 36 else 24, W, 36, MESSAGE)
        vise.ui.draw_rect(x, y, W, 36, 0.35, 0.2, 0.6, 0.9 * a, 8)
        vise.ui.draw_text(x + 12, y + 9, m.text, 1, 1, 1, a)
    end
end)
