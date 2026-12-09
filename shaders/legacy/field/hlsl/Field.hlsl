// Field Effects
// Every effect is centered on the control point(s) it receives: color is strongest where the
// surface sits in close proximity to a point and falls off with distance (dark regions are discarded).
// All effects return colors in the [0, 1) range so the final wrap in Field_Pixel leaves them intact.

// Helpers

#define FIELD_EPSILON 0.0001
#define FIELD_REACH 0.45 // distance at which an effect's glow halves

float3 fld_palette(float t, float3 phase){ return 0.5 + 0.5 * cos(TWO_PI * (t + phase)); } // cosine color palette

float fld_glow(float dist, float reach){ return 1.0 / (1.0 + (dist * dist) / (reach * reach)); } // smooth proximity falloff

float fld_band(float x){ return abs(frac(x) - 0.5) * 2.0; } // triangle wave in [0, 1]

float fld_angle(float3 rel){ return atan2(rel.y, rel.x + FIELD_EPSILON); } // angle around a point in the xy plane

float3 fld_finish(float3 color){ return clamp(color, 0.0, 0.998); }

// Distance Fields

float4 dist_field1(float3 ctrlPoint, float3 coords){ // Euclidean: glowing concentric color rings
	float dist = length(coords - ctrlPoint);
	float rings = 0.5 + 0.5 * cos(dist * 48.0);
	float3 hue = fld_palette(dist * 1.75, float3(0.0, 0.33, 0.67));
	return float4(fld_finish(hue * (0.3 + 0.7 * rings) * fld_glow(dist, FIELD_REACH)), 1.0);
}

float4 dist_field2(float3 ctrlPoint, float3 coords){ // Manhattan & Chebyshev: nested diamonds over square tiles
	float3 rel = abs(coords - ctrlPoint);
	float manhattan = rel.x + rel.y + rel.z;
	float chebyshev = max(max(rel.x, rel.y), rel.z);
	float diamond = smoothstep(0.7, 1.0, fld_band(manhattan * 7.0));
	float square = fld_band(chebyshev * 3.5);
	float3 color = lerp(float3(0.05, 0.35, 0.85) * square, float3(1.0, 0.55, 0.1), diamond);
	return float4(fld_finish(color * fld_glow(manhattan * 0.75, FIELD_REACH)), 1.0);
}

float4 dist_field3(float3 ctrlPoint, float3 coords){ // Inverse petal metric: rings that tighten toward a flower-shaped core
	float3 rel = coords - ctrlPoint;
	float petal = length(rel) * (1.0 + 0.4 * cos(fld_angle(rel) * 6.0)) + FIELD_EPSILON;
	float ripples = 0.5 + 0.5 * cos(0.9 / petal);
	float3 hue = fld_palette(petal * 2.5, float3(0.8, 0.9, 0.3));
	return float4(fld_finish(hue * ripples * fld_glow(petal, FIELD_REACH * 1.2)), 1.0);
}

// Cross Fields

float4 cross_field1(float3 ctrlPoint, float3 coords){ // Color wheel: hue spokes swept around the point
	float3 rel = coords - ctrlPoint;
	float3 tangent = cross(float3(0.0, 0.0, 1.0), rel); // swirl direction around the point
	float angle = fld_angle(rel) / TWO_PI;
	float spokes = smoothstep(0.2, 0.9, abs(cos(angle * TWO_PI * 6.0)));
	float3 hue = fld_palette(angle, float3(0.0, 0.33, 0.67));
	return float4(fld_finish(hue * (0.35 + 0.65 * spokes) * fld_glow(length(tangent), FIELD_REACH)), 1.0);
}

float4 cross_field2(float3 ctrlPoint, float3 coords){ // Vortex: logarithmic spiral arms winding into the point
	float3 rel = coords - ctrlPoint;
	float dist = length(rel) + FIELD_EPSILON;
	float twist = sign(cross(ctrlPoint, coords).z + FIELD_EPSILON); // spin direction flips across the point's axis
	float spiral = fld_angle(rel) / TWO_PI * 4.0 + twist * log(dist) * 1.5;
	float arms = smoothstep(0.35, 1.0, fld_band(spiral));
	float3 hue = fld_palette(dist * 2.0 + 0.6, float3(0.1, 0.25, 0.55));
	return float4(fld_finish(hue * arms * fld_glow(dist, FIELD_REACH)), 1.0);
}

float4 cross_field3(float3 ctrlPoint, float3 coords){ // Beam: banded streak through the point, aimed along its direction from center
	float3 rel = coords - ctrlPoint;
	float3 axis = normalize(ctrlPoint + float3(FIELD_EPSILON, FIELD_EPSILON * 2.0, 0.0));
	float spread = length(cross(rel, axis)); // distance from the beam's axis
	float along = dot(rel, axis); // distance along the beam's axis
	float beam = exp(-spread * spread * 60.0);
	float pulses = 0.55 + 0.45 * cos(along * 40.0);
	float3 color = lerp(float3(0.15, 0.05, 0.4), float3(0.4, 0.95, 1.0), beam * pulses);
	return float4(fld_finish(color * fld_glow(abs(along) * 0.5 + spread, FIELD_REACH)), 1.0);
}

// Trig Fields

float4 trig_field1(float3 nearPt, float3 secPt, float3 farPt, float3 coords){ // Stained glass: one tint per point's cell, bright seams where the two closest points meet
	float nearDist = length(coords - nearPt);
	float secDist = length(coords - secPt);
	float farDist = length(coords - farPt);
	float seam = 1.0 - smoothstep(0.0, 0.05, abs(secDist - nearDist));
	float3 tint = fld_palette(dot(nearPt, float3(1.37, 2.61, 0.83)) + farDist * 0.15, float3(0.6, 0.4, 0.2));
	float3 cell = tint * (1.0 - 0.75 * smoothstep(0.0, 0.7, nearDist));
	return float4(fld_finish(lerp(cell, float3(1.0, 0.95, 0.85), seam)), 1.0);
}

float4 trig_field2(float3 nearPt, float3 secPt, float3 farPt, float3 coords){ // Interference: ripples from all three points overlapping
	float3 dists = float3(length(coords - nearPt), length(coords - secPt), length(coords - farPt));
	float3 waves = 0.5 + 0.5 * sin(dists * float3(42.0, 36.0, 30.0));
	float interference = (waves.r + waves.g + waves.b) / 3.0;
	float3 color = waves * 0.55 + interference * interference * 0.45;
	return float4(fld_finish(color * fld_glow(dists.r, FIELD_REACH * 1.3)), 1.0);
}

float4 trig_field3(float3 nearPt, float3 secPt, float3 farPt, float3 coords){ // Metaballs: points merge into blobs with a glowing rim
	float radius = 0.18;
	float3 dists = float3(length(coords - nearPt), length(coords - secPt), length(coords - farPt));
	float3 weights = (radius * radius) / (dists * dists + FIELD_EPSILON);
	float energy = weights.r + weights.g + weights.b;
	float3 blend = (weights.r * float3(1.0, 0.3, 0.2) + weights.g * float3(0.2, 0.8, 0.4) + weights.b * float3(0.3, 0.4, 1.0)) / energy;
	float body = smoothstep(0.8, 1.2, energy);
	float rim = 1.0 - smoothstep(0.0, 0.25, abs(energy - 1.0));
	return float4(fld_finish(blend * body * 0.75 + float3(1.0, 0.9, 0.7) * rim * 0.6 + blend * energy * 0.1), 1.0);
}