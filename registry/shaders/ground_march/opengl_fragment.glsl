// Terraverse: a block's ground drawn from its heights (sprint 135). Each pixel's ray, from the eye through the box,
// stepped column to column across the block's sixteenths (a 2D DDA) to the first column it meets: through its side
// (it came in from beside, between the side's foot and the top) or its top (it came down through it). Undersides are
// never met (an eye in a cave below sees through). Textured, lit and fogged as the map's nodes; its depth written.
//   texture0: the tiles (an array: a layer each)
//   texture1: heights (RG16: the top + 1, 0 none; the sides' foot), sixteenths over the block's floor; its five
//             levels side by side (march::LEVEL_AT), level k's voxel 2^k sixteenths
// The level's chosen a node at a time, in the world (detail::Sight's rule, by the distance to the node's middle), so a
// node's always one level whichever pixel sees it, and between two levels its columns' heights slide from the
// coarser's to their own as it nears (geomorphed): the ground sharpens in place rather than along a line on screen.
//   texture2: looks (BGRA: b + g·256 the top's layer, r + a·256 the sides')
//   texture4: light, a texel a node column (as a vertex's colour); texture3 is the shadow map's (shadow_map.glsl)
// Drawn from outside (march::Pass: its front faces), the ground met is never nearer than the face it was drawn on:
// said so, the depth test runs before the march, and a pixel a trunk or a leaf already holds isn't marched (sprint 164)
#if defined(GL_ARB_conservative_depth) && defined(MARCH_FROM_OUTSIDE)
layout(depth_greater) out float gl_FragDepth;
#endif
uniform mediump sampler2DArray texture0;
uniform highp sampler2D texture1;
uniform lowp sampler2D texture2;
uniform lowp sampler2D texture4;

uniform highp mat4 mWorldViewProj;
uniform highp mat4 mWorldView;
uniform highp mat4 mWorld;
uniform lowp vec4 fogColor;
uniform float fogDistance;
uniform float fogShadingParameter;
uniform float sightRatio; // a voxel's edge (blocks) = this × its distance (blocks)
uniform float pixelSize;  // a pixel's size (nodes) = this × its distance (nodes)
flat VARYING_ vec4 vPart; // this part's box (x, z, floor, top, sixteenths): marched only in it, the parts beside
                          // marched by their own faces (a ray through the air over low ground never stepped)
uniform float stepShade;  // how much of a gentle step's side shade is kept where it's big enough to see (0–1)
uniform float voxelTint;  // each column's brightness, ± this: the voxels read on flat ground (0–0.1)
uniform float marchDebug; // ground_march_debug: tinted by its level (0 red .. 4 blue)

// The census (march::Census, `ground_march_census`): each ray's work counted, added once a pixel. Only in its variant
#ifdef MARCH_CENSUS
layout(std430, binding = 0) buffer MarchCensus { uint census[6]; }; // fragments, outside, hit, missed, steps, skips
uint censusSteps = 0u, censusSkips = 0u;
void counted(int outcome) // 1 outside the box, 2 hit, 3 missed
{
	atomicAdd(census[0], 1u);
	atomicAdd(census[outcome], 1u);
	atomicAdd(census[4], censusSteps);
	atomicAdd(census[5], censusSkips);
}
#define CENSUS(outcome) counted(outcome)
#define CENSUS_STEP censusSteps++
#define CENSUS_SKIP censusSkips++
#else
#define CENSUS(outcome)
#define CENSUS_STEP
#define CENSUS_SKIP
#endif

VARYING_ highp vec3 vLocal;
VARYING_ highp vec3 vEye;

// the hit's place on the shadow map, as a vertex shader's varyings would carry it (shadow_map.glsl reads these)
float f_normal_length = 1.0;
float perspective_factor = 1.0;
#include "shadow_place.glsl"
#include "shadow_map.glsl"
#include "lighting.glsl"
#include "canopy.glsl"
#include "variation.glsl"
#include "effect_lights.glsl"
uniform highp vec3 cameraOffset;

