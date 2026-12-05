local style = require("radium.theme").style

local colorschemes = {
    dark = {
        accent = "#333333",
        bar = "#191919",
        group = "#19191966",
        module = "#191919a3",
        border = "#333333",
        text = "#ffffff",
        subduedtext = "#5e5e5e",
        error = "#ff4070",
        errorbackground = "#4b212c75",
        errorselectedtext = "#00000066",
        window = {
            border = "#333333",
            hover = "#444444",
            selected = "#90ff40",
            shadow = "#00000080",
        },
    },
    light = {
        accent = "#cccccc",
        bar = "#f2f2f2",
        group = "#f2f2f266",
        module = "#f2f2f2a3",
        border = "#cccccc",
        text = "#1a1a1a",
        subduedtext = "#999999",
        error = "#d0234e",
        errorbackground = "#d0234e26",
        errorselectedtext = "#ffffffcc",
        window = {
            border = "#aaaaaa",
            hover = "#cccccc",
            selected = "#5fc41a",
            shadow = "#00000040",
        },
    },
}

---@class radium.themes.default.window
---@field borderwidth? integer Defaults to 2
---@field bordercolornormal? radium.color
---@field bordercolorhover? radium.color
---@field bordercolorselected? radium.color
---@field cornerradius? radium.theme.sides
---@field opacity? number From 0 to 1, defaults to 1
---@field shadow? radium.theme.shadow|false

---@class radium.themes.default.options
---@field colorscheme? "dark"|"light" Defaults to "dark"
---@field font? string
---@field fontsize? integer
---@field iconssize? integer Defaults to 16
---@field barheight? integer Defaults to 26
---@field modulesheight? integer The height of each group, module and tag. Defaults to 22
---@field modulesgap? integer The space between modules. Defaults to 4
---@field modulespaddingx? integer The space at the left and right inside each module. Defaults to 8
---@field moduleschildrengap? integer The space between the items inside a module, like tags and tray icons. Defaults to 2
---@field cornerradius? radium.theme.sides
---@field borderwidth? radium.theme.sides
---@field window? radium.themes.default.window The windows' borders, corners, opacity, shadow and outline

---```lua
---radium.theme = require("radium.themes.default")({ colorscheme = "light", font = "Inter" })
---```
---@param options? radium.themes.default.options
---@return radium.theme
return function(options)
    local o = options or {}
    local c = colorschemes[o.colorscheme or "dark"]
    if not c then
        error("radium.themes.default: unknown colorscheme \"" .. tostring(o.colorscheme) .. "\", expected \"dark\" or \"light\"", 2)
    end
    local is = o.iconssize or 16
    local bh = o.barheight or 24
    local mh = o.modulesheight or 20
    local gap = o.modulesgap or 4
    local childgap = o.moduleschildrengap or 2
    local modulespadding = { 0, o.modulespaddingx or 8 }
    local cornerradius = o.cornerradius or 6
    local borderwidth = o.borderwidth or 2
    local window = o.window or {}

    local boxwithborder = {
        bordercolor = c.border,
        borderwidth = borderwidth,
        textcolor = c.text
    }
    local box = {
        textcolor = c.text,
        padding = modulespadding,
        backgroundcolor = c.module,
        cornerradius = cornerradius,
        height = mh,

        hover = boxwithborder,
    }

    return {
        styles = {
            style("bar", {
                backgroundcolor = c.bar,
                font = o.font,
                fontsize = o.fontsize,
                padding = { 0, 2 },
                height = bh,
            }),
            style("bar modules", {
                backgroundcolor = c.group,
                cornerradius = cornerradius,
                gap = gap,
                padding = { 0, 2 },
                height = mh,
            }),
            style("bar modules module", box),
            style("bar modules module.tags", {
                gap = childgap,
                padding = 0,

                hover = {
                    bordercolor = "#00000000"
                },
            }),
            style("bar modules module.tags tag", {
                padding = modulespadding,
                cornerradius = cornerradius,
                textcolor = c.text,
                height = mh,

                subdued = { textcolor = c.subduedtext },
                selected = { backgroundcolor = c.accent, textcolor = c.text },
                hover = boxwithborder,
            }),
            style("bar modules module.wintitle", {
                maxwidth = 410,
            }),
            style("bar modules module.errors", {
                padding = modulespadding,
                backgroundcolor = c.errorbackground,
                cornerradius = cornerradius,
                textcolor = c.error,

                selected = { backgroundcolor = c.error, bordercolor = "#00000000", textcolor = c.errorselectedtext },
                hover = { backgroundcolor = c.error, bordercolor = "#00000000", textcolor = c.errorselectedtext },
            }),
            style("bar modules module.systray", {
                padding = { 0, 2 },
                gap = 0,

                bordercolor = boxwithborder.bordercolor,
                borderwidth = boxwithborder.borderwidth,
                textcolor = boxwithborder.textcolor,
            }),
            style("bar modules module.systray icon", { size = is, padding = { 2, 4 }, }),

            style("window", {
                bordercolor = window.bordercolornormal or c.window.border,
                borderwidth = window.borderwidth or 2,
                cornerradius = window.cornerradius or 10,
                opacity = window.opacity,
                shadow = window.shadow == nil and { y = 4, blur = 10, color = c.window.shadow } or window.shadow,
                outlinewidth = 1,
                outlinecolor = "#0000007b",

                selected = {
                    bordercolor = window.bordercolorselected or c.window.selected,
                },
                hover = {
                    bordercolor = window.bordercolorhover or c.window.hover,
                },
            }),
        },
    }
end
