#ifdef FAR_EARLY
// A tile clear of the near world's columns and of the range's end (far/view_draw.cpp): nothing of it's discarded, so
// its depth is tested before it's shaded, and what's behind the land already drawn costs nothing (2026-12-23)
layout(early_fragment_tests) in;
#endif
uniform lowp vec4 fogColor;
uniform float fogDistance;
uniform float farBehind;     // 1: the backdrop pass, whose depth is cleared after it
#ifdef FAR_COUNT
// (only when asked: a shader writing a buffer runs even where its depth or stencil fails, unless its tests are early,
// so every discarding pass under the near world was shaded whole, its stencil tested after, till 2026-12-23)
uniform float farCounting;   // 1: each pixel shaded counted, by pass (far/batch/pixels.h: far_view_count_pixels)
layout(std430, binding = 4) buffer FarPixels { uint farPixels[2]; };
#endif
uniform float farSkip;       // far_view_skip: parts of the shading left out, to time each (a bit each: SKIP_*)
uniform float farUnder;      // 1: the pass under the near world (its cracks): land only, its plants are its own
uniform float farCut;        // the near world's range from the eye (scene units), for the haze
// The near world's map block columns in the tile's region (far/mask.h): where
// it draws, the far land isn't.
uniform sampler2D baseTexture;  // a texel a column: 32 bits, the blocks from farMaskBase it has (r lowest)
uniform sampler2D texture1;     // the columns whose near plants are drawn (far/mask.h: Face::plants)
#define farPlanted texture1
uniform float farMask;          // 1: the tile's region has some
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
uniform mediump sampler2DArray texture3; // the blocks' grain (far/grain.h): brightness over the mean, halved
#include "lighting.glsl"
#define FAR_TILE_VARYINGS
#include "far_tiles.glsl"
#include "water.glsl"
// a smooth tile (sprint 166, Boxes::smooth): coloured here, by the cell under each pixel and how steep it is there
uniform float farTint;
uniform float farBoxes; // 1: these are the boxes (a top coloured by the cell under each pixel)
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
float varAltitude;
float varPlant;   // 1: a plant's
vec2 varLocal;
float varSkirt;
vec2 varGrid;
float varLayer;
vec2 varUV;
float varTop;
float varSteep;
VARYING_ highp vec3 varNormal;
VARYING_ mediump float varOpen;
VARYING_ mediump float varVisible;
vec3 varFace;
vec4 varCrown;
VARYING_ mediump vec3 varSun;
float varDeep;
vec3 varUnder;
VARYING_ highp vec3 varToEye;
// Handed to the pixels packed, as few values as it can (2026-12-23: what's handed across costs, not what the pixels do
// with it: the far land's shading was 2.2 ms with them all, 0.6 with its colour alone). A plant's and the land's never
// meet in one triangle, so they share: land (grid, altitude, layer), (uv, steep, deep), under; a plant crown, (face,
// local x), (local y). Its kind's flags one value (plant 1, skirt 2, top 4), the same over a triangle. The names below
// are as they were, plain values here: packed at the end of main (vertex), unpacked at its start (fragment)
VARYING_ highp vec4 varPackA;
VARYING_ highp vec4 varPackB;
VARYING_ highp vec3 varPackC;
flat VARYING_ lowp float varFlags;

// 0xRRGGBB as a float holds it (Boxes)
vec3 unpacked(float v)
{
	return vec3(floor(v / 65536.0), mod(floor(v / 256.0), 256.0), mod(v, 256.0)) / 255.0;
}

