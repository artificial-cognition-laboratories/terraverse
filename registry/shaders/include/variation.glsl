// Colour across the land (sprint 162): the same grass and leaves were one green everywhere. A field drifts broad and
// slow, lighter and darker, warmer and cooler, and each plant's a touch its own. By where things are in the world (whole
// blocks, not the scene's: it mustn't move as the scene's origin does), so the near land, the marched ground and the far
// view drift alike.
#ifndef VARIATION_GLSL
#define VARIATION_GLSL

const float DRIFT_LIGHT = 0.12; // brightness, either way
const float DRIFT_WARM = 0.14;  // red up and blue down (or the other way), on what's green
const float OWN_LIGHT = 0.12;   // a plant's own, either way
const float OWN_WARM = 0.10;

// 0..1 for a lattice point (an integer hash: a sine's loses its bits thousands of blocks out)
float variationHash(vec2 lattice)
{
	uvec2 q = uvec2(ivec2(lattice));
	uint h = q.x * 0x8da6b343u ^ q.y * 0xd8163841u;
	h ^= h >> 16;
	h *= 0x7feb352du;
	h ^= h >> 15;
	h *= 0x846ca68bu;
	h ^= h >> 16;
	return float(h & 0xffffu) / 65535.0;
}

// −1..1, smooth between lattice points
float variationNoise(vec2 p)
{
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = variationHash(i), b = variationHash(i + vec2(1.0, 0.0));
	float c = variationHash(i + vec2(0.0, 1.0)), d = variationHash(i + vec2(1.0, 1.0));
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y) * 2.0 - 1.0;
}

// What `colour` (what it's made of) is multiplied by at `block` (the world's x, z, in blocks)
vec3 driftOf(vec3 colour, vec2 block)
{
	float light = 0.65 * variationNoise(block / 29.0) + 0.35 * variationNoise(block / 9.0 + 31.0);
	float warm = variationNoise(block / 47.0 + 113.0);
	float green = clamp((colour.g - colour.b) * 3.0, 0.0, 1.0);
	vec3 hue = vec3(1.0 + warm * DRIFT_WARM, 1.0, 1.0 - warm * DRIFT_WARM);
	return mix(vec3(1.0), hue, green) * (1.0 + DRIFT_LIGHT * light);
}

// The meadows (2026-12-28): grassed land goes gone-over gold here, blue-green there, fresh or russet between, over fields
// fifty to a hundred blocks across. The turf, the far view's and what grows on it all alike, so a field's one colour
// however far off it's seen. What grass is multiplied by at `block`
vec3 fieldTint(vec2 block)
{
	float a = 0.72 * variationNoise(block / 83.0 + 17.0) + 0.28 * variationNoise(block / 27.0 + 71.0);
	float b = 0.72 * variationNoise(block / 61.0 - 53.0) + 0.28 * variationNoise(block / 21.0 + 39.0);
	vec3 tint = mix(vec3(1.0), vec3(1.42, 1.08, 0.66), 0.85 * smoothstep(0.06, 0.46, a)); // gone over
	tint *= mix(vec3(1.0), vec3(0.74, 1.0, 1.04), 0.85 * smoothstep(0.06, 0.46, -a));    // blue-green
	tint *= mix(vec3(1.0), vec3(1.02, 1.12, 0.74), 0.8 * smoothstep(0.08, 0.48, b));      // fresh
	tint *= mix(vec3(1.0), vec3(1.2, 0.92, 0.86), 0.7 * smoothstep(0.12, 0.5, -b));       // russet
	return tint;
}

// How much of a colour is grass's (0..1): green over red and blue, however dark; earth, rock, petals and bark aren't
float grassy(vec3 colour)
{
	float g = max(colour.g, 0.02);
	return smoothstep(0.0, 0.16, (colour.g - colour.r) / g) * smoothstep(-0.05, 0.2, (colour.g - colour.b) / g);
}

// Turf's, at `block`: what `colour` is multiplied by
vec3 fieldOf(vec3 colour, vec2 block)
{
	return mix(vec3(1.0), fieldTint(block), grassy(colour));
}

// A small plant's own, by where its foot is (the world's, in blocks): a touch its own, more its clump's, over a block or
// two, so a field's uneven and never one flat green
vec3 tuftOf(vec3 foot)
{
	vec2 at = floor(foot.xz * 8.0) + vec2(floor(foot.y) * 17.0, 0.0);
	float light = variationHash(at) * 2.0 - 1.0, warm = variationHash(at + vec2(5003.0, 7919.0)) * 2.0 - 1.0;
	float clump = variationNoise(foot.xz / 1.9 + 7.0), dry = variationNoise(foot.xz / 3.7 + 201.0);
	warm = 0.08 * warm + 0.12 * dry;
	return vec3(1.0 + warm, 1.0, 1.0 - warm) * (1.0 + 0.13 * light + 0.15 * clump);
}

// The field a small plant's of: its place's, read a few blocks off some way of its own, so where two fields meet their
// plants mingle
vec3 tuftField(vec3 foot)
{
	vec2 at = floor(foot.xz * 8.0) + vec2(211.0, floor(foot.y) * 31.0);
	return fieldTint(foot.xz + (vec2(variationHash(at), variationHash(at + vec2(977.0, 131.0))) - 0.5) * 9.0);
}

// A plant's own, by the block it stands on (the world's, in blocks)
vec3 ownOf(vec3 block)
{
	vec2 at = floor(block.xz) + vec2(floor(block.y) * 17.0, 0.0);
	float light = variationHash(at) * 2.0 - 1.0, warm = variationHash(at + vec2(5003.0, 7919.0)) * 2.0 - 1.0;
	return vec3(1.0 + warm * OWN_WARM, 1.0, 1.0 - warm * OWN_WARM) * (1.0 + OWN_LIGHT * light);
}

#endif
