// The far view on an atlas planet (src/far/layout.cpp, GlobeLayout): its
// tiles are built on the planet, round each tile's middle, and drawn as the
// near world's blocks are (AtlasView: the eye's one map), so no lens here.
// Vertex colours are each face's colour (lit to its corners' levels, as smooth
// lighting does); they're lit here as the near world is (lighting.glsl), in the open. The
// first texture coordinate is the vertex's height over the sea, in blocks; the
// second where it is in its tile's grid, in cells (far/mesh.h), for the mask.
#include "lighting.glsl"
#define FAR_TILE_VARYINGS
#define FAR_TILE_OUT
#include "far_tiles.glsl"
// a tile's place: its planet's frame (the corners', its meshes') turned into the eye's grid, the scene's
// (AtlasView::place). Every way it has, normals and ups, is the planet's: turned by it before it's lit, as the
// star's way (sunWay) is the scene's (sprint 168: lit unturned, the far land faced wherever the planet's frame
// and the eye's grid disagreed, darker than the near land beside it and barely shaded)
// (each tile's its instance's, drawn with the world transform the identity: far/batch/batch.h. Its world, world
// view and world view projection are found at main's start, and read in place of Irrlicht's)
uniform highp mat4 mWorld;
highp mat4 tileWorld, tileWorldView, tileWorldViewProj;
uniform float farBehind; // 1: a stand-in, where a finer tile isn't built yet
uniform float farCut;    // the near world's reach from the eye (scene units)

// The land as boxes the GPU stands (sprint 146, far/tiles/boxes.h): the vertices one buffer of slots for every tile,
// each a face of the tile's own list (faceVertex), placed by the tile's textures. Its plants are still its mesh (far/land/mesh.h: plantMesh).
uniform float farBoxes;          // 1: these are the boxes
uniform float farWater;          // the sea's datum: a height's altitude is its top over it (the mesh's TCoords)
uniform float farTint;           // each cell's brightness, ± this (ground_voxel_tint: the near ground's)
uniform float farScale;          // pixels a block covers a block off: how big a cell is on screen
const float SIDE = 4096.0;       // a block's grain layers: top + side · SIDE (far/grain.h)
const int RIM = 78, SMOOTH = 79, FACES = 125; // Boxes::RIM, SMOOTH, FACES (CORNERS: far_tiles.glsl)
const int KINDS = 9;             // Boxes::KINDS: a top, then walls and skirts east, west, north, south
const int SPAN = 8;              // Boxes::BLOCK: the most cells a merged top spans each way
const float SKIRT = 2.0;         // cells a skirt hangs (land/mesh.cpp)
const float NO = -1e8;           // under this: no cell (Relief::NO)
const float CLOSE = 2.0;         // a coarse tile's cells off the eye kept no higher than it (boxVertex)
const float GRADE = 0.2;         // and past that, rising this many blocks a block off

// The depth range split in two: the land in front, and behind it all, in a
// thin slice at the back, what only fills gaps: a tile's skirts (alpha 0,
// hung below its edges: far/mesh.cpp) and the stand-ins. So they're drawn in
// the land's own pass and draw, yet never cover land (one drawn level with
// the finer land beside it stood over it; a skirt stood as a wall in a gap),
// and keep their own order among themselves.
const float BACK = 0.002; // of the depth range (−1..1), the slice's
const float LEVELS = 16.0; // its parts: a tile level each