const float BLOCK_BS = 10.0;   // a node, BS
const float STEPS = 16.0;      // sixteenths a node
const int MOST_STEPS = 600;    // a ray crosses at most this many columns (all a sixteenth: 512)
const float GENTLE_RISE = 2.0; // a riser this low wears the top's tile (the mesher's)

vec3 toGrid(vec3 l) { return vec3(l.x / BLOCK_BS + 0.5, l.y / BLOCK_BS + 0.5, l.z / BLOCK_BS + 0.5) * STEPS; }
vec3 toLocal(vec3 g) { return (g / STEPS - 0.5) * BLOCK_BS; }

// each level's place in the textures (march::LEVEL_AT)
ivec2 levelAt(int k)
{
	if (k == 0) return ivec2(0, 0);
	if (k == 1) return ivec2(256, 0);
	if (k == 2) return ivec2(256, 128);
	if (k == 3) return ivec2(320, 128);
	return ivec2(352, 128);
}

// a node's highest top, every level's (march::NODE_MOST_AT; < 0: none held)
const ivec2 NODE_MOST = ivec2(256, 192);
float mostIn(ivec2 node)
{
	return floor(texelFetch(texture1, NODE_MOST + node, 0).r * 65535.0 + 0.5) - 1.0;
}

// the highest top + 1 over a square of 2^l nodes a side (l 1-3: march::MOST_AT), at its cell; < 0: none held
const ivec2 MOST_AT[3] = ivec2[3](ivec2(256, 212), ivec2(264, 212), ivec2(268, 212));
float mostOver(int l, ivec2 cell)
{
	return floor(texelFetch(texture1, MOST_AT[l - 1] + cell, 0).r * 65535.0 + 0.5) - 1.0;
}

// a column's top and its sides' foot at level k (top < 0: none)
vec2 columnAt(int k, ivec2 c)
{
	vec2 h = texelFetch(texture1, levelAt(k) + c, 0).rg * 65535.0;
	return vec2(floor(h.r + 0.5) - 1.0, floor(h.g + 0.5));
}

// a node's level, continuous: k + f is level k's columns slid f of the way to level k + 1's
float levelOf(ivec2 node, vec3 eye16)
{
	float top = columnAt(4, node).x;
	vec3 middle = vec3(float(node.x) * STEPS + 8.0, top < 0.0 ? eye16.y : top, float(node.y) * STEPS + 8.0);
	float away = length(middle - eye16) / STEPS;
	return clamp(log2(max(sightRatio * max(away, 1e-3), 1e-6)) + 4.0, 0.0, 4.0);
}

// how much of a level's span its columns slide in, just before the next coarser takes over: elsewhere they're exact (a
// slide across the whole span kept every column moving as the eye did, two siblings ever parting)
const float SLIDE_BAND = 0.3;

// a column at level k, slid `f` of the way to its parent's (level k + 1), on whole sixteenths; none where the level
// it's nearer has none. Its side goes down to the lowest foot of its own level and every coarser one over it: a
// neighbour at another level, or slid, may stand lower than its own level's foot (a hole in the riser)
vec2 morphed(int k, ivec2 c, float f)
{
	vec2 own = columnAt(k, c);
	float foot = own.y; // (already the lowest of its own and every coarser level's over it: march::Field)
	f = smoothstep(1.0 - SLIDE_BAND, 1.0, f);
	if (k >= 4 || f <= 0.0)
		return vec2(own.x, foot);
	vec2 parent = columnAt(k + 1, c >> 1);
	if (own.x < 0.0 || parent.x < 0.0)
		return f < 0.5 ? vec2(own.x, foot) : vec2(parent.x, foot);
	return vec2(floor(mix(own.x, parent.x, f) + 0.5), foot);
}

