// Field Effects
// Every effect is centered on the control point(s) it receives: color is strongest where the
// surface sits in close proximity to a point and falls off with distance (dark regions are discarded).
// All effects return colors in the [0, 1) range so the final wrap in Field_Frag leaves them intact.

// Helpers

#define FIELD_EPSILON 0.0001
#define FIELD_REACH 0.45 // distance at which an effect's glow halves

vec3 fld_palette(float t, vec3 phase){ return 0.5 + 0.5 * cos(TWO_PI * (t + phase)); } // cosine color palette

float fld_glow(float dist, float reach){ return 1.0 / (1.0 + (dist * dist) / (reach * reach)); } // smooth proximity falloff

float fld_band(float x){ return abs(fract(x) - 0.5) * 2.0; } // triangle wave in [0, 1]

float fld_angle(vec3 rel){ return atan(rel.y, rel.x + FIELD_EPSILON); } // angle around a point in the xy plane

vec3 fld_finish(vec3 color){ return clamp(color, 0.0, 0.998); }

// Distance Fields

vec3 dist_field1(vec3 ctrlPoint, vec3 coords){ // Euclidean: glowing concentric color rings
	float dist = length(coords - ctrlPoint);
	float rings = 0.5 + 0.5 * cos(dist * 48.0);
	vec3 hue = fld_palette(dist * 1.75, vec3(0.0, 0.33, 0.67));
	return fld_finish(hue * (0.3 + 0.7 * rings) * fld_glow(dist, FIELD_REACH));
}

vec3 dist_field2(vec3 ctrlPoint, vec3 coords){ // Manhattan & Chebyshev: nested diamonds over square tiles
	vec3 rel = abs(coords - ctrlPoint);
	float manhattan = rel.x + rel.y + rel.z;
	float chebyshev = max(max(rel.x, rel.y), rel.z);
	float diamond = smoothstep(0.7, 1.0, fld_band(manhattan * 7.0));
	float square = fld_band(chebyshev * 3.5);
	vec3 color = mix(vec3(0.05, 0.35, 0.85) * square, vec3(1.0, 0.55, 0.1), diamond);
	return fld_finish(color * fld_glow(manhattan * 0.75, FIELD_REACH));
}

vec3 dist_field3(vec3 ctrlPoint, vec3 coords){ // Inverse petal metric: rings that tighten toward a flower-shaped core
	vec3 rel = coords - ctrlPoint;
	float petal = length(rel) * (1.0 + 0.4 * cos(fld_angle(rel) * 6.0)) + FIELD_EPSILON;
	float ripples = 0.5 + 0.5 * cos(0.9 / petal);
	vec3 hue = fld_palette(petal * 2.5, vec3(0.8, 0.9, 0.3));
	return fld_finish(hue * ripples * fld_glow(petal, FIELD_REACH * 1.2));
}

// Cross Fields

vec3 cross_field1(vec3 ctrlPoint, vec3 coords){ // Color wheel: hue spokes swept around the point
	vec3 rel = coords - ctrlPoint;
	vec3 tangent = cross(vec3(0.0, 0.0, 1.0), rel); // swirl direction around the point
	float angle = fld_angle(rel) / TWO_PI;
	float spokes = smoothstep(0.2, 0.9, abs(cos(angle * TWO_PI * 6.0)));
	vec3 hue = fld_palette(angle, vec3(0.0, 0.33, 0.67));
	return fld_finish(hue * (0.35 + 0.65 * spokes) * fld_glow(length(tangent), FIELD_REACH));
}

vec3 cross_field2(vec3 ctrlPoint, vec3 coords){ // Vortex: logarithmic spiral arms winding into the point
	vec3 rel = coords - ctrlPoint;
	float dist = length(rel) + FIELD_EPSILON;
	float twist = sign(cross(ctrlPoint, coords).z + FIELD_EPSILON); // spin direction flips across the point's axis
	float spiral = fld_angle(rel) / TWO_PI * 4.0 + twist * log(dist) * 1.5;
	float arms = smoothstep(0.35, 1.0, fld_band(spiral));
	vec3 hue = fld_palette(dist * 2.0 + 0.6, vec3(0.1, 0.25, 0.55));
	return fld_finish(hue * arms * fld_glow(dist, FIELD_REACH));
}

vec3 cross_field3(vec3 ctrlPoint, vec3 coords){ // Beam: banded streak through the point, aimed along its direction from center
	vec3 rel = coords - ctrlPoint;
	vec3 axis = normalize(ctrlPoint + vec3(FIELD_EPSILON, FIELD_EPSILON * 2.0, 0.0));
	float spread = length(cross(rel, axis)); // distance from the beam's axis
	float along = dot(rel, axis); // distance along the beam's axis
	float beam = exp(-spread * spread * 60.0);
	float pulses = 0.55 + 0.45 * cos(along * 40.0);
	vec3 color = mix(vec3(0.15, 0.05, 0.4), vec3(0.4, 0.95, 1.0), beam * pulses);
	return fld_finish(color * fld_glow(abs(along) * 0.5 + spread, FIELD_REACH));
}

// Trig Fields

vec3 trig_field1(vec3 nearPt, vec3 secPt, vec3 farPt, vec3 coords){ // Stained glass: one tint per point's cell, bright seams where the two closest points meet
	float nearDist = length(coords - nearPt);
	float secDist = length(coords - secPt);
	float farDist = length(coords - farPt);
	float seam = 1.0 - smoothstep(0.0, 0.05, abs(secDist - nearDist));
	vec3 tint = fld_palette(dot(nearPt, vec3(1.37, 2.61, 0.83)) + farDist * 0.15, vec3(0.6, 0.4, 0.2));
	vec3 cell = tint * (1.0 - 0.75 * smoothstep(0.0, 0.7, nearDist));
	return fld_finish(mix(cell, vec3(1.0, 0.95, 0.85), seam));
}

vec3 trig_field2(vec3 nearPt, vec3 secPt, vec3 farPt, vec3 coords){ // Interference: ripples from all three points overlapping
	vec3 dists = vec3(length(coords - nearPt), length(coords - secPt), length(coords - farPt));
	vec3 waves = 0.5 + 0.5 * sin(dists * vec3(42.0, 36.0, 30.0));
	float interference = (waves.r + waves.g + waves.b) / 3.0;
	vec3 color = waves * 0.55 + interference * interference * 0.45;
	return fld_finish(color * fld_glow(dists.r, FIELD_REACH * 1.3));
}

vec3 trig_field3(vec3 nearPt, vec3 secPt, vec3 farPt, vec3 coords){ // Metaballs: points merge into blobs with a glowing rim
	float radius = 0.18;
	vec3 dists = vec3(length(coords - nearPt), length(coords - secPt), length(coords - farPt));
	vec3 weights = (radius * radius) / (dists * dists + FIELD_EPSILON);
	float energy = weights.r + weights.g + weights.b;
	vec3 blend = (weights.r * vec3(1.0, 0.3, 0.2) + weights.g * vec3(0.2, 0.8, 0.4) + weights.b * vec3(0.3, 0.4, 1.0)) / energy;
	float body = smoothstep(0.8, 1.2, energy);
	float rim = 1.0 - smoothstep(0.0, 0.25, abs(energy - 1.0));
	return fld_finish(blend * body * 0.75 + vec3(1.0, 0.9, 0.7) * rim * 0.6 + blend * energy * 0.1);
}