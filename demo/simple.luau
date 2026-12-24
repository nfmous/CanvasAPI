-- CanvasAPI without any extra file: works with and without CanvasAPI installed.
local hasCanvas, Canvas = pcall(require, "canvasapi") -- 1
vise.ui.on_hud(function()
    local x, y = vise.ui.viewport_size() - 324, 24
    if hasCanvas then x, y = Canvas.place("simple_script", x, y, 300, 50) end -- 2
    vise.ui.draw_rect(x, y, 300, 50, 0.1, 0.2, 0.3, 0.85, 10)
    vise.ui.draw_text(x + 14, y + 14, "Simple script", 1, 1, 1, 1)
end)
