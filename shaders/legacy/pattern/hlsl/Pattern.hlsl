// Pattern Effects
// Every effect works on the offset of a coordinate from the origin (the object's center), so the
// visual output emanates outward from that origin. The integer parameter scales the detail
// (iterations, divisions or frequency). All effects return colors in the [0, 1) range.

// Helpers

#define PATTERN_EPSILON 0.0001

float3 ptn_palette(float t, float3 phase){ return 0.5 + 0.5 * cos(TWO_PI * (t + phase)); } // cosine color palette

float2 ptn_rotate(float2 v, float angle){ return float2(v.x * cos(angle) - v.y * sin(angle), v.x * sin(angle) + v.y * cos(angle)); }

float ptn_angle(float2 v){ return atan2(v.y, v.x + PATTERN_EPSILON); } // angle around the origin

float ptn_hash(float2 cell){ return frac(sin(dot(cell, float2(127.1, 311.7))) * 43758.5453); } // per-cell random value

float ptn_line(float x, float width){ return 1.0 - smoothstep(0.0, width, abs(frac(x + 0.5) - 0.5) * 2.0); } // thin line at each integer of x

float3 ptn_finish(float3 color){ return clamp(color, 0.0, 0.998); }

// Looping Patterns

float3 loop_pattern1(float3 coords, float3 origin, uint iters){ // Kaleidoscope: repeated mirror folds and turns around the origin
	float3 rel = coords - origin;
	float2 fold = rel.xy;
	for(uint i = 0; i < iters; i++){
		fold = abs(fold) - 0.3;
		fold = ptn_rotate(fold, 0.55 + float(i) * 0.12) * 1.15;
	}
	float dist = length(fold);
	float facets = 0.5 + 0.5 * cos(dist * 9.0);
	return ptn_finish(ptn_palette(dist * 0.35 + rel.z * 0.2, float3(0.0, 0.15, 0.35)) * (0.3 + 0.7 * facets));
}

float3 loop_pattern2(float3 coords, float3 origin, uint iters){ // Julia set: escape-time fractal centered on the origin
	float3 rel = coords - origin;
	float2 z = rel.xy * 1.6;
	float2 c = float2(-0.78 + clamp(rel.z, -1.0, 1.0) * 0.05, 0.14);
	uint steps = iters * 4;
	float escape = 0.0;
	float trap = 10.0;
	for(uint i = 0; i < steps; i++){
		z = float2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
		trap = min(trap, length(z));
		if(dot(z, z) > 16.0) break;
		escape += 1.0;
	}
	float inside = step(float(steps) - 0.5, escape);
	float3 outer = ptn_palette(escape / float(steps) * 1.5, float3(0.0, 0.1, 0.2)) * sqrt(escape / float(steps));
	float3 inner = ptn_palette(trap * 1.2, float3(0.5, 0.6, 0.9)) * 0.9;
	return ptn_finish(lerp(outer, inner, inside));
}

float3 loop_pattern3(float3 coords, float3 origin, uint iters){ // Kali set: inversion folds that scatter into star-like filaments
	float3 walk = (coords - origin) * 0.9;
	float3 accum = float3(0.0, 0.0, 0.0);
	uint steps = iters + 3;
	for(uint i = 0; i < steps; i++){
		walk = abs(walk) / max(dot(walk, walk), 0.01) - float3(0.62, 0.55, 0.48);
		accum += abs(walk) * 0.18;
	}
	accum /= float(steps);
	float3 color = 1.0 - exp(-accum * 6.0); // tone map into range
	return ptn_finish(color * color);
}

// Hatched Patterns