// the tile's plants at a cell (its shape's plants' rows: far::paintedPlants); none, none there
vec4 plantsAt(ivec2 c)
{
	return farPlantsRow < 0 ? vec4(0.0) : shapeAt(ivec2(c.x, farPlantsRow + c.y));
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
// (three heights, 2026-12-23: five read a cell each, for every pixel of ground)
const float CROWN_HEIGHTS[3] = float[3](3.0, 8.5, 16.0); // blocks over the ground
// A cell's canopy: which of the nine round it have a crown (Boxes::CANOPY_X), bit (dy + 1) · 3 + dx + 1
int canopyAt(ivec2 c)
{
	if (farPlantsRow < 0)
		return 0;
	int n = c.y * TILE + c.x, t = n / 4;
	return int(shapeAt(ivec2(TILE + t % (SHAPE_W - TILE), farPlantsRow + t / (SHAPE_W - TILE)))[n % 4] + 0.5);
}
vec2 crownsOver(vec2 at, vec3 sun)
{
	vec2 p = at - 0.5;
	ivec2 i0 = ivec2(floor(p));
	vec2 f = p - vec2(i0);
	// the four cells round it from the canopy of the one it's on: one read, not four (2026-12-23)
	ivec2 home = clamp(ivec2(floor(at)), ivec2(0), ivec2(TILE - 1));
	int bits = canopyAt(home);
	vec4 has;
	for (int k = 0; k < 4; k++) {
		ivec2 r = i0 + ivec2(k & 1, k >> 1) - home;
		has[k] = all(lessThanEqual(abs(r), ivec2(1))) ? float((bits >> ((r.y + 1) * 3 + r.x + 1)) & 1) : 0.0;
	}
	float cover = mix(mix(has.x, has.y, f.x), mix(has.z, has.w, f.x), f.y);
	float shadow = 0.0;
	float across = length(sun.xy);
	if (sun.z > 0.02 && across > 1e-3) {
		vec2 way = sun.xy / across;
		float run = across / sun.z; // blocks along a block up
		for (int s = 0; s < 3; s++) {
			float h = CROWN_HEIGHTS[s];
			vec2 span = crownAt(ivec2(floor(at + way * h * run / farCell)));
			shadow = max(shadow, step(span.x, h) * step(h, span.y + 1.0));
		}
	}
	return vec2(cover, shadow);
}

// Whether a crown's pixel stands in another crown's shadow, as the near world's shadow map has it (2026-12-23): its
// ray to the star (sun, the tile's frame) marched through the tile's crown spans, a voxel a step and up to
// CROWN_REACH blocks over it. `at`: where it is on the grid (blocks), how high over its cell's ground, its own cell
// (left out: its own column's shade is the sky's, plant_faces.cpp). The ground's taken as level round it, as
// crownsOver takes it; past the tile's edge there are no crowns
const float CROWN_REACH = 24.0;
const int SHADOW_STEPS = 4;      // a crown pixel's march toward the star, two voxels a step (eight one, till 2026-12-23)
const float SHADOWS_UPTO = 4.0;  // cells (blocks) past which crowns are rounded masses, unmarched (plant_faces.cpp: ROUNDED_FROM's side)
uniform float farLeafGaps; // plants_leaf_gaps: the near crowns' leaves left out, the sun through a crown in flecks
float crownShadow(vec4 at, vec3 sun)
{
	// (a rounded crown's a mass, lit by its sky alone: past cells of SHADOWS_UPTO blocks no march, its pixels too
	// many, each a few voxels' worth, 2026-12-23: the march was most of the far view's time over a forest)
	if (sun.z <= 0.02 || farCell > SHADOWS_UPTO)
		return 0.0; // (the land's own horizon has it: varVisible)
	float across = length(sun.xy);
	vec2 way = across > 1e-3 ? sun.xy / across : vec2(0.0);
	float run = across / sun.z; // blocks along a block up
	// a voxel a step, along the ray's longer way (across or up), no more than SHADOW_STEPS
	float rise = 2.0 * farCell / max(run, 1.0);
	int own = int(at.w + 0.5);
	ivec2 home = ivec2(own % TILE, own / TILE);
	for (int s = 1; s <= SHADOW_STEPS; s++) {
		float up = rise * float(s);
		if (up > CROWN_REACH)
			break;
		ivec2 c = ivec2(floor((at.xy + way * up * run) / farCell));
		if (c == home)
			continue;
		if (any(lessThan(c, ivec2(0))) || any(greaterThanEqual(c, ivec2(TILE))))
			break; // (past the tile: no crowns known)
		vec2 span = crownAt(c);
		float h = at.z + up;
		// (no darker than the near world's shadow under a crown: its leaves' gaps let that much sun by, 2026-12-23)
		if (h >= span.x && h <= span.y)
			return 1.0 - farLeafGaps;
	}
	return 0.0;
}

// A crown voxel's own shade, −1..1 times how much (2026-12-23: once baked into its vertices, far/land/plant_faces.cpp,
// so no two faces matched to merge): by which voxel the pixel's on, its place a little into it off its face, on its
// level's grid. As much as plant_faces.cpp's SHADE, less where crowns are lit flat (FLAT_UPTO .. ROUNDED_FROM)
const float VOXEL_SHADE = 0.12, FLAT_SHADE = 0.35, FLAT_UPTO = 2.0, ROUNDED_FROM = 8.0;
float crownShade(vec4 at, vec3 face)
{
	vec3 p = vec3(farBlocks.x + at.x, at.z, farBlocks.y + at.y) - face * (0.25 * farCell);
	ivec3 v = ivec3(floor(p / farCell));
	uint h = uint(v.x) * 0x8da6b343u ^ uint(v.z) * 0xd8163841u ^ uint(v.y) * 0xcb1ab31fu ^ uint(farCell) * 0x9e3779b9u;
	h ^= h >> 15u;
	h *= 0x2c1b3c6du;
	h ^= h >> 12u;
	float rounded = clamp((log2(farCell) - log2(FLAT_UPTO)) / (log2(ROUNDED_FROM) - log2(FLAT_UPTO)), 0.0, 1.0);
	return (float(h & 0xffffu) / 32767.5 - 1.0) * VOXEL_SHADE * (FLAT_SHADE + (1.0 - FLAT_SHADE) * rounded);
}

// `ground` with a tile's plants painted over it at `at` (cells from the tile's corner), `block` there (blocks, on the
// tile's grid's lattice); `pixel` blocks a pixel covers there
vec3 plants(vec3 ground, vec2 at, vec2 block, float pixel, vec3 light)
{
	vec3 plant;
	// (a pixel over more than a cell: the blend between cells is under it, its own cell's enough: one read, not four)
	float share;
	if (pixel > 2.0 * farCell) {
		vec4 t = plantsAt(clamp(ivec2(floor(at)), ivec2(0), ivec2(TILE - 1)));
		share = t.a > 0.0 ? t.r : 0.0;
		plant = plantColour(t.g);
	} else {
		share = plantsBetween(at, plant);
	}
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

const int SKIP_CROWNS_OVER = 1, SKIP_CROWN_SHADOW = 2, SKIP_LIGHT = 4, SKIP_DRIFT = 8, SKIP_SMOOTH = 16, SKIP_GRAIN = 32,
	SKIP_PLANTS = 64, SKIP_WATER = 128, SKIP_FOG = 256, SKIP_ALL = 512;
bool skipped(int part)
{
	return (int(farSkip + 0.5) & part) != 0;
}

void main(void)
{
	farTileIn();
	{
		int flags = int(varFlags + 0.5);
		varPlant = float(flags & 1);
		varSkirt = float((flags >> 1) & 1);
		varTop = float((flags >> 2) & 1);
		bool plant = varPlant > 0.5;
		varCrown = plant ? varPackA : vec4(0.0, 0.0, 0.0, -1.0);
		varGrid = plant ? vec2(0.0) : varPackA.xy;
		varAltitude = plant ? 0.0 : varPackA.z;
		varLayer = plant ? -1.0 : varPackA.w;
		varFace = plant ? varPackB.xyz : vec3(0.0, 1.0, 0.0);
		varUV = plant ? vec2(0.0) : varPackB.xy;
		varSteep = plant ? 0.0 : varPackB.z;
		varDeep = plant ? -1.0 : varPackB.w;
		varLocal = plant ? vec2(varPackB.w, varPackC.x) : vec2(0.0);
		varUnder = plant ? vec3(0.0) : varPackC;
	}
#if defined(FAR_COUNT) && !defined(FAR_DEPTH)
	if (farCounting > 0.5) {
		int pass = int(farUnder + 0.5);
		atomicAdd(farPixels[pass], 1u);
	}
#endif
	// (the grain's footprint taken first, before any branch or discard: in one only some pixels take, derivatives are
	// undefined)
	vec2 across = dFdx(varUV), down = dFdy(varUV);
	// under the near world, only what's below the eye: that pass fills the cracks between its meshes, looked down
	// into. Over the eye it's land the near world doesn't have, never a crack: a hill dug away (the far land is the
	// generator's, from before), its tops and walls seen from inside against the sky, black and green slabs over the
	// eye (2026-12-24). Every variant (its depth pass too), so the depth and shading passes agree
	if (farUnder > 0.5 && varToEye.y < 0.0)
		discard;
	// the near world's blocks are the land in its columns: in a block it
	// has, the far land isn't drawn
#ifndef FAR_EARLY
	if (varSeen > farRange)
		discard;
	// the back slice (a stand-in, a skirt: what fills gaps behind the land) never within the near world's reach: there
	// the land's the near world's, and a stand-in round the eye only ever showed as wedges (2026-12-24). (Not in the
	// early variant: its tiles are clear of the near world's columns, never round the eye)
	if ((varSkirt > 0.5 || farBehind > 0.5) && varSeen < farCut)
		discard;
	if (farUnder > 0.5 && varPlant > 0.5)
		discard;
	// (a canopy's dropped by the mask alone, as the land is: where the near world's columns are, its own trees stand;
	// by the near world's range instead, it went before they came, and left a ring of bare ground)
	// (the land in the main pass, skirts only behind it: each pass is given
	// only its own triangles, far/tiles/sides.h)
	if (farMask > 0.5) {
		// (a plant's own place: its varGrid is 0, every crown of a tile was tried at the tile's corner's column till
		// 2026-12-23. Its grid's as the land's is, a block's middle half a block off its corner: varCrown's not)
		vec2 grid = varPlant > 0.5 && varCrown.w > -0.5 ? varCrown.xy - 0.5 : varGrid;
		vec2 column = floor((grid + farMaskShift) / 16.0);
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
		// (not a plant's: its altitude's not kept, and its column's planted test above is its own)
		if (inside && varPlant < 0.5 && bit >= 0.0 && bit < 32.0) {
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

#endif
#ifdef FAR_DEPTH
	// (the depth pass: what's drawn here is decided, its colour isn't wanted. The shading pass after (FAR_EARLY) runs
	// once a pixel, for what this left nearest: view_draw.cpp)
	gl_FragColor = vec4(0.0);
	return;
#endif
	// lit as the near world is (lighting.glsl), a pixel at a time: no shadow map out here, the land's own horizon
	// for one (sunOver)
	// (its openness the land round it leaves: a smooth tile's, worked out with it, far/tiles/smooth.h)
	// (and its ground's light under its crowns: crownsOver)
	vec2 crowns = varPlant < 0.5 && varTop > 0.5 && !skipped(SKIP_CROWNS_OVER) ? crownsOver((varGrid + 0.5) / farCell, varSun) : vec2(0.0);
	// (a crown's own: the crowns between it and the star)
	float shaded = varPlant > 0.5 && varCrown.w > -0.5 && !skipped(SKIP_CROWN_SHADOW) ? crownShadow(varCrown, varSun) : crowns.y;
	vec3 light = skipped(SKIP_LIGHT) ? vec3(1.0)
		: lightOn(varNormal, vec3(varOpen), 1.0, varVisible * (1.0 - shaded), crowns.x, varPlant > 0.5);
	// a crown's colour drifting across the land as the near plants' do (variation.glsl: by its block on the grid), so
	// the near and far woods are one green where they meet (sprint 178)
	vec3 own = varPlant > 0.5 && !skipped(SKIP_DRIFT) ? varColor.rgb * driftOf(varColor.rgb, farBlocks + varLocal) : varColor.rgb;
	if (varPlant > 0.5 && varCrown.w > -0.5 && !skipped(SKIP_DRIFT))
		own *= 1.0 + crownShade(varCrown, varFace);
	vec4 col = vec4(own * light, 1.0);
	float layer = varLayer;
	float steep = 0.0; // a smooth tile's: 0 its top's colour .. 1 its side's
	// water (sprint 169): how deep (−1 dry), its own colour, what's under it; a box top's from its vertices
	float deep = varDeep;
	vec3 water = varColor.rgb, under = varUnder;
	if (farSmooth > 0.5 && varPlant < 0.5 && !skipped(SKIP_SMOOTH)) {
		// (its land's vertices carry no colour of their own; its plants, drawn with it, theirs as ever)
		ivec2 c = clamp(ivec2(floor((varGrid + 0.5) / farCell)), ivec2(0), ivec2(TILE - 1));
		vec4 own = shapeAt(c);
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
	} else if (farBoxes > 0.5 && varTop > 0.5 && varPlant < 0.5 && !skipped(SKIP_SMOOTH)) {
		// a box's top: by the cell under each pixel, as a smooth tile's, so level tops are drawn merged, a quad over
		// many cells (Boxes, 2026-12-23: a flat sea was a quad a cell, more triangles than pixels), each still its own
		ivec2 c = clamp(ivec2(floor((varGrid + 0.5) / farCell)), ivec2(0), ivec2(TILE - 1));
		vec4 own = shapeAt(c);
		deep = own.a < -1.5 ? -2.0 - own.a : -1.0; // (a wet cell's: Boxes::upload, −2 − blocks)
		water = unpacked(own.b);
		under = unpacked(own.g);
		vec2 cell = vec2(c) + farOrigin.xy + vec2(farOrigin.z * 7919.0, farOrigin.w * 104729.0);
		float noise = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453) * 2.0 - 1.0;
		float pixels = farCell * farScale / max(varSeen / BS, 1e-3);
		col.rgb = (deep < 0.0 ? under : water) * light * (1.0 + farTint * noise * smoothstep(1.5, 4.0, pixels));
		layer = own.a < 0.0 ? -1.0 : mod(own.a, SIDE);
	}
	// the block's texture's grain over the cell's colour: its own near, fading to none (the mean) as its texels
	// shrink under a pixel (its array has no mipmaps: where they'd average it, it's faded)
	// (not read at all where it's faded: most of the far land's pixels)
	float texels = max(length(across), length(down)) * 16.0; // a pixel's footprint, texels (Grain::SIZE)
	if (layer >= 0.0 && texels < 1.0 && !skipped(SKIP_GRAIN)) {
		float grain = textureLod(texture3, vec3(fract(varUV), floor(layer + 0.5)), 0.0).r * 2.0;
		col.rgb = clamp(col.rgb * mix(grain, 1.0, smoothstep(0.5, 1.0, texels)), 0.0, 1.0);
	}
	// its plants, painted on its tops (a smooth tile's where it's not steep)
	if (varTop > 0.5 && !skipped(SKIP_PLANTS)) {
		vec3 painted = plants(col.rgb, varUV / farCell, farBlocks + varUV, max(length(across), length(down)), light);
		// drifting across the land as the near's (variation.glsl)
		painted *= driftOf(painted, farBlocks + varUV) * fieldOf(painted, farBlocks + varUV);
		col.rgb = mix(painted, col.rgb, steep);
	}
	// water lit as the near's (water.glsl): the sky mirrored, the star's glint, what's under showing as deep as it is.
	// Too far for its ripples; its surface the planet's own way up, so the horizon's sea mirrors the sky low down
	if (deep >= 0.0 && steep < 0.5 && !skipped(SKIP_WATER)) {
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
	if (skipped(SKIP_FOG)) {
		gl_FragColor = vec4(col.rgb, 1.0);
		return;
	}
	float dist = varSeen;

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
	vec3 air = farShare > 0.0 ? mix(fog.rgb, AIR * lightOn(vec3(0.0, 1.0, 0.0), vec3(1.0), 1.0, 1.0, 0.0), farShare)
		: fog.rgb;
	col.rgb = mix(fog.rgb, col.rgb, clarity);
	col.rgb = mix(air, col.rgb, haze);
	gl_FragColor = vec4(col.rgb, 1.0);
}
