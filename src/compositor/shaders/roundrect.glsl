float roundrect(vec2 p, vec2 hs, vec4 r) {
	float c = p.x < 0.0 ? (p.y < 0.0 ? r.x : r.w) : (p.y < 0.0 ? r.y : r.z);
	vec2 q = abs(p) - hs + c;
	return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - c;
}