float3 hatch_pattern1(float3 coords, float3 origin, uint xDiv, uint yDiv){ // Engraving: diagonal crosshatch that gets denser away from the origin
	float3 rel = coords - origin;
	float2 diag = ptn_rotate(rel.xy, PI * 0.25);
	float dist = length(rel.xy);
	float strokes = ptn_line(diag.x * float(xDiv) * 2.5, 0.3);
	float crossStrokes = ptn_line(diag.y * float(yDiv) * 2.5, 0.3) * smoothstep(0.25, 0.45, dist);
	float fineStrokes = ptn_line(rel.y * float(xDiv + yDiv) * 1.25, 0.25) * smoothstep(0.6, 0.9, dist);
	float ink = max(max(strokes, crossStrokes), fineStrokes);
	return ptn_finish(lerp(float3(0.96, 0.9, 0.76), float3(0.12, 0.16, 0.38), ink));
}

float3 hatch_pattern2(float3 coords, float3 origin, uint xDiv, uint yDiv){ // Web: polar grid of spokes and rings around the origin
	float3 rel = coords - origin;
	float dist = length(rel.xy);
	float angle = ptn_angle(rel.xy) / TWO_PI;
	float spokes = ptn_line(angle * float(xDiv * 2 + 2), 0.08 / max(dist * 4.0, 0.25));
	float rings = ptn_line(dist * float(yDiv) * 2.5, 0.12);
	float3 shade = ptn_palette(dist * 0.6 + angle, float3(0.0, 0.33, 0.67)) * 0.3;
	return ptn_finish(shade + float3(0.95, 0.85, 0.5) * max(spokes, rings));
}

float3 hatch_pattern3(float3 coords, float3 origin, uint xDiv, uint yDiv){ // Truchet: randomly turned arc tiles forming a maze
	float3 rel = coords - origin;
	float2 grid = rel.xy * float2(float(xDiv), float(yDiv)) * 1.5;
	float2 cell = floor(grid);
	float2 local = frac(grid);
	if(ptn_hash(cell) > 0.5) local.x = 1.0 - local.x;
	float arc = min(abs(length(local) - 0.5), abs(length(local - 1.0) - 0.5));
	float path = 1.0 - smoothstep(0.06, 0.12, arc);
	float3 tint = ptn_palette(length(rel.xy) * 0.8 + ptn_hash(cell + 7.0) * 0.25, float3(0.3, 0.5, 0.7));
	return ptn_finish(lerp(tint * 0.25, tint, path));
}

// Timed Patterns

float3 timed_pattern1(float3 coords, float3 origin, uint p, double t){ // Ripples: rings travelling outward from the origin
	float3 rel = coords - origin;
	float dist = length(rel.xy);
	float phase = dist * float(p) * 7.0 - float(t) * 3.0;
	float3 waves = 0.5 + 0.5 * cos(phase * float3(1.0, 1.04, 1.08) + float3(0.0, 0.6, 1.2)); // slight per-channel spread
	return ptn_finish(waves * (0.35 + 0.65 / (1.0 + dist * 1.5)));
}

float3 timed_pattern2(float3 coords, float3 origin, uint p, double t){ // Pinwheel: spiral arms rotating around the origin
	float3 rel = coords - origin;
	float dist = length(rel.xy) + PATTERN_EPSILON;
	float angle = ptn_angle(rel.xy);
	float arms = 0.5 + 0.5 * cos(angle * float(p) + log(dist) * 4.0 - float(t) * 1.5);
	float3 hue = ptn_palette(angle / TWO_PI + float(t) * 0.05, float3(0.0, 0.33, 0.67));
	return ptn_finish(hue * smoothstep(0.15, 0.85, arms));
}

float3 timed_pattern3(float3 coords, float3 origin, uint p, double t){ // Plasma: layered sine waves flowing around the origin
	float3 rel = (coords - origin) * (float(p) * 2.5);
	float time = float(t);
	float flow = sin(rel.x + time) + sin(rel.y * 0.8 - time * 1.3)
		+ sin((rel.x + rel.y) * 0.6 + time * 0.7) + sin(length(rel.xy) * 1.4 - time * 1.1 + rel.z * 0.5);
	return ptn_finish(0.5 + 0.5 * cos(flow * PI * 0.5 + float3(0.0, 2.1, 4.2)));
}
