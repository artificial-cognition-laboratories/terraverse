uniform lowp vec4 fogColor;
uniform float fogDistance;
uniform float farBehind;     // 1: the backdrop pass, whose depth is cleared after it
uniform float farUnder;      // 1: the pass under the near world (its cracks): land only, its plants are its own
uniform float farCut;        // the near world's range from the eye (scene units), for the haze
// The near world's map block columns in the tile's region (far/mask.h): where
// it draws, the far land isn't.
uniform sampler2D baseTexture;  // a texel a column: 32 bits, the blocks from farMaskBase it has (r lowest)
uniform sampler2D texture1;     // the columns whose near plants are drawn (far/mask.h: Face::plants)
#define farPlanted texture1
uniform float farMask;          // 1: the tile's region has some
uniform vec2 farMaskShift;      // the tile's grid position to the mask's, cells
uniform vec2 farMaskSize;       // texels of it used (from its corner)
const float MASK_TEXELS = 256.0; // its textures' side (far/mask.cpp: MOST)
uniform float farMaskBase;      // the block of a texel's lowest bit
uniform float farRange;         // past this from the eye nothing's drawn: a coarse tile reaching past it
                                // ends where its finer ones do (scene units)
uniform float farShowMask;      // 1: what the mask drops painted magenta instead (far_view_debug_mask)
uniform float farLayer;         // a height over the sea to the map's y, just under a face on it
uniform float farShare;      // 0 in the air's haze .. 1 above the air, seeing the planet
uniform highp vec4 farPlace; // the eye: map x, z (blocks), altitude (m), unused
uniform float farAir;        // m: the air's scale height
uniform float farLevel;      // far_view_debug_levels: the tile's level, to tint it by; −1 none
uniform mediump sampler2DArray texture3; // the blocks' grain (far/grain.h): brightness over the mean, halved
uniform highp sampler2D texture2; // the tile's shape (far/tiles/boxes.h): its plants in rows PLANTS..
uniform float farCell;            // its cells' size (blocks)
uniform highp vec2 farBlocks;     // its first block, on its grid (wrapped far past any planet's: TileKey::painted)
#include "lighting.glsl"
#include "water.glsl"
const int TILE = 32, PLANTS = 99; // Boxes::PLANTS
// a smooth tile (sprint 166, Boxes::smooth): coloured here, by the cell under each pixel and how steep it is there
uniform float farSmooth;
uniform highp vec4 farOrigin;     // (the vertex shader's: each cell's tint's noise)
uniform float farTint;
uniform float farScale;
const float SIDE = 4096.0;        // a block's grain layers: top + side · SIDE (far/grain.h)
const float STEEP_FROM = 0.12, STEEP_TO = 0.3; // turned this far from level (1 − cos: ~28° .. ~45°), its top's colour gives way to its side's
#include "variation.glsl"

// a hue a level, round the wheel, so neighbouring levels differ
vec3 levelTint(float level)
{
	vec3 k = mod(vec3(0.0, 2.0, 4.0) + level * 1.7, 6.0);
	return clamp(abs(k - 3.0) - 1.0, 0.0, 1.0);
}

VARYING_ lowp vec4 varColor;
VARYING_ highp float varSeen;  // how far off it's seen, scene units
VARYING_ highp vec3 eyeVec;
VARYING_ highp float varAltitude;
VARYING_ lowp float varPlant;   // 1: a plant's
VARYING_ highp vec2 varLocal;
VARYING_ lowp float varSkirt;
VARYING_ lowp vec3 varDay;
VARYING_ highp vec2 varGrid;
VARYING_ highp float varLayer;
VARYING_ highp vec2 varUV;
VARYING_ lowp float varTop;
VARYING_ mediump float varSteep;
VARYING_ highp vec3 varNormal;
VARYING_ mediump float varOpen;
VARYING_ mediump float varVisible;
VARYING_ mediump vec3 varSun;
VARYING_ mediump float varDeep;
VARYING_ lowp vec3 varUnder;
VARYING_ highp vec3 varToEye;

