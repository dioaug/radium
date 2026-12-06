---@meta radium.bar

---The bar on each monitor. Setting `radium.bar` sets its modules up, and the groups
---left out stay empty.
---
---```lua
---radium.bar = {
---    modules = {
---        left = { radium.bar.modules.tags({{ { id = "tag1", title = "1" } }}) },
---        center = {},
---        right = {},
---    },
---}
---```
---@class radium.bar
---@field modules radium.bar.modules
local bar = {}

---switches to a tag with that id, and does nothing if the tag doesn't exists.
---
---```lua
---radium.bar.switchtag("tag1")
---```
---@param id string
function bar.switchtag(id) end

---Shows the tag with that id next to the tags already shown, or hides it if it's shown.
---The last shown tag can't be hidden. Does nothing if the tag doesn't exist.
---
---```lua
---{ { "mod4", "control" }, "1", function() radium.bar.toggletag("1") end }
---```
---@param id string
function bar.toggletag(id) end

---Hides the bar on the selected monitor, or shows it if it's hidden.
---
---```lua
---{ { "mod4" }, "b", function() radium.bar.toggle() end }
---```
function bar.toggle() end

---@class radium.bar.modules
---@field left? radium.bar.module[]
---@field center? radium.bar.module[]
---@field right? radium.bar.module[]
local modules = {}

---A module made by a `radium.bar.modules` function.
---@class radium.bar.module

---@class radium.bar.tag
---@field id string Unique id used to switch to the tag
---@field title? string The display name, the tag will use the id if this isn't specified
---@field layout? radium.layoutid The tag's layout, the tag will use `radium.preferences.defaultlayout` if this isn't specified
---@field mode? radium.modeid The mode the tag starts in

---@class radium.bar.tagsconfig
---@field hidevacant? boolean Hides the tags without windows, except the viewed ones
---@field style? radium.theme.properties Styles the box around the tags, over the theme

---@class radium.bar.tagsargs
---@field [1] radium.bar.tag[]
---@field config? radium.bar.tagsconfig

---Creates radium's tags, in order. They replace the default tags 1 to 9.
---A tag with a missing or invalid id or title isn't created.
---Tags can only be created by the config, up to 31 of them.
---The bar draws only one tags module, so a second one is skipped with an error.
---
---```lua
---radium.bar.modules.tags({{
---    { id = "web", title = "Web" },
---    { id = "tag2" },
---}, config = {}})
---```
---@param args radium.bar.tagsargs
---@return radium.bar.module
function modules.tags(args) end

---@class radium.bar.wintitleconfig
---@field style? radium.theme.properties Styles the module, over the theme

---@class radium.bar.wintitleargs
---@field config? radium.bar.wintitleconfig

---Shows the title of each monitor's selected window, and hides itself when the
---monitor has no selected window or the title is empty.
---
---```lua
---radium.bar.modules.wintitle()
---```
---@param args? radium.bar.wintitleargs
---@return radium.bar.module
function modules.wintitle(args) end

---@class radium.bar.customconfig
---@field updateinterval? number Seconds between the module's updates
---@field onclick? fun() Runs when the module is left-clicked
---@field onclickmiddle? fun() Runs when the module is middle-clicked
---@field onclickright? fun() Runs when the module is right-clicked
---@field onscrollup? fun() Runs when the mouse wheel scrolls up over the module
---@field onscrolldown? fun() Runs when the mouse wheel scrolls down over the module
---@field refreshonevent? boolean Reruns the content function after a click or scroll function runs (default true)
---@field id? string Names the module for the theme, like `"bar modules module.custom#clock"`
---@field style? radium.theme.properties Styles the module, over the theme

---@class radium.bar.customargs
---@field [1] radium.widget|fun(): any The content: a string (rich text, see `radium.widgets`), a widget from `radium.widgets`, or a function that returns one
---@field config? radium.bar.customconfig

---Shows a text or widgets, and can run a function when it's clicked or scrolled. The module is
---hidden while the text is empty, or when the function returns something that isn't a string or a
---widget. After a click or scroll function runs, the content function runs again, so the content
---updates right away, unless `refreshonevent` is false.
---
---```lua
---radium.bar.modules.custom({ function() return os.date("%H:%M:%S") end, config = {
---    updateinterval = 1,
---    onclick = function() print("clicked") end,
---    onscrollup = function() print("scrolled up") end,
---} })
---
---local widgets = require("radium.widgets")
---radium.bar.modules.custom({
---    widgets.div({
---        widgets.text("cpu"),
---        widgets.div({ style = { backgroundcolor = "#ff0000", size = 4 } }),
---        style = { gap = 4 },
---    }),
---})
---```
---@param args radium.bar.customargs
---@return radium.bar.module
function modules.custom(args) end

---@class radium.bar.systrayconfig
---@field style? radium.theme.properties Styles the module, over the theme

---@class radium.bar.systrayargs
---@field config? radium.bar.systrayconfig

---Shows the system tray's icons on the first monitor, and hides itself while the tray
---has no icons.
---@param args? radium.bar.systrayargs
---@return radium.bar.module
function modules.systray(args) end

---Runs the content function of the custom modules with that `config.id` again and redraws
---them, or of every custom module if no id is specified. 
---
---```lua
---{ {}, "xf86audioraisevolume", function()
---    os.execute("wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%+")
---    radium.bar.modules.refresh("volume")
---end }
---```
---@param id? string
function modules.refresh(id) end

return bar
