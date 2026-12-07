---@meta radium

---@class radium
---@field bar radium.bar
---@field keybinds radium.keybinds|radium.keybinds.api
---@field layouts radium.layouts|radium.layouts.api
---@field modes radium.modes
---@field preferences radium.preferences
---@field scratchpads radium.scratchpads|radium.scratchpads.api
---@field theme radium.theme|radium.theme.api
---@field windows radium.windows
local radium = {}

---@class radium.preferences
---@field compositor? radium.preferences.compositor
---@field defaultlayout? radium.layoutid The layout of the tags that don't set one, `"spiral"` if this isn't specified
---@field modkey? radium.modkey The modifier that `"mod"` stands for in keybinds, `"mod4"` (Super) if this isn't specified
---@field windows? radium.preferences.windows

---@class radium.preferences.compositor
---@field enabled? boolean Composites the windows, which draws the "window" style's `cornerradius`, `opacity`, `shadow` and outline and makes transparent windows see through, `true` if this isn't specified
---@field backend? radium.compositorbackend How the compositor gets OpenGL, `"glx"` if this isn't specified

---@alias radium.compositorbackend
---| "glx" # Through the X server's GLX, works on most drivers including NVIDIA's
---| "egl" # Through EGL, which opens the GPU driver itself, for when GLX is missing or broken. Mesa drivers only

---@class radium.preferences.windows
---@field resizestep? integer The pixels `radium.windows.selected.resize()` moves by, 50 if this isn't specified

---@alias radium.keybinds (radium.keybind|radium.key[])[]

---@alias radium.modifier
---| "mod" # The modifier set by `radium.preferences.modkey`
---| radium.modkey

---@alias radium.modkey "shift"|"control"|"mod1"|"mod2"|"mod3"|"mod4"|"mod5"

---Setting `radium.keybinds` replaces the list of keybinds set before, and keeps the ones
---added with `radium.keybinds.bind()`. A keybind runs its function when its key is pressed
---together with exactly its modifiers.
---Keys are keysym names in lowercase, like `"d"`, `"return"`, `"f1"` or `"xf86audiomute"`.
---The common ones are suggested, and any other keysym name works too.
---An invalid keybind isn't created, and radium uses its default keybinds while it has none.
---
---```lua
---radium.keybinds = {
---    { { "mod4" }, "return", function() utils.sh("alacritty") end, desc = "Opens a terminal" },
---    { {}, "print", function() utils.sh("flameshot gui") end },
---}
---```
---@class radium.keybind
---@field [1] radium.modifier[] The modifiers held with the key
---@field [2] radium.key The key's name
---@field [3] fun() Runs when the keybind is pressed
---@field desc? string Describes what the keybind does

---Runs when Radium starts, in the order they were given. If an error
---occurs the others still runs.
---
---```lua
---radium.on_startup(function()
---    utils.sh("picom")
---    utils.sh("nm-applet")
---end)
---```
---@param ... fun()
function radium.on_startup(...) end

---Loads font files so they can be used by name, without the need
---to have them installed. Relative paths start at the config file's folder, and a path
---ending in / loads every font in that folder and its subfolders.
---
---```lua
---radium.load_fonts("fonts/Inter-Regular.ttf", "fonts/Inter-Bold.ttf")
---radium.load_fonts("fonts/")
---```
---@param ... string
function radium.load_fonts(...) end

---Quits radium. Does nothing while the config is loading.
function radium.quit() end

---Reloads the configuration file. Functions given to `on_startup` don't run again.
---If the config can't be loaded, the current one keeps running and the error is shown.
function radium.reload() end

return radium
