#version 120
uniform vec2 size;
uniform vec4 radius;
uniform vec4 box;
uniform vec4 boxradius;
uniform float sigma;
uniform vec4 color;
varying vec2 pos;

#include "roundrect.glsl"

vec2 erf2(vec2 x) {
	vec2 s = sign(x), a = abs(x);
	x = 1.0 + (0.278393 + (0.230389 + 0.000972 * a + 0.078108 * a * a) * a) * a;
	x *= x;
	return s - s / (x * x);
}

float row(float x, float y, vec2 hs, vec4 r) {
	float rl = y < 0.0 ? r.x : r.w, rr = y < 0.0 ? r.y : r.z;
	float dl = min(hs.y - rl - abs(y), 0.0), dr = min(hs.y - rr - abs(y), 0.0);
	float left = hs.x - rl + sqrt(max(0.0, rl * rl - dl * dl));
	float right = hs.x - rr + sqrt(max(0.0, rr * rr - dr * dr));
	vec2 e = erf2(vec2(x + left, x - right) * (0.70710678 / sigma));
	return 0.5 * (e.x - e.y);
}

float blurred(vec2 p, vec2 hs, vec4 r) {
	float lo = clamp(-3.0 * sigma, p.y - hs.y, p.y + hs.y);
	float hi = clamp(3.0 * sigma, p.y - hs.y, p.y + hs.y);
	float dy = (hi - lo) * 0.25, y = lo + dy * 0.5, v = 0.0;
	for (int i = 0; i < 4; i++) {
		v += row(p.x, p.y - y, hs, r) * exp(-0.5 * y * y / (sigma * sigma));
		y += dy;
	}
	return v * dy / (2.50662827 * sigma);
}

void main() {
	float inside = clamp(0.5 - roundrect(pos - size * 0.5, size * 0.5, radius), 0.0, 1.0);
	if (inside >= 1.0)
		discard;
	vec2 hs = box.zw * 0.5, p = pos - box.xy - hs;
	float m = sigma < 0.1 ? clamp(0.5 - roundrect(p, hs, boxradius), 0.0, 1.0) : blurred(p, hs, boxradius);
	gl_FragColor = color * (m * (1.0 - inside));
}
