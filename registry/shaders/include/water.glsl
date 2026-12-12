// Water as it's seen (sprint 169), for every layer that draws it (liquid_shader near, liquid_flat_shader beyond it), so
// they're one look: the sky mirrored by Fresnel's law, the star's glint, and what's under it showing through as much
// as the water in the way lets it, going to the water's own colour, lit as the land is (lighting.glsl), deep.
// Drawn premultiplied (blended ONE, ONE_MINUS_SRC_ALPHA): what it adds, and how much of what's under it it hides.
#ifndef WATER_GLSL
#define WATER_GLSL

#include "lighting.glsl"

uniform vec3 skyDome[9]; // the sky as drawn (air::SkyImage::dome): at 3°, 25°, 90° up, each toward the star, side on, away

const float WATER_F0 = 0.02;     // what it mirrors looking straight down (n = 1.33); all of it at grazing
const float WATER_IOR = 1.333;
const float WATER_CLEAR = 1.4;   // nodes: through this much water, a third of what's under still shows
const float WATER_SCATTER = 0.4; // the light it sends back from in it, against its own colour lit (its colour is how it looks, not what it sends back)
const float WATER_SHADED = 0.3;  // the sky it mirrors where it's closed over (under a roof, deep in a pit)
const float WATER_SHINE = 900.0; // how sharp the star's glint is off a still surface
const float WATER_GLINT = 0.25;  // and how bright
const float WATER_PI = 3.14159265;

// The sky as drawn the way `way` looks (unit, scene axes, y up), between the dome's nine
vec3 skyIn(vec3 way)
{
	float e = asin(clamp(way.y, 0.0, 1.0));
	vec2 level = way.xz, star = sunWay.xz;
	float lw = length(level), ls = length(star);
	// round from the star: 0 toward, 1 side on, 2 away (straight up, or the star overhead: side on)
	float turn = lw > 1e-4 && ls > 1e-4 ? acos(clamp(dot(level, star) / (lw * ls), -1.0, 1.0)) / (WATER_PI / 2.0) : 1.0;
	int r = int(min(floor(turn), 1.0));
	float f = turn - float(r);
	vec3 low = mix(skyDome[r], skyDome[r + 1], f);
	vec3 mid = mix(skyDome[3 + r], skyDome[4 + r], f);
	vec3 top = mix(skyDome[6 + r], skyDome[7 + r], f);
	return e < 0.44 ? mix(low, mid, clamp((e - 0.05) / 0.39, 0.0, 1.0)) : mix(mid, top, (e - 0.44) / (WATER_PI / 2.0 - 0.44));
}

// Its fine ripples' slope (d height / dx, dz) at a place (nodes, x z), carried by its current (nodes/s), `time` (s);
// faded where a pixel's wider than them (`span`, nodes: they'd only glitter). A few waves each as fast as deep water
// carries one that long, so still water still moves; a current carries them all, in two phases crossfaded, so it never
// stretches them out (a flow map's way).
vec2 rippleWaves(vec2 at, float time, float span)
{
	const vec4 LONG = vec4(1.9, 1.17, 0.71, 0.43);   // nodes
	const vec4 TILT = vec4(0.032, 0.028, 0.022, 0.016); // slope, at most
	const vec4 TOWARD = vec4(0.35, 2.1, 4.0, 5.4);     // radians
	vec2 slope = vec2(0.0);
	for (int k = 0; k < 4; k++) {
		vec2 d = vec2(cos(TOWARD[k]), sin(TOWARD[k]));
		float wave = 2.0 * WATER_PI / LONG[k];
		float speed = sqrt(9.81 * wave); // (ω² = g k: deep water's)
		float fade = 1.0 - smoothstep(LONG[k] * 0.15, LONG[k] * 0.5, span);
		slope += d * (TILT[k] * fade * cos(dot(d, at) * wave - speed * time));
	}
	return slope;
}

