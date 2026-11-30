---@meta radium.layouts

---@alias radium.layoutid "spiral"|"monocle"|"floating"|"carousel"|string

---@alias radium.layouts radium.layout[]

---Setting `radium.layouts` creates layouts, which can be used by their id like the built-in
---`"spiral"`, `"monocle"`, `"floating"` and `"carousel"`.
---
---```lua
---radium.layouts = {
---    { id = "columns", name = "Columns", symbol = "[|]", function(n, width, height)
---        local geometries = {}
---        for i = 1, n do
---            geometries[i] = { x = (i - 1) * width / n, y = 0, width = width / n, height = height }
---        end
---        return geometries
---    end },
---}
---```
---@class radium.layout
---@field id string Unique id used to set the layout
---@field name? string The display name, the layout will use the id if this isn't specified
---@field symbol? string A short symbol, the layout will use the name if this isn't specified
---@field [1] fun(n: integer, width: integer, height: integer): radium.layout.geometry[] Gets how many tiled windows there are and the size of the area they go in, and returns a geometry for each window

---Where a window goes, relative to the top-left corner of the area. Radium adds the gaps and borders.
---@class radium.layout.geometry
---@field x number
---@field y number
---@field width number
---@field height number

---@class radium.layouts.api
local layouts = {}

---Sets the layout of the viewed tag. Does nothing if no layout has that id.
---
---```lua
---radium.layouts.set("monocle")
---```
---@param id radium.layoutid
function layouts.set(id) end

return layouts