const float BS = 10.0;
const float TILTED = 4.0; // past this many of the near world's reaches, a far face is lit by its own way up
VARYING_ lowp vec4 varColor;
vec3 eyeVec; // (its depth's way to the eye: its length is varSeen)
float varAltitude; // m above the sea
VARYING_ highp float varSeen;     // how far off it's seen, scene units
vec2 varGrid;      // in the tile's grid, cells from its corner
float varPlant;     // 1: a plant's (far/land/mesh.cpp: its alpha)
vec2 varLocal;     // where it is on its tile (blocks from its first): a crown's drift, as the near plants'
float varSkirt;     // 1: a skirt (alpha 0), for far_view_debug_levels
float varLayer;    // the face's grain, a layer of far/grain.h's; −1 none
vec2 varUV;        // where on it, blocks (a layer a block, unwrapped: the fragment's mipmap)
float varTop;       // 1: a box's top, where its trees are painted (the fragment's crowns)
float varSteep;   // a smooth tile's: how far it's turned from level (1 − cos), for its colours by slope
VARYING_ highp vec3 varNormal;     // the way it faces, lit by (eased to the eye's up near it: main); none, a plant's
VARYING_ mediump float varOpen;    // how open it is to the sky (a smooth tile's corners': far/tiles/smooth.h); 1 else
VARYING_ mediump float varVisible; // how much of the star clears the land round it (sunOver); 1 else
vec3 varFace;   // a plant's: its face's way in the tile's frame (which voxel a pixel's of: crownShade)
vec4 varCrown;    // a plant's: where it is on the tile's grid (blocks), its height over its cell's ground, its cell (j · TILE + i); w −1 not a plant
VARYING_ mediump vec3 varSun;      // the star in the tile's frame (sunInTile): its grid's i, j and up; a tile's land's
// a box's top on water (sprint 169: lit as the near water, water.glsl): how deep (blocks; −1 dry), what's under it
// (its top's colour as the palette has it); its varColor's then its water's own
float varDeep;
vec3 varUnder;
VARYING_ highp vec3 varToEye;      // from it to the eye, scene axes
// Handed to the pixels packed, as few values as it can (2026-12-23: what's handed across costs, not what the pixels do
// with it: the far land's shading was 2.2 ms with them all, 0.6 with its colour alone). A plant's and the land's never
// meet in one triangle, so they share: land (grid, altitude, layer), (uv, steep, deep), under; a plant crown, (face,
// local x), (local y). Its kind's flags one value (plant 1, skirt 2, top 4), the same over a triangle. The names below
// are as they were, plain values here: packed at the end of main (vertex), unpacked at its start (fragment)
VARYING_ highp vec4 varPackA;
VARYING_ highp vec4 varPackB;
VARYING_ highp vec3 varPackC;
flat VARYING_ lowp float varFlags;
int varTile; // its tile's record (far_tiles.glsl)

vec3 faceUp; // the land's own way up where a box is (boxVertex), the planet's frame; a mesh's: the scene's up (main)

// A box's face's corner (sprint 164, Boxes::faces): the vertex is a slot, the tile's faces read from its shape, a face
// a code (cell · KINDS + kind). What the vertex was when every cell had all nine faces in the buffer:
ivec2 boxCell;   // its cell
vec3 boxCorner;  // its corner (x, z: 0..TILE) and its edge (y: 1 the upper, 0 the lower; a top's 1)
vec3 boxNormal;  // the face's way (a top's up)
float boxAlpha;  // 1 a top or a wall, 0 a skirt
ivec2 boxSpan;   // a top's cells across and down (level tops merged: Boxes), else 1 × 1

// each kind's corners, from its cell's (0, ·, 0): a top, then a side each way (as land/faces.h's Builder::side:
// bottom, top, top, bottom)
const vec3 FACE_CORNERS[20] = vec3[](
	vec3(0, 1, 0), vec3(0, 1, 1), vec3(1, 1, 1), vec3(1, 1, 0),
	vec3(1, 0, 0), vec3(1, 1, 0), vec3(1, 1, 1), vec3(1, 0, 1),
	vec3(0, 0, 1), vec3(0, 1, 1), vec3(0, 1, 0), vec3(0, 0, 0),
	vec3(1, 0, 1), vec3(1, 1, 1), vec3(0, 1, 1), vec3(0, 0, 1),
	vec3(0, 0, 0), vec3(0, 1, 0), vec3(1, 1, 0), vec3(1, 0, 0));
const vec3 FACE_NORMALS[5] = vec3[](vec3(0, 1, 0), vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 0, 1), vec3(0, 0, -1));

void faceVertex()
{
	int slot = int(inTexCoord0.x + 0.5); // (its run's first face is the draw's first: Batch)
	int corner = int(inTexCoord0.y + 0.5);
	int texel = slot / 4;
	int code = int(shapeAt(ivec2(texel % SHAPE_W, FACES + texel / SHAPE_W))[slot % 4] + 0.5);
	// (a merged top's size over its code: Boxes, a block's cells at most each way)
	int span = code / (KINDS * TILE * TILE);
	code -= span * KINDS * TILE * TILE;
	boxSpan = ivec2(span / SPAN + 1, span % SPAN + 1);
	int cell = code / KINDS, kind = code % KINDS;
	int shape = kind == 0 ? 0 : (kind - 1) % 4 + 1;
	boxCell = ivec2(cell % TILE, cell / TILE);
	boxCorner = FACE_CORNERS[shape * 4 + corner] * vec3(boxSpan.x, 1.0, boxSpan.y) + vec3(boxCell.x, 0.0, boxCell.y);
	boxNormal = FACE_NORMALS[shape];
	boxAlpha = kind >= 5 ? 0.0 : 1.0;
}

