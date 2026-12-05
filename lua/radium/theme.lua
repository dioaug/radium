---@meta radium.theme

---Radium starts with the theme from `require("radium.themes.default")()`, and setting
---`radium.theme` replaces it.
---
---```lua
---radium.theme = {
---    styles = {
---        radium.theme.style("bar", { font = "Inter", backgroundcolor = "#1a1a1a" }),
---        radium.theme.style("bar modules module.tags tag", {
---            padding = { 3, 8 },
---            selected = { backgroundcolor = "#333333" },
---            hover = { bordercolor = "#333333" },
---        }),
---    },
---}
---```
---@class radium.theme
---@field styles? radium.theme.style[]

---@class radium.theme.api
local theme = {}

---A style made by `radium.theme.style()`.
---@class radium.theme.style

---What a style applies to. A side narrows the modules to that group, like
---"bar modules.left module.tags". A more specific selector wins, and the later style wins
---between equally specific ones.
---@alias radium.theme.selector
---| "bar" # Fits its content's height unless a height is set, and always spans the monitor
---| "bar modules" # The left, center and right groups of modules
---| "bar modules.left"
---| "bar modules.center"
---| "bar modules.right"
---| "bar modules module" # Every module
---| "bar modules module.tags" # The box around the tags
---| "bar modules module.tags tag" # Each tag
---| "bar modules module.custom" # Every custom module, and "bar modules module.custom#id" the one with that `config.id`
---| "bar modules module.wintitle"
---| "bar modules module.systray"
---| "bar modules module.systray icon" # The box around each tray icon. Its size, width and height set the icon (16 by 16 pixels by default)
---| "bar modules module.errors"
---| "bar modules module.time"
---| "window" # Every window. Takes `bordercolor`, `borderwidth`, `hover.bordercolor` and `selected.bordercolor`
---| string

---`"#rrggbb"` or `"#rrggbbaa"`, or the short `"#rgb"` and `"#rgba"`.
---@alias radium.color string

---One number for every side, or 2 to 4 of them like CSS: `{ 5, 10 }` is `{ 5, 10, 5, 10 }`.
---@alias radium.theme.sides number|number[]

---@class radium.theme.state
---@field textcolor? radium.color
---@field backgroundcolor? radium.color
---@field bordercolor? radium.color
---@field borderwidth? radium.theme.sides Top, right, bottom, left
---@field cornerradius? radium.theme.sides Top left, top right, bottom right, bottom left
---@field padding? radium.theme.sides Top, right, bottom, left

---@class radium.theme.properties: radium.theme.state
---@field font? string A font family, like `"Inter"`, inherited by children elements
---@field fontsize? integer Inherited by children elements
---@field fontweight? "thin"|"extralight"|"light"|"regular"|"medium"|"semibold"|"bold"|"extrabold"|"black"
---@field fontstyle? "normal"|"oblique"|"italic"
---@field gap? integer The space between children elements, like the tags in "bar modules module.tags"
---@field width? integer A fixed width in pixels.
---@field minwidth? integer
---@field maxwidth? integer
---@field height? integer A fixed height in pixels.
---@field minheight? integer
---@field maxheight? integer Content that doesn't fit is cut off
---@field size? integer The width and the height in pixels. A `width` or `height` in the same style wins over it
---@field hover? radium.theme.state A hover style
---@field selected? radium.theme.state A selected style for modules that implements it
---@field subdued? radium.theme.state A subdued style for modules that implements it

---Creates a style for the elements the selector names.
---
---```lua
---radium.theme.style("bar modules module.custom#clock", { textcolor = "#ffffff", padding = { 3, 8 } })
---```
---@param selector radium.theme.selector
---@param properties radium.theme.properties
---@return radium.theme.style
function theme.style(selector, properties) end

return theme
