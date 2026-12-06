---Widgets build the content of custom modules. A widget is a plain table, so
---`{ type = "text", text = "hi" }` works too. A string anywhere a widget goes is transformed
---into a text widget, and an empty table `{}` is nothing: a div skips it, and a module with only `{}` is hidden.
---
---```lua
---local widgets = require("radium.widgets")
---
---radium.bar.modules.custom({
---    widgets.div({
---        widgets.text("Text 1"),
---        widgets.text({ "Text 2", style = { textcolor = "#ff4070" } }),
---        widgets.div({ style = { backgroundcolor = "#0000ff", size = 4 } }),
---        style = { gap = 4 },
---    }),
---})
---```
---
---Texts are rich text: `<b>`, `<i>`, `<color=#ff0000>`, `<size=12>` and `<font=monospace>`
---change the text up to their closing tag, like `"<color=#ff0000>Lorem</color> Ipsum"`.
---Tags nest, and anything that isn't one of these tags stays as written. `<<` is a literal `<`,
---and `utils.richtext.escape()` makes text from elsewhere show as written.
---@class radium.widgets
local widgets = {}

---@alias radium.widget radium.widget.text|radium.widget.div|radium.widget.svg|string

---@class radium.widget.text
---@field type "text"
---@field text string Rich text, see `radium.widgets`
---@field style? radium.theme.properties Takes everything but `opacity` and `shadow`

---@class radium.widget.div
---@field type "div"
---@field children? radium.widget[] Laid out in a row and centered vertically
---@field style? radium.theme.properties Takes everything but `opacity` and `shadow`

---@class radium.widget.svg
---@field type "svg"
---@field source string A file path or the SVG itself, starting with `<`. Relative paths like `"icons/volume.svg"` start from the config's folder, and `~/` is the home directory
---@field style? radium.theme.properties Takes everything but `opacity` and `shadow`

---@class radium.widgets.textargs
---@field [1] string
---@field style? radium.theme.properties

---A text, from a string or `{ "text", style = { ... } }`.
---@param args string|number|radium.widgets.textargs
---@return radium.widget.text
function widgets.text(args)
    if type(args) ~= "table" then
        return { type = "text", text = tostring(args) }
    end
    return { type = "text", text = args[1] ~= nil and tostring(args[1]) or "", style = args.style }
end

---@class radium.widgets.divargs
---@field [integer] radium.widget
---@field style? radium.theme.properties

---A box around the widgets in the list, laid out in a row.
---@param args? radium.widgets.divargs
---@return radium.widget.div
function widgets.div(args)
    args = args or {}
    local children = {}
    for i, child in ipairs(args) do
        children[i] = child
    end
    return { type = "div", children = children, style = args.style }
end

---@class radium.widgets.svgargs
---@field [1] string
---@field style? radium.theme.properties

---An SVG image, from a file path or the SVG markup, as a string or `{ source, style = { ... } }`.
---`textcolor` paints whatever the SVG fills or strokes with `currentColor`. Without a `width` or
---`height` the image has its own size (or the font size, for SVGs with only a viewBox); with one
---of them the other follows the image's aspect ratio.
---
---```lua
---widgets.svg({ "icons/volume.svg", style = { size = 14, textcolor = "#ffffff" } })
---```
---@param args string|radium.widgets.svgargs
---@return radium.widget.svg
function widgets.svg(args)
    if type(args) ~= "table" then
        return { type = "svg", source = tostring(args) }
    end
    return { type = "svg", source = args[1], style = args.style }
end

return widgets