// a neighbour's top past a cell's side: in the tile, or its rim's
float beside(ivec2 c, ivec2 n)
{
	ivec2 b = c + n;
	if (b.x >= 0 && b.y >= 0 && b.x < TILE && b.y < TILE)
		return shapeAt(b).r;
	vec4 rim = shapeAt(ivec2(n.x != 0 ? c.y : c.x, RIM));
	return n.x > 0 ? rim.r : n.x < 0 ? rim.g : n.y > 0 ? rim.b : rim.a;
}

// A place among the corners (cells from the tile's corner, 0..TILE), between the four round it: one of the
// corners (which 0: where height 0 is; 1: a block up)
vec3 cornerAt(vec2 at, int which)
{
	ivec2 i = ivec2(min(floor(at), vec2(TILE - 1)));
	vec2 f = at - vec2(i);
	vec3 a = cornerTexel(i, which), b = cornerTexel(i + ivec2(1, 0), which);
	vec3 c = cornerTexel(i + ivec2(0, 1), which), d = cornerTexel(i + ivec2(1, 1), which);
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// 0xRRGGBB as a float holds it (Boxes)
vec3 unpacked(float v)
{
	return vec3(floor(v / 65536.0), mod(floor(v / 256.0), 256.0), mod(v, 256.0)) / 255.0;
}

// A coarse top's height near the eye, pressed down to it (boxVertex says why): a place on the planet p, its way up
// `up` (a block's length), its height h
float pressed(vec3 p, vec3 up, float h)
{
	vec3 at0 = (tileWorldView * vec4((p + up * h) * BS, 1.0)).xyz;
	vec3 way = normalize(mat3(tileWorldView) * up);
	float rise = dot(at0, way) / BS; // its top over the eye, blocks
	float off = length(at0 - way * dot(at0, way)) / BS;
	float allowed = max(off - CLOSE * farCell, 0.0) * GRADE;
	return h - max(rise - allowed, 0.0);
}

// A smooth tile's vertex (sprint 166): a corner, at the mean of its cells' ground (or their water), pressed down near
// the eye as a box's top is; a skirt's foot hung below. Its height and way out are its SMOOTH texel (Boxes), so a
// vertex is three reads. Its colour's the light alone: the fragment colours it by its cell and its slope
// How much of the star clears the land round a smooth tile's corner (step 3, sprint 167): its horizon the way the star
// is (far/tiles/smooth.h: eight ways, a byte each, the land's highest over its level), between the two ways either
// side of it, against how high the star stands. Eased over a couple of degrees, as the sun's disc and the corners'
// spacing blur it.
const float HALF_PI = 1.5707963;
const float SUN_EDGE = 0.035; // radians either side
float wayByte(vec3 ways, int w)
{
	float v = floor(ways[w / 3] + 0.5);
	return mod(floor(v / exp2(float(8 * (w % 3)))), 256.0);
}
// the star in a tile's own frame at its corner k (0..TILE): along its grid's i, its j (along the ground), and up
vec3 sunInTile(ivec2 k)
{
	ivec2 on = min(k, ivec2(TILE - 1));
	vec3 up = normalize(cornerTexel(ivec2(k.x, k.y), 1));
	vec3 across = cornerTexel(ivec2(on.x + 1, k.y), 0) - cornerTexel(ivec2(on.x, k.y), 0);
	vec3 along = cornerTexel(ivec2(k.x, on.y + 1), 0) - cornerTexel(ivec2(k.x, on.y), 0);
	vec3 i = normalize(across - up * dot(across, up));
	vec3 j = normalize(along - up * dot(along, up) - i * dot(along, i));
	vec3 sun = transpose(mat3(tileWorld)) * sunWay; // (into the planet's frame, as the corners are)
	return vec3(dot(sun, i), dot(sun, j), dot(sun, up));
}

// a smooth tile's corner's horizon texel (its second: far/tiles/smooth.h)
vec4 shadeAt(ivec2 k)
{
	int at = 2 * (k.y * (TILE + 1) + k.x) + 1;
	return shapeAt(ivec2(at % SHAPE_W, SMOOTH + at / SHAPE_W));
}

// sun: sunInTile's
float sunOver(vec3 ways, vec3 sun)
{
	float high = asin(clamp(sun.z, -1.0, 1.0));
	if (high <= -SUN_EDGE)
		return 0.0;
	float turn = atan(sun.y, sun.x) / (HALF_PI / 2.0); // eighths, from +i toward +j
	turn = mod(turn + 8.0, 8.0);
	int a = int(floor(turn)) % 8;
	float horizon = mix(wayByte(ways, a), wayByte(ways, (a + 1) % 8), fract(turn)) / 255.0 * HALF_PI;
	return smoothstep(horizon - SUN_EDGE, horizon + SUN_EDGE, high);
}

vec4 smoothVertex(out vec4 color, out float altitude, out vec2 grid, out float layer, out vec2 uv, out vec3 normal)
{
	ivec2 k = ivec2(inTexCoord0.xy + 0.5);
	int at = 2 * (k.y * (TILE + 1) + k.x); // (two texels a corner: far/tiles/smooth.h)
	vec4 own = shapeAt(ivec2(at % SHAPE_W, SMOOTH + at / SHAPE_W));
	vec4 shade = shadeAt(k);
	varOpen = shade.a;
	vec3 p = cornerTexel(ivec2(k.x, k.y), 0);
	vec3 up = cornerTexel(ivec2(k.x, k.y), 1);
	varSun = sunInTile(k);
	varVisible = sunOver(shade.rgb, varSun);
	float h = own.r;
	float hang = inTexCoord1.x > 0.5 ? SKIRT * farCell : 0.0;
	float y = h - hang;
	if (farCell > 1.5)
		y = min(y, pressed(p, up, h) - hang);
	vec3 upward = normalize(up);
	faceUp = upward;
	normal = own.gba;
	varSteep = 1.0 - dot(normal, upward);
	color = vec4(1.0, 1.0, 1.0, inVertexColor.a);
	altitude = y + 0.5 - farWater;
	grid = vec2(k) * farCell - 0.5;
	layer = -1.0;
	uv = vec2(k) * farCell;
	return vec4((p + up * y) * BS, 1.0);
}

// A box's vertex: where it stands, its colour, its grain, and whether it's land (else collapsed: no area, nothing
// drawn)
vec4 boxVertex(out vec4 color, out float altitude, out vec2 grid, out float layer, out vec2 uv, out vec3 normal)
{
	ivec2 c = boxCell;
	ivec2 corner = ivec2(boxCorner.xz + 0.5);
	vec3 n = boxNormal;
	float h = shapeAt(c).r;
	bool there = h > NO;
	// over a hole, a cell only where it meets it, and its corners drawn in to the hole's edge (a hole can be a
	// fraction of a coarse cell: the cell drawn whole, its coarse heights stood round the hole, against the sky)
	vec2 spot = vec2(corner);
	if (farHole.x > -0.5) {
		there = there && float(c.x + boxSpan.x) > farHole.x && float(c.x) < farHole.z && float(c.y + boxSpan.y) > farHole.y && float(c.y) < farHole.w;
		spot = clamp(spot, farHole.xy, farHole.zw);
	}
	float y = h;
	bool top = n.y > 0.5;
	if (there && !top) {
		ivec2 dir = ivec2(n.xz);
		float b = beside(c, dir);
		bool edge = c.x + dir.x < 0 || c.y + dir.y < 0 || c.x + dir.x >= TILE || c.y + dir.y >= TILE || b <= NO;
		bool skirt = boxAlpha < 0.5;
		float foot = b > NO ? min(b, h) : h;
		// a wall: from its neighbour's top up to its own; a skirt: only toward a tile's edge (or none beside),
		// hung below that
		float upper = skirt ? foot : h, lower = skirt ? (edge ? foot - SKIRT * farCell : foot) : foot;
		y = boxCorner.y > 0.5 ? upper : lower;
	}
	vec3 p = cornerAt(spot, 0);
	vec3 up = cornerAt(spot, 1); // (a block up there: Tiling::corners)
	varSun = sunInTile(clamp(ivec2(spot + 0.5), ivec2(0), ivec2(TILE)));
	// a coarse tile near the eye pressed down to it (sprint 164): there only while nothing finer's built yet (whole,
	// or a stand-in over the holes), its cells' heights means over hundreds of blocks, a hill's mean stood tens of
	// blocks over the land round it, a ceiling over the eye or beams and pillars against the sky. Near the eye it
	// fills in as ground, pressed flat; it rises from CLOSE cells off, at a grade (chosen as it should be, a coarse
	// tile's thousands of blocks off, and never reaches it)
	if (farCell > 1.5) {
		// (a merged top's each corner its own: else all its cells pressed as its first)
		vec2 middle = boxSpan == ivec2(1) ? vec2(c) + 0.5 : spot;
		y = min(y, pressed(cornerAt(middle, 0), cornerAt(middle, 1), h));
	}
	vec4 own = shapeAt(c);
	// (a wet cell's grain's its depth: Boxes::upload, −2 − blocks)
	varDeep = top && own.a < -1.5 ? -2.0 - own.a : -1.0;
	varUnder = unpacked(own.g);
	color = vec4(unpacked(top && varDeep < 0.0 ? own.g : own.b), boxAlpha);
	// its way out on the planet: up is the land's own there; a side's square to it
	vec3 upward = normalize(up);
	faceUp = upward;
	normal = top ? upward : normalize(n - dot(n, upward) * upward);
	altitude = y + 0.5 - farWater;
	grid = spot * farCell - 0.5;
	// a top's grain a block a layer, as the near ground's textures; a side's up its face, from the face above it
	layer = own.a < 0.0 ? -1.0 : top ? mod(own.a, SIDE) : floor(own.a / SIDE);
	vec2 at2 = spot * farCell;
	uv = top ? at2 : vec2(abs(n.x) > 0.5 ? at2.y : at2.x, -(y + 0.5));
	if (!there)
		return vec4(0.0, 0.0, 0.0, 1.0); // (every vertex of it here: no area)
	vec4 at = vec4((p + up * y) * BS, 1.0);
	// a wall facing away from the eye isn't drawn (collapsed, as one not there): its own box stands in front of it,
	// and drawn it was the far side of a stand-in's boxes showing through the land in front (sprint 147). Which way
	// it faces from the cell's own corners, so a region laid mirrored can't turn it round, as the triangles' winding
	// would
	if (!top) {
		ivec2 dir = ivec2(n.xz);
		ivec2 along = dir.x != 0 ? ivec2(1, 0) : ivec2(0, 1);
		vec3 c0 = cornerTexel(ivec2(c.x, c.y), 0);
		vec3 c1 = cornerTexel(ivec2(c.x + along.x, c.y + along.y), 0);
		vec3 outward = (c1 - c0) * float(dir.x + dir.y);
		// seen at one place on the wall that every corner of it works out alike (its edge's middle at its cell's top:
		// across, its corners' own; along, its cell's), so the face is dropped whole or kept whole. From each corner's
		// own place, a wall near edge-on had some corners collapsed and others not, and its triangles stretched to the
		// collapse's point: thin black spikes against the sky (2026-12-24)
		vec2 mid = dir.x != 0 ? vec2(boxCorner.x, float(c.y) + 0.5) : vec2(float(c.x) + 0.5, boxCorner.z);
		if (farHole.x > -0.5)
			mid = clamp(mid, farHole.xy, farHole.zw); // (where its corners are drawn in to, as spot is)
		vec3 seen = (tileWorldView * vec4((cornerAt(mid, 0) + cornerAt(mid, 1) * h) * BS, 1.0)).xyz; // (from the eye)
		if (dot(mat3(tileWorldView) * outward, seen) > 0.0)
			return vec4(0.0, 0.0, 0.0, 1.0);
	}
	// each cell a touch lighter or darker, as the near ground's columns (ground_march: voxelTint), by a hash of where
	// it is (no pattern to line up), fading as it nears a pixel: the cells read near, and the far land stays even
	vec2 cell = vec2(c) + farOrigin.xy + vec2(farOrigin.z * 7919.0, farOrigin.w * 104729.0);
	float noise = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453) * 2.0 - 1.0;
	float pixels = farCell * farScale / max(length((tileWorldView * at).xyz) / BS, 1e-3);
	color.rgb *= 1.0 + farTint * noise * smoothstep(1.5, 4.0, pixels);
	return at;
}