// 0xRRGGBB as a float holds it (Boxes)
vec3 unpacked(float v)
{
	return vec3(floor(v / 65536.0), mod(floor(v / 256.0), 256.0), mod(v, 256.0)) / 255.0;
}

// the tile's plants at a cell (its shape's rows PLANTS..: far::paintedPlants)
vec4 plantsAt(ivec2 c)
{
	return texelFetch(texture2, ivec2(c.x, PLANTS + c.y), 0);
}

// The plants smaller than a tile's voxels, painted (sprint 152): its undergrowth, and crowns too low for a voxel of its
// size (its taller crowns are its voxels: far::canopy), drawn a block at a time from its cells' fields
// (far::paintedPlants), so they look as the near world's from afar at every level: on each block a plant or none, as
// often as their share. Sharp-edged, each pixel a plant or not, till a pixel spans a few blocks: past that the pixel's
// their mean (never a cell's: no cell shows, its fields blended between the four round each pixel). Twin of
// planet_lit_shader's: change both.
uint plantHash(ivec2 s, uint salt)
{
	uint h = uint(s.x) * 0x8da6b343u ^ uint(s.y) * 0xd8163841u ^ salt;
	h ^= h >> 16;
	h *= 0x7feb352du;
	h ^= h >> 15;
	h *= 0x846ca68bu;
	h ^= h >> 16;
	return h;
}

vec3 plantColour(float v)
{
	return vec3(floor(v / 65536.0), mod(floor(v / 256.0), 256.0), mod(v, 256.0)) / 255.0;
}

// A tile's plants at `at` (cells from its corner), between the four cells round it that are there (a cell by a gap in
// its grid stretches over it: the gap's no land, not land bare), each by how much grows there: the share of blocks
// they cover, and in `colour` theirs
float plantsBetween(vec2 at, out vec3 colour)
{
	vec2 p = at - 0.5;
	ivec2 i0 = ivec2(floor(p));
	vec2 f = p - vec2(i0);
	float share = 0.0, there = 0.0, weight = 0.0;
	colour = vec3(0.0);
	for (int k = 0; k < 4; k++) {
		ivec2 o = ivec2(k & 1, k >> 1);
		vec4 t = plantsAt(clamp(i0 + o, ivec2(0), ivec2(TILE - 1)));
		float w = (o.x == 1 ? f.x : 1.0 - f.x) * (o.y == 1 ? f.y : 1.0 - f.y) * t.a;
		there += w;
		share += w * t.r;
		if (t.r > 0.0) {
			colour += w * t.r * plantColour(t.g);
			weight += w * t.r;
		}
	}
	if (weight > 0.0)
		colour /= weight;
	return there > 0.0 ? share / there : 0.0;
}

const float CROWN_SPAN = 1024.0; // far::CROWN_SPAN

// A cell's crown voxels' span over its ground (blocks: bottom, top; far::paintedPlants' third), none (1, 0): past the
// tile, or none there
vec2 crownAt(ivec2 c)
{
	if (any(lessThan(c, ivec2(0))) || any(greaterThanEqual(c, ivec2(TILE))))
		return vec2(1.0, 0.0);
	float v = plantsAt(c).b;
	if (v < 0.5)
		return vec2(1.0, 0.0);
	v -= 1.0;
	return vec2(mod(v, CROWN_SPAN), floor(v / CROWN_SPAN));
}

