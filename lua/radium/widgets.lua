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
---@class radium.widgets
local widgets = {}

---@alias radium.widget radium.widget.text|radium.widget.div|string

---@class radium.widget.text
---@field type "text"
---@field text string
---@field style? radium.theme.properties Takes everything but `opacity` and `shadow`

---@class radium.widget.div
---@field type "div"
---@field children? radium.widget[] Laid out in a row and centered vertically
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

return widgets