// (the same depth in the depth pass and the shading pass after it, tested equal: view_draw.cpp)
invariant gl_Position;
// (the near world's columns whose plants are drawn, as the fragment shader's: a crown standing in one dropped here)
uniform sampler2D texture1; // far/mask.h: Face::plants
uniform float farMask;      // 1: the tile's region has some
uniform vec2 farMaskSize;   // texels of it used (from its corner)
uniform float farUnder;     // 1: the pass under the near world: land only

// Whether a plant's vertex is of a crown that isn't drawn at all: under the near world (its plants are its own), or
// a voxel standing in a column whose near plants are drawn. Every corner of the voxel agrees (its cell's, Builder's
// cell_at: a merged face's all one cell), so it's dropped whole before a pixel of it's shaded; the fragment's own test
// (by pixel) stays for what's coarser than a column, a voxel over several (2026-12-23: 13 M fragments a frame under the
// forest, shaded to be thrown away)
bool dropped(bool plant)
{
	if (!plant)
		return false;
	if (farUnder > 0.5)
		return true;
	if (farMask < 0.5 || farCell > 16.5 || inTexCoord0.y < -0.5)
		return false;
	int at = int(inTexCoord0.y + 0.5);
	vec2 middle = (vec2(at % TILE, at / TILE) + 0.5) * farCell - 0.5; // (its cell's middle, on the grid as varGrid is)
	vec2 column = floor((middle + farMaskShift) / 16.0);
	return all(greaterThanEqual(column, vec2(0.0))) && all(lessThan(column, farMaskSize))
		&& textureLod(texture1, (column + 0.5) / 256.0, 0.0).r > 0.5;
}

