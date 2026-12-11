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

// A plant's own, by the block it stands on (the world's, in blocks)
vec3 ownOf(vec3 block)
{
	vec2 at = floor(block.xz) + vec2(floor(block.y) * 17.0, 0.0);
	float light = variationHash(at) * 2.0 - 1.0, warm = variationHash(at + vec2(5003.0, 7919.0)) * 2.0 - 1.0;
	return vec3(1.0 + warm * OWN_WARM, 1.0, 1.0 - warm * OWN_WARM) * (1.0 + OWN_LIGHT * light);
}

#endif