// The light a face takes. The ground's sixteenths make a gentle slope a staircase: each riser
// shaded as a side drew a dark contour line along every step, and further off, risers thinner than
// a pixel struck or missed by each pixel's one ray beat against the pixels (moiré). So the slope's
// own way lights the tops and the low risers, as the mesher's smooth light would; a riser keeps its
// side's shade only where it's a real step, a few sixteenths tall, and a couple of pixels on screen.
// The slope's the whole nodes' (their ground's mean tops), blended between them: the same at every level, so a
// level's change or a coarse level's big columns show no facets (2026-12-03).

// a node's height, sixteenths over the block's floor: its ground's mean top (march::MEAN_AT, two nodes round the block
// too, so a slope at the block's edge is the one the block beside works out); none (NONE) past that or with nothing
// there. Not its level 4 column's: rounded to whole nodes, a gentle slope's terraces a block high, its light a band at
// every step (2026-12-11)
const float NONE = -1e4;
const ivec2 MEAN_AT = ivec2(272, 192);
const int MEAN_RING = 2;
const float MEAN_STEPS = 16.0, MEAN_UNDER = 512.0;
float nodeHeight(ivec2 n)
{
	if (any(lessThan(n, ivec2(-MEAN_RING))) || any(greaterThan(n, ivec2(15 + MEAN_RING))))
		return NONE;
	float v = floor(texelFetch(texture1, MEAN_AT + MEAN_RING + n, 0).r * 65535.0 + 0.5);
	return v < 0.5 ? NONE : (v - 1.0) / MEAN_STEPS - MEAN_UNDER;
}

// how a node's ground rises along x and z, sixteenths a node: across it, or on the side it has a
// neighbour (a block's edge); no steeper than 45° either side, so a cliff darkens no flat top beside it
vec2 nodeSlope(ivec2 n)
{
	float h = nodeHeight(n);
	if (h <= NONE)
		return vec2(0.0);
	vec4 by = vec4(nodeHeight(n + ivec2(-1, 0)), nodeHeight(n + ivec2(1, 0)), nodeHeight(n + ivec2(0, -1)), nodeHeight(n + ivec2(0, 1)));
	vec4 d = clamp(vec4(h - by.x, by.y - h, h - by.z, by.w - h), -STEPS, STEPS);
	vec4 has = step(NONE + 1.0, by);
	return vec2((d.x * has.x + d.y * has.y) / max(has.x + has.y, 1.0), (d.z * has.z + d.w * has.w) / max(has.z + has.w, 1.0));
}

// The way a face is lit as facing: the slope's own way, or where a riser's a real step, its side's
vec3 litNormal(int face, vec3 faceNormal, vec3 g, float rise, float footprint)
{
	// blended from the four nodes round the point, by where it is between their middles
	vec2 p = g.xz / STEPS - 0.5;
	ivec2 n = ivec2(floor(p));
	vec2 f = p - vec2(n);
	vec2 slope = mix(mix(nodeSlope(n), nodeSlope(n + ivec2(1, 0)), f.x), mix(nodeSlope(n + ivec2(0, 1)), nodeSlope(n + ivec2(1, 1)), f.x), f.y);
	vec3 up = normalize(vec3(-slope.x, STEPS, -slope.y));
	if (face == 0)
		return up;
	// a riser's height on screen, pixels (footprint: nodes a pixel, at the hit)
	float pixels = rise / STEPS / max(footprint, 1e-6);
	// a real step keeps its side's way; a gentle one some of it (stepShade), where it's big enough on screen to
	// show without beating against the pixels
	float seen = smoothstep(0.75, 2.0, pixels);
	float real = max(smoothstep(2.0, 6.0, rise), stepShade) * seen;
	return normalize(mix(up, faceNormal, real));
}