void main(void)
{
	// its tile: its record (its instance's light, a byte each of its place) and its place in the scene
	vec4 slot = floor(inInstanceLight_raw * 255.0 + 0.5);
	varTile = int(slot.x + slot.y * 256.0 + slot.z * 65536.0);
	farTile(varTile);
	farTileOut();
	tileWorld = mat4(inInstance0, inInstance1, inInstance2, inInstance3);
	tileWorldView = mWorldView * tileWorld;
	tileWorldViewProj = mWorldViewProj * tileWorld;
	vec4 pos = inVertexPosition;
	faceUp = transpose(mat3(tileWorld)) * vec3(0.0, 1.0, 0.0);
	vec4 own = inVertexColor;
	bool plant = own.a > 0.5 && own.a < 0.9;
	// (a plant's texture coords are its own: far/land/faces.h, Builder::plant_floor)
	varAltitude = plant ? 0.0 : inTexCoord0.x;
	varGrid = plant ? vec2(0.0) : inTexCoord1.xy;
	varCrown = vec4(0.0, 0.0, 0.0, -1.0);
	varFace = vec3(0.0, 1.0, 0.0);
	varLayer = -1.0;
	varUV = vec2(0.0);
	varTop = 0.0;
	varSteep = 0.0;
	varOpen = 1.0;
	varVisible = 1.0;
	varSun = vec3(0.0, 0.0, 1.0);
	varDeep = -1.0;
	varUnder = vec3(0.0);
	vec3 normal = inVertexNormal;
	if (plant && inTexCoord0.y > -0.5) {
		int at = int(inTexCoord0.y + 0.5);
		varCrown = vec4(inTexCoord1.xy, inTexCoord0.x, float(at));
		varFace = inVertexNormal;
		varSun = sunInTile(ivec2(at % TILE, at / TILE));
	}
	varLocal = inVertexPosition.xz / BS;
	// a smooth tile's plants (its mesh's, Builder::cell_at: their cell): stood on its smooth ground, not their cell's
	// rounded top (a coarse cell's tens of blocks: its crowns sunk into the hill, or over it)
	if (farBoxes < 0.5 && farSmooth > 0.5 && inTexCoord0.y > -0.5) {
		int at = int(inTexCoord0.y + 0.5);
		ivec2 c = ivec2(at % TILE, at / TILE);
		float ground = 0.0;
		for (int q = 0; q < 4; q++) {
			int k = 2 * ((c.y + q / 2) * (TILE + 1) + c.x + q % 2);
			ground += shapeAt(ivec2(k % SHAPE_W, SMOOTH + k / SHAPE_W)).r / 4.0;
		}
		float shift = ground - shapeAt(c).r;
		// and in the land's shadow where its ground is (its cell's first corner's horizon: a cell's a few blocks)
		varVisible = sunOver(shadeAt(c).rgb, sunInTile(c));
		pos.xyz += cornerTexel(ivec2(c.x, c.y), 1) * shift * BS;
		varAltitude += shift;
	}
	if (farBoxes > 0.5 && farSmooth > 0.5) {
		varTop = 1.0;
		pos = smoothVertex(own, varAltitude, varGrid, varLayer, varUV, normal);
	} else if (farBoxes > 0.5) {
		faceVertex();
		varTop = boxNormal.y > 0.5 ? 1.0 : 0.0;
		pos = boxVertex(own, varAltitude, varGrid, varLayer, varUV, normal);
	}
	// (its daylight on what faces up: the fragment's own now, the same everywhere)
	gl_Position = tileWorldViewProj * pos;
	// (linear in clip space, never by z / w: divided, clamped and multiplied
	// back, a triangle reaching behind the eye (w < 0) was clipped wrong)
	bool back = own.a < 0.5 || farBehind > 0.5;
	float z = gl_Position.z, w = gl_Position.w;
	// (the back slice, a level a part of it, finer in front: stand-ins of two levels over one place, a quarter's
	// grandchildren and the quarter's own, fought in one slice, two tiles' blocks through each other)
	float level = farBoxes > 0.5 ? clamp(log2(farCell), 0.0, LEVELS - 1.0) : 0.0;
	float part = 2.0 * BACK / LEVELS; // of the depth range (−1..1)
	// (its own part, by its depth: (1 − 2·BACK + part·(level + ½ + ½·z/w))·w multiplied out, linear as the rest. With
	// the divide, z / max(w, ε), a corner beside or behind the eye (w ≈ 0 or < 0) got a depth off by thousands and its
	// triangle was clipped wrong: wedges of a stand-in's or a skirt's black against the sky from a few exact places,
	// 2026-12-24. Drawn right, what of them is within the near world's reach is dropped by the fragment shader)
	float behind = (1.0 - 2.0 * BACK + part * (level + 0.5)) * w + 0.5 * part * z;
	gl_Position.z = back ? behind : -BACK * w + (1.0 - BACK) * z;
	eyeVec = -(tileWorldView * pos).xyz;
	varSeen = length(eyeVec);
	// (the eye in the tile's own frame, then turned into the scene's, as the normal is)
	vec3 eye = -transpose(mat3(tileWorldView)) * tileWorldView[3].xyz;
	varToEye = mat3(tileWorld) * (eye - pos.xyz);

	// lit as the near world is (lighting.glsl): in the open, no shadow map out here. By its own way up only some way
	// past the near world (sprint 162): the near world's lit as flat, by the eye's up, and on a small planet the land
	// just past it is already tilted a few degrees, so at a low sun it stood past its own sunset, a black band behind
	// the near land. Its tilt's eased in from there, so the land far off still falls into the night before the eye's.
	float tilted = smoothstep(farCut, farCut * TILTED, varSeen);
	normal = normalize(mat3(tileWorld) * normal);
	normal = normalize(normal + (1.0 - tilted) * (vec3(0.0, 1.0, 0.0) - normalize(mat3(tileWorld) * faceUp)));
	varSkirt = own.a < 0.5 ? 1.0 : 0.0;
	varPlant = own.a > 0.5 && own.a < 0.9 ? 1.0 : 0.0;
	// (lit in the fragment, sprint 167: a smooth tile's slope runs across its cells, not a vertex's light between them)
	varNormal = normal;
	vec4 color = own;
	color.a = 1.0;
	varColor = color;
	bool planted = varPlant > 0.5;
	varPackA = planted ? varCrown : vec4(varGrid, varAltitude, varLayer);
	varPackB = planted ? vec4(varFace, varLocal.x) : vec4(varUV, varSteep, varDeep);
	varPackC = planted ? vec3(varLocal.y, 0.0, 0.0) : varUnder;
	varFlags = varPlant + 2.0 * varSkirt + 4.0 * varTop;
	if (dropped(plant))
		gl_Position = vec4(0.0, 0.0, 2.0, 1.0); // (every corner of it one point, outside the clip volume: no triangle)
}