// What a tile's crowns take of the light on its ground at `at` (cells from its corner), sun the star in its frame
// (varSun), as the near world's canopy and shadow map do (sprint 167): x how much of the sky (its crowns over it,
// blended between the four cells round it, so their edges are soft), y the star (its ray through a crown, tried at
// a few heights over the ground, where the crowns are)
const float CROWN_HEIGHTS[5] = float[5](2.5, 5.0, 8.5, 13.0, 19.0); // blocks over the ground
vec2 crownsOver(vec2 at, vec3 sun)
{
	vec2 p = at - 0.5;
	ivec2 i0 = ivec2(floor(p));
	vec2 f = p - vec2(i0);
	vec4 has;
	for (int k = 0; k < 4; k++) {
		vec2 span = crownAt(i0 + ivec2(k & 1, k >> 1));
		has[k] = span.y >= span.x ? 1.0 : 0.0;
	}
	float cover = mix(mix(has.x, has.y, f.x), mix(has.z, has.w, f.x), f.y);
	float shadow = 0.0;
	float across = length(sun.xy);
	if (sun.z > 0.02 && across > 1e-3) {
		vec2 way = sun.xy / across;
		float run = across / sun.z; // blocks along a block up
		for (int s = 0; s < 5; s++) {
			float h = CROWN_HEIGHTS[s];
			vec2 span = crownAt(ivec2(floor(at + way * h * run / farCell)));
			shadow = max(shadow, step(span.x, h) * step(h, span.y + 1.0));
		}
	}
	return vec2(cover, shadow);
}

// `ground` with a tile's plants painted over it at `at` (cells from the tile's corner), `block` there (blocks, on the
// tile's grid's lattice); `pixel` blocks a pixel covers there
vec3 plants(vec3 ground, vec2 at, vec2 block, float pixel, vec3 light)
{
	vec3 plant;
	float share = plantsBetween(at, plant);
	if (share <= 0.0)
		return ground;
	plant *= light;
	vec3 mean = mix(ground, plant, share);
	float own = 1.0 - smoothstep(1.5, 3.0, pixel);
	if (own <= 0.0)
		return mean;
	uint h = plantHash(ivec2(floor(block)), 0x51ed270bu);
	float here = float(h & 0xffffu) / 65536.0 < share ? 1.0 : 0.0;
	vec3 seen = plant * (0.85 + 0.3 * float((h >> 16) & 15u) / 15.0); // (each its own shade)
	return mix(mean, mix(ground, seen, here), own);
}

const float BS = 10.0;              // scene units per block
const float CLEAR = 3.0 / 60000.0;  // per m: the air's haze through clear air, at the sea
const vec3 AIR = vec3(0.55, 0.68, 0.85); // the colour of lit air seen from above

// How much air a straight line from the eye's height to `altitude` passes
// through, per metre of it, against air at the sea.
float airmass(float eye, float altitude)
{
	float rise = altitude - eye;
	float low = exp(-min(eye, altitude) / farAir);
	if (abs(rise) < 1.0)
		return low;
	return low * (1.0 - exp(-abs(rise) / farAir)) * farAir / abs(rise);
}

