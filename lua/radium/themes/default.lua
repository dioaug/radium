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
    },
}

---@class radium.themes.default.options
---@field colorscheme? "dark"|"light" Defaults to "dark"
---@field font? string
---@field fontsize? integer
---@field cornerradius? radium.theme.sides
---@field borderwidth? radium.theme.sides
---@field padding? radium.theme.sides Inside each module and tag
---@field gap? integer Between modules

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
    local cornerradius = o.cornerradius or 6
    local borderwidth = o.borderwidth or 2
    local padding = o.padding or { 4, 8 }
    local gap = o.gap or 4

    local hover = { bordercolor = c.border, borderwidth = borderwidth, textcolor = c.text }
    local pill = {
        textcolor = c.text,
        padding = padding,
        backgroundcolor = c.module,
        cornerradius = cornerradius,
        hover = hover,
    }

    return {
        styles = {
            style("bar", {
                backgroundcolor = c.bar,
                font = o.font,
                fontsize = o.fontsize,
                padding = 2,
            }),
            style("bar modules", { backgroundcolor = c.group, cornerradius = cornerradius, gap = gap }),
            style("bar modules module", pill),
            style("bar modules module.tags", { 
                backgroundcolor = c.group, 
                cornerradius = cornerradius, 
                gap = 2, 
                padding = 0,

                hover = {
                    bordercolor = "#00000000"
                }
            }),
            style("bar modules module.tags tag", {
                padding = padding,
                cornerradius = cornerradius,
                textcolor = c.text,

                subdued = { textcolor = c.subduedtext },
                selected = { backgroundcolor = c.accent, textcolor = c.text },
                hover = hover,
            }),
            style("bar modules module.errors", {
                padding = padding,
                backgroundcolor = c.errorbackground,
                cornerradius = cornerradius,
                textcolor = c.error,
                
                selected = { backgroundcolor = c.error, textcolor = c.errorselectedtext },
                hover = { backgroundcolor = c.error, textcolor = c.errorselectedtext },
            }),
            style("bar modules module.systray", { padding = { 0, 4 }, gap = gap }),
        },
    }
end