// The column at p (sixteenths across the block) at its node's level: its top and foot; its level, how far it's slid
// toward the next, its place and its size (sixteenths)
// (the node's level asked for once a node, not once a column: `cached` holds the node it's for and its level)
vec2 columnHere(vec2 p, vec3 eye16, out int level, out float slide, out ivec2 c, out float cell, inout vec3 cached)
{
	ivec2 node = clamp(ivec2(floor(p / STEPS)), ivec2(0), ivec2(15));
	if (ivec2(cached.xy) != node)
		cached = vec3(vec2(node), levelOf(node, eye16));
	float lv = cached.z;
	level = min(int(floor(lv)), 4);
	slide = lv - float(level);
	cell = float(1 << level);
	c = clamp(ivec2(floor(p / cell)), ivec2(0), ivec2((256 >> level) - 1));
	return morphed(level, c, slide);
}

void main(void)
{
	// in sixteenths over the block's floor throughout; each column stepped at its node's level
	vec3 o = toGrid(vEye), d = toGrid(vLocal) - o;
	vec3 lo = vec3(vPart.x, vPart.z, vPart.y), hi = vec3(vPart.x + 64.0, vPart.w, vPart.y + 64.0);
	vec3 inv = 1.0 / d;
	vec3 ta = (lo - o) * inv, tb = (hi - o) * inv;
	vec3 tmin = min(ta, tb), tmax = max(ta, tb);
	float t0 = max(max(tmin.x, tmin.y), max(tmin.z, 0.0));
	float t1 = min(min(tmax.x, tmax.y), tmax.z);
	if (t0 >= t1) {
		CENSUS(1);
		discard;
	}
	// came in through a side of the box: from beside its first column
	int across = -1; // 0: along x, 1: along z
	if (t0 > 0.0) {
		if (tmin.x >= tmin.y && tmin.x >= tmin.z)
			across = 0;
		else if (tmin.z >= tmin.y && tmin.z >= tmin.x)
			across = 1;
	}
	vec2 dir = sign(d.xz);
	float t = t0;
	float hit = -1.0;
	int face = -1; // 0 top, 1 ±x side, 2 ±z side
	float low = 0.0; // the column beside's top, a side's (for a gentle riser)
	float beside = -1.0;
	int level = 4;  // the hit's column's level, its place and its size (sixteenths)
	float slide = 0.0;
	ivec2 c = ivec2(0);
	float cell = 16.0;
	vec2 h = vec2(-1.0);
	vec3 cached = vec3(-1.0); // the last node's level (columnHere)
	for (int i = 0; i < MOST_STEPS; i++) {
		CENSUS_STEP;
		// the column the ray's in: nudged along it, so one met on its edge is the one it's going into
		vec2 p = o.xz + d.xz * t + dir * 1e-3;
		// a node it passes over (every column in it lower all the way across) is crossed in one step: on a slope
		// the box's top is the crest's, and a ray came down it a sixteenth at a time, a hundred steps and more
		ivec2 node = clamp(ivec2(floor(p / STEPS)), ivec2(0), ivec2(15));
		// first over bigger squares of nodes, the biggest the ray stays over all the way across: a ray high over the
		// ground crosses a quarter of the block in a step, not sixteen nodes' worth
		bool over = false;
		for (int l = 3; l >= 1 && !over; l--) {
			ivec2 square = node >> l;
			vec2 sq_edge = (vec2(square) + max(dir, vec2(0.0))) * STEPS * float(1 << l);
			vec2 sq_out2 = vec2(d.x != 0.0 ? (sq_edge.x - o.x) * inv.x : 1e30, d.z != 0.0 ? (sq_edge.y - o.z) * inv.z : 1e30);
			float sq_out = min(min(sq_out2.x, sq_out2.y), t1);
			if (min(o.y + d.y * t, o.y + d.y * sq_out) > mostOver(l, square)) {
				CENSUS_SKIP;
				over = true;
				t = sq_out;
				across = sq_out2.x < sq_out2.y ? 0 : 1;
			}
		}
		if (over) {
			if (t >= t1)
				break;
			// (what's beside the next column: the last column the square's crossing passed over)
			int k_; float s_; ivec2 c_; float cell_;
			beside = columnHere(o.xz + d.xz * t - dir * 1e-3, o, k_, s_, c_, cell_, cached).x;
			continue;
		}
		vec2 node_edge = (vec2(node) + max(dir, vec2(0.0))) * STEPS;
		vec2 node_out2 = vec2(d.x != 0.0 ? (node_edge.x - o.x) * inv.x : 1e30, d.z != 0.0 ? (node_edge.y - o.z) * inv.z : 1e30);
		float node_out = min(min(node_out2.x, node_out2.y), t1);
		if (min(o.y + d.y * t, o.y + d.y * node_out) > mostIn(node)) {
			CENSUS_SKIP;
			if (node_out >= t1)
				break;
			// what the next column's beside: the last this node's crossed (a riser met next is shaded by it)
			int k_; float s_; ivec2 c_; float cell_;
			beside = columnHere(o.xz + d.xz * node_out - dir * 1e-3, o, k_, s_, c_, cell_, cached).x;
			across = node_out2.x < node_out2.y ? 0 : 1;
			t = node_out;
			continue;
		}
		h = columnHere(p, o, level, slide, c, cell, cached);
		// where it leaves this column
		vec2 edge = (vec2(c) + max(dir, vec2(0.0))) * cell;
		vec2 out2 = vec2(d.x != 0.0 ? (edge.x - o.x) * inv.x : 1e30, d.z != 0.0 ? (edge.y - o.z) * inv.z : 1e30);
		float out_t = min(min(out2.x, out2.y), t1);
		if (h.x >= 0.0) {
			float y_in = o.y + d.y * t, y_out = o.y + d.y * out_t;
			if (across >= 0 && y_in <= h.x && y_in >= h.y) {
				hit = t;
				face = 1 + across;
				// (met at the block's edge, what's beside is the next block's: unknown here, so taken as a low
				// step, not one down to its foot, which since the gaps' fix runs deep: a sliver of the side's
				// tile and shade drew the block's edges as lines)
				low = beside < 0.0 ? max(h.y, h.x - 2.0) : beside;
				break;
			}
			if (d.y < 0.0 && y_in > h.x && y_out <= h.x) {
				hit = (h.x - o.y) * inv.y;
				face = 0;
				break;
			}
		}
		if (out_t >= t1)
			break;
		beside = h.x;
		across = out2.x < out2.y ? 0 : 1;
		t = out_t;
	}
	if (hit < 0.0) {
		CENSUS(3);
		discard;
	}
	CENSUS(2);

	vec3 g = o + d * hit;
	vec2 top = h;
	// its tiles: its own level's, or its parent's where it has none (slid from one)
	ivec2 lookAt = columnAt(level, c).x >= 0.0 || level >= 4 ? levelAt(level) + c : levelAt(level + 1) + (c >> 1);
	vec4 look = floor(texelFetch(texture2, lookAt, 0) * 255.0 + 0.5);
	float top_layer = look.b + look.g * 256.0, side_layer = look.r + look.a * 256.0;
	vec2 f = fract(g.xz / STEPS);
	vec2 uv;
	float layer;
	vec3 normal;
	if (face == 0) {
		uv = vec2(f.x, 1.0 - f.y);
		layer = top_layer;
		normal = vec3(0.0, 1.0, 0.0);
	} else {
		// facing back along the ray's step: u along the side, as the mesher's risers; v down from the column's top
		float v = (top.x - g.y) / STEPS;
		if (face == 1) {
			float s = -dir.x;
			uv = vec2(s > 0.0 ? f.y : 1.0 - f.y, v);
			normal = vec3(s, 0.0, 0.0);
		} else {
			float s = -dir.y;
			uv = vec2(s > 0.0 ? 1.0 - f.x : f.x, v);
			normal = vec3(0.0, 0.0, s);
		}
		layer = top.x - low <= GENTLE_RISE * cell ? top_layer : side_layer;
	}
	// a pixel's size where the ray met the ground (nodes), from how far off that is: the texture's level,
	// and how tall a riser stands on screen. (Not from the box's derivatives: where the screen crosses one
	// of the box's edges, neighbouring pixels are on different faces of it, and a blurred strip ran along
	// the edge, 2026-12-03.)
	vec3 hit_local = toLocal(g);
	float footprint = pixelSize * length(hit_local - vEye) / BLOCK_BS;
	vec4 base = textureGrad(texture0, vec3(uv, layer), vec2(footprint, 0.0), vec2(0.0, footprint));
	vec3 lit = litNormal(face, normal, g, top.x - low, footprint);
	// its colour drifting across the land (variation.glsl), as a block's
	vec2 onLand = ((mWorld * vec4(hit_local, 1.0)).xyz + cameraOffset).xz / 10.0;
	base.rgb *= driftOf(base.rgb, onLand) * fieldOf(base.rgb, onLand);
	// each column a touch lighter or darker, fixed by where it is (a hash, so no pattern to line up), fading as a
	// voxel nears a pixel's size: the voxels read on flat ground near, and the far land stays even
	vec2 voxel = vec2(c) * cell + vec2(level * 7919);
	float noise = fract(sin(dot(voxel, vec2(12.9898, 78.233))) * 43758.5453) * 2.0 - 1.0;
	float tint = 1.0 + voxelTint * noise * smoothstep(1.5, 4.0, cell / STEPS / max(footprint, 1e-6));

	// lit as a node is (lighting.glsl): by its column's light, the star where the shadow map lets it through
	float visible = 1.0;
#ifdef ENABLE_DYNAMIC_SHADOWS
	if (f_shadow_strength > 0.0) {
		ShadowPlace place = shadowPlace(mWorld * vec4(hit_local, 1.0), lit, 2.0, 1.0);
		f_normal_length = place.normalLength;
		perspective_factor = place.perspective;
		visible = sunVisible(place.position, place.cosLight);
	}
#endif
	vec4 light = texelFetch(texture4, ivec2(vec2(c) * cell / STEPS), 0);
	vec4 col = vec4(base.rgb * tint * lightOn(lit, light.rgb * 2.0, light.a, visible, canopyOver((mWorld * vec4(hit_local, 1.0)).xyz)), 1.0);
	col.rgb += base.rgb * tint * effectLight((mWorld * vec4(hit_local, 1.0)).xyz, lit); // a torch's or a fireball's glow on the ground (sprint 189)

	vec3 eyeVec = -(mWorldView * vec4(hit_local, 1.0)).xyz;
	float clarity = clamp(fogShadingParameter - fogShadingParameter * length(eyeVec) / fogDistance, 0.0, 1.0);
	float fogColorMax = max(max(fogColor.r, fogColor.g), fogColor.b);
	if (fogColorMax < 0.0000001)
		fogColorMax = 1.0;
	col = mix(fogColor * pow(fogColor / fogColorMax, vec4(2.0 * clarity)), col, clarity);
	if (marchDebug > 0.5) {
		vec3 tints[5] = vec3[5](vec3(1.0, 0.2, 0.2), vec3(1.0, 0.6, 0.1), vec3(0.2, 1.0, 0.2), vec3(0.1, 0.9, 1.0), vec3(0.3, 0.3, 1.0));
		col.rgb = mix(col.rgb, mix(tints[level], tints[min(level + 1, 4)], smoothstep(1.0 - SLIDE_BAND, 1.0, slide)), 0.7);
	}
	gl_FragColor = vec4(col.rgb, 1.0);

	vec4 clip = mWorldViewProj * vec4(hit_local, 1.0);
	gl_FragDepth = clip.z / clip.w * 0.5 + 0.5;
}