void main(void)
{
	// (the grain's footprint taken first, before any branch or discard: in one only some pixels take, derivatives are
	// undefined)
	vec2 across = dFdx(varUV), down = dFdy(varUV);
	// the near world's blocks are the land in its columns: in a block it
	// has, the far land isn't drawn
	if (varSeen > farRange)
		discard;
	if (farUnder > 0.5 && varPlant > 0.5)
		discard;
	// (a canopy's dropped by the mask alone, as the land is: where the near world's columns are, its own trees stand;
	// by the near world's range instead, it went before they came, and left a ring of bare ground)
	// (the land in the main pass, skirts only behind it: each pass is given
	// only its own triangles, far/tiles/sides.h)
	if (farMask > 0.5) {
		vec2 column = floor((varGrid + farMaskShift) / 16.0);
		float bit = floor((varAltitude + farLayer) / 16.0) - farMaskBase;
		// a plant in a column whose near plants are drawn, at any height: its own plants stand there (and the air over
		// its ground isn't in its blocks: a far crown stood up in it, seen only against the sky). Only once they're
		// drawn: dropped where the near world's ground was, the far trees went before the near ones came
		if (varPlant > 0.5 && all(greaterThanEqual(column, vec2(0.0))) && all(lessThan(column, farMaskSize))) {
			if (texture2D(farPlanted, (column + 0.5) / MASK_TEXELS).r > 0.5)
				discard;
		}
		bool inside = all(greaterThanEqual(column, vec2(0.0))) && all(lessThan(column, farMaskSize));
		// a coarse tile (a stand-in) in a column the near world has, at any height: that land's the near world's,
		// and a block of it not drawn yet waits for its mesh, or the far view's finest tile (far/mask.h: Mask::covers),
		// never a coarse cell's heights, a hill's mean tens of blocks off its ground, standing over it as a slab
		// (sprint 164). Where the near world has nothing of a column, it stays what's there till the land comes
		if (inside && farCell > 1.5 && farUnder < 0.5 && any(greaterThan(texture2D(baseTexture, (column + 0.5) / MASK_TEXELS), vec4(0.0)))) {
			if (farShowMask < 0.5)
				discard;
			gl_FragColor = vec4(0.0, 1.0, 1.0, 1.0);
			return;
		}
		if (inside && bit >= 0.0 && bit < 32.0) {
			vec4 near = texture2D(baseTexture, (column + 0.5) / MASK_TEXELS);
			float channel = bit < 8.0 ? near.r : bit < 16.0 ? near.g : bit < 24.0 ? near.b : near.a;
			float byte = floor(channel * 255.0 + 0.5);
			if (mod(floor(byte / exp2(mod(bit, 8.0))), 2.0) > 0.5) {
				if (farShowMask < 0.5)
					discard;
				gl_FragColor = vec4(1.0, 0.0, 1.0, 1.0);
				return;
			}
		}
	}

	// lit as the near world is (lighting.glsl), a pixel at a time: no shadow map out here, the land's own horizon
	// for one (sunOver)
	// (its openness the land round it leaves: a smooth tile's, worked out with it, far/tiles/smooth.h)
	// (and its ground's light under its crowns: crownsOver)
	vec2 crowns = varPlant < 0.5 && varTop > 0.5 ? crownsOver((varGrid + 0.5) / farCell, varSun) : vec2(0.0);
	vec3 light = lightOn(varNormal, vec3(varOpen), 1.0, varVisible * (1.0 - crowns.y), crowns.x, varPlant > 0.5);
	// a crown's colour drifting across the land as the near plants' do (variation.glsl: by its block on the grid), so
	// the near and far woods are one green where they meet (sprint 178)
	vec3 own = varPlant > 0.5 ? varColor.rgb * driftOf(varColor.rgb, farBlocks + varLocal) : varColor.rgb;
	vec4 col = vec4(own * light, 1.0);
	float layer = varLayer;
	float steep = 0.0; // a smooth tile's: 0 its top's colour .. 1 its side's
	// water (sprint 169): how deep (−1 dry), its own colour, what's under it; a box top's from its vertices
	float deep = varDeep;
	vec3 water = varColor.rgb, under = varUnder;
	if (farSmooth > 0.5 && varPlant < 0.5) {
		// (its land's vertices carry no colour of their own; its plants, drawn with it, theirs as ever)
		ivec2 c = clamp(ivec2(floor((varGrid + 0.5) / farCell)), ivec2(0), ivec2(TILE - 1));
		vec4 own = texelFetch(texture2, c, 0);
		if (own.a < -1.5) { // (a wet cell's: Boxes::upload, −2 − blocks)
			deep = -2.0 - own.a;
			water = unpacked(own.b);
			under = unpacked(own.g);
		}
		steep = smoothstep(STEEP_FROM, STEEP_TO, varSteep);
		col.rgb *= mix(unpacked(own.g), unpacked(own.b), steep);
		// each cell a touch lighter or darker, as a box is (the vertex shader's boxVertex)
		vec2 cell = vec2(c) + farOrigin.xy + vec2(farOrigin.z * 7919.0, farOrigin.w * 104729.0);
		float noise = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453) * 2.0 - 1.0;
		float pixels = farCell * farScale / max(varSeen / BS, 1e-3);
		col.rgb *= 1.0 + farTint * noise * smoothstep(1.5, 4.0, pixels);
		layer = own.a < 0.0 ? -1.0 : steep > 0.5 ? floor(own.a / SIDE) : mod(own.a, SIDE);
	}
	// the block's texture's grain over the cell's colour: its own near, fading to none (the mean) as its texels
	// shrink under a pixel (its array has no mipmaps: where they'd average it, it's faded)
	if (layer >= 0.0) {
		float texels = max(length(across), length(down)) * 16.0; // a pixel's footprint, texels (Grain::SIZE)
		float grain = textureLod(texture3, vec3(fract(varUV), floor(layer + 0.5)), 0.0).r * 2.0;
		col.rgb = clamp(col.rgb * mix(grain, 1.0, smoothstep(0.5, 1.0, texels)), 0.0, 1.0);
	}
	// its plants, painted on its tops (a smooth tile's where it's not steep)
	if (varTop > 0.5) {
		vec3 painted = plants(col.rgb, varUV / farCell, farBlocks + varUV, max(length(across), length(down)), light);
		// drifting across the land as the near's (variation.glsl)
		painted *= driftOf(painted, farBlocks + varUV);
		col.rgb = mix(painted, col.rgb, steep);
	}
	// water lit as the near's (water.glsl): the sky mirrored, the star's glint, what's under showing as deep as it is.
	// Too far for its ripples; its surface the planet's own way up, so the horizon's sea mirrors the sky low down
	if (deep >= 0.0 && steep < 0.5) {
		vec4 look = waterLook(normalize(varNormal), normalize(varToEye), water, deep, varOpen, varVisible);
		col.rgb = look.rgb + (1.0 - look.a) * under * light;
	}
	// (a stand-in, behind the rest: darker)
	// (far_view_debug_levels: unfogged, so a tile far off still shows its tint; a skirt white)
	if (farLevel >= 0.0) {
		col.rgb = varSkirt > 0.5 ? vec3(1.0) : mix(col.rgb, levelTint(farLevel), 0.6) * (farBehind > 0.5 ? 0.45 : 1.0);
		gl_FragColor = vec4(col.rgb, 1.0);
		return;
	}
	float dist = length(eyeVec);

	// the fog only over the last of the view's reach, so it ends in the sky's
	// colour, not a line (high up there's no edge: the planet's all there).
	// The near world's fog, all of the reach from 40% of it, hid land a few
	// kilometres off.
	float clarity = 1.0 - smoothstep(0.75, 1.0, dist / fogDistance);
	clarity = mix(clarity, 1.0, farShare);
	// ... and the air: haze through the air the sight line crosses, as
	// through real clear air at every height, so kilometres read as
	// kilometres (tens of them seen on a clear day) and the air thins as you
	// climb. (It once built over the far view's reach near the ground: half
	// gone 4 km off.)
	float past = max(varSeen - farCut, 0.0) / BS;
	float through = mix(past, dist / BS, farShare);
	float haze = exp(-CLEAR * through * airmass(farPlace.z, max(varAltitude, 0.0)));

	// near the ground the haze is the sky's fog; from above, lit air
	float fogColorMax = max(max(fogColor.r, fogColor.g), fogColor.b);
	if (fogColorMax < 0.0000001) fogColorMax = 1.0;
	vec4 fog = fogColor * pow(fogColor / fogColorMax, vec4(2.0 * clarity * haze));
	vec3 air = mix(fog.rgb, AIR * varDay, farShare);
	col.rgb = mix(fog.rgb, col.rgb, clarity);
	col.rgb = mix(air, col.rgb, haze);
	gl_FragColor = vec4(col.rgb, 1.0);
}
