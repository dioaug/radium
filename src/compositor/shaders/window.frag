#version 120
uniform sampler2D tex;
uniform vec2 size;
uniform vec4 radius;
uniform float border;
uniform float opacity;
uniform bool opaque;
uniform bool flip;
varying vec2 pos;

#include "roundrect.glsl"

vec4 texel(vec2 p) {
	vec2 uv = p / size;
	vec4 c = texture2D(tex, flip ? vec2(uv.x, 1.0 - uv.y) : uv);
	return opaque ? vec4(c.rgb, 1.0) : c;
}

void main() {
	vec2 hs = size * 0.5, p = pos - hs;
	vec4 c = texel(pos);
	if (border > 0.0)
		c = mix(c, texel(vec2(border * 0.5, hs.y)),
			clamp(roundrect(p, hs - border, max(radius - border, 0.0)) + 0.5, 0.0, 1.0));
	gl_FragColor = c * (clamp(0.5 - roundrect(p, hs, radius), 0.0, 1.0) * opacity);
}