vec2 ripples(vec2 at, vec2 current, float time, float span)
{
	const float PHASE = 2.0; // s
	float p0 = fract(time / PHASE), p1 = fract(time / PHASE + 0.5);
	vec2 a = rippleWaves(at - current * p0 * PHASE, time, span);
	vec2 b = rippleWaves(at - current * p1 * PHASE + vec2(0.37, 0.61), time, span);
	return mix(a, b, abs(1.0 - 2.0 * p0));
}

// What a pixel of water shows, premultiplied: rgb what it adds over what's under it, a how much of that it hides.
//   n:       its surface's normal (unit, scene axes)
//   toEye:   unit, from it to the eye
//   own:     the liquid's colour
//   deep:    how much water's under it, straight down (nodes)
//   open:    how open it is to the sky (the map's day light, 0..1)
//   visible: how much of the star reaches it
vec4 waterLook(vec3 n, vec3 toEye, vec3 own, float deep, float open, float visible)
{
	float facing = clamp(dot(n, toEye), 0.0, 1.0);
	float mirrors = WATER_F0 + (1.0 - WATER_F0) * pow(1.0 - facing, 5.0);
	// (a wave tilted away mirrors the water past it: the horizon's sky)
	vec3 r = reflect(-toEye, n);
	vec3 sky = skyIn(normalize(vec3(r.x, max(r.y, 0.0), r.z) + vec3(0.0, 1e-4, 0.0))) * mix(WATER_SHADED, 1.0, open);
	// the star off it, normalized Blinn-Phong: the brighter the sharper, the same light in all
	vec3 half_way = normalize(sunWay + toEye);
	float glint = pow(max(dot(n, half_way), 0.0), WATER_SHINE) * (WATER_SHINE + 8.0) / (8.0 * WATER_PI) * max(dot(n, sunWay), 0.0);
	vec3 shine = WATER_GLINT * SUN * sunLight * glint * visible * open;
	// what's under through it: the way down bent at the surface, as long as the water's deep along it
	float down = sqrt(max(1.0 - (1.0 - facing * facing) / (WATER_IOR * WATER_IOR), 0.04));
	float through = exp(-max(deep, 0.0) / down / WATER_CLEAR);
	vec3 body = WATER_SCATTER * own * lightOn(vec3(0.0, 1.0, 0.0), vec3(open), 1.0, visible, 0.0);
	vec3 colour = mirrors * sky + shine + (1.0 - mirrors) * (1.0 - through) * body;
	return vec4(colour, 1.0 - (1.0 - mirrors) * through);
}

// Foam where it thins to nothing at a shore (0..WATER_SHORE_MOST): a band as deep as WATER_SHORE, lapping in and out,
// broken up so it's never a line. `deep` nodes, `at` the place (nodes, x z), `time` s
const float WATER_SHORE = 0.14;     // nodes
const float WATER_SHORE_MOST = 0.6;
float waterShore(float deep, vec2 at, float time)
{
	float lap = 0.05 * sin(time * 1.1 + dot(at, vec2(0.9, 0.7)));
	float band = 1.0 - smoothstep(0.0, WATER_SHORE, deep + lap);
	float broken = 0.5 + 0.5 * sin(dot(at, vec2(7.3, 5.1)) + time * 0.7) * sin(dot(at, vec2(-4.7, 8.9)) - time * 0.5);
	return band * mix(0.4, 1.0, broken) * WATER_SHORE_MOST;
}

// Foam over it (0..1): white, lit as the land is, hiding what's under
vec4 waterFoam(vec4 look, float foam, float open, float visible)
{
	vec3 white = vec3(0.9, 0.93, 0.95) * lightOn(vec3(0.0, 1.0, 0.0), vec3(open), 1.0, visible, 0.0);
	return mix(look, vec4(white, 1.0), clamp(foam, 0.0, 1.0));
}

// Fogged as the near world is, premultiplied (clarity 1: none)
vec4 waterFogged(vec4 look, vec3 fog, float clarity)
{
	return vec4(mix(fog * look.a, look.rgb, clarity), look.a);
}

#endif
