// The far view on an atlas planet (src/far/layout.cpp, GlobeLayout): its
// tiles are built on the planet, round each tile's middle, and drawn as the
// near world's blocks are (AtlasView: the eye's one map), so no lens here.
// Vertex colours are each face's colour (lit to its corners' levels, as smooth
// lighting does); they're lit here as the near world is (lighting.glsl), in the open. The
// first texture coordinate is the vertex's height over the sea, in blocks; the
// second where it is in its tile's grid, in cells (far/mesh.h), for the mask.
#include "lighting.glsl"
uniform float farBehind; // 1: a stand-in, where a finer tile isn't built yet
uniform float farCut;    // the near world's reach from the eye (scene units)

// The land as boxes the GPU stands (sprint 146, far/tiles/boxes.h): the vertices one buffer of them for every tile,
// each placed by the tile's textures. Its plants are still its mesh (far/land/mesh.h: plantMesh).
uniform float farBoxes;          // 1: these are the boxes
uniform float farCell;           // its cells' size (blocks)
uniform float farWater;          // the sea's datum: a height's altitude is its top over it (the mesh's TCoords)
uniform highp vec4 farHole;      // a stand-in: only its part over the hole, cells from its corner (x0, z0, x1, z1); x0 −1 all
uniform float farTint;           // each cell's brightness, ± this (ground_voxel_tint: the near ground's)
uniform float farScale;          // pixels a block covers a block off: how big a cell is on screen
uniform highp vec4 farOrigin;    // the tile's first cell on its level's grid (x, z, wrapped), its level, its region
uniform highp sampler2D texture2; // shape: heights, colours, layers, corners, rim (Boxes)
const int TILE = 32;
const float SIDE = 4096.0;       // a block's grain layers: top + side · SIDE (far/grain.h)
const int CORNERS = 32, UPS = 65, RIM = 98; // Boxes::CORNERS, UPS, RIM
const float SKIRT = 2.0;         // cells a skirt hangs (land/mesh.cpp)
const float NO = -1e8;           // under this: no cell (Relief::NO)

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
VARYING_ highp vec3 eyeVec;
VARYING_ highp float varAltitude; // m above the sea
VARYING_ lowp vec3 varDay;        // the daylight on what faces up, for the air and the plants
VARYING_ highp float varSeen;     // how far off it's seen, scene units
VARYING_ highp vec2 varGrid;      // in the tile's grid, cells from its corner
VARYING_ lowp float varPlant;     // 1: a plant's (far/land/mesh.cpp: its alpha)
VARYING_ lowp float varSkirt;     // 1: a skirt (alpha 0), for far_view_debug_levels
VARYING_ highp float varLayer;    // the face's grain, a layer of far/grain.h's; −1 none
VARYING_ highp vec2 varUV;        // where on it, blocks (a layer a block, unwrapped: the fragment's mipmap)
VARYING_ lowp float varTop;       // 1: a box's top, where its trees are painted (the fragment's crowns)

vec3 faceUp = vec3(0.0, 1.0, 0.0); // the land's own way up where a box is (boxVertex); the mesh's: the scene's

// a neighbour's top past a cell's side: in the tile, or its rim's
float beside(ivec2 c, ivec2 n)
{
	ivec2 b = c + n;
	if (b.x >= 0 && b.y >= 0 && b.x < TILE && b.y < TILE)
		return texelFetch(texture2, b, 0).r;
	vec4 rim = texelFetch(texture2, ivec2(n.x != 0 ? c.y : c.x, RIM), 0);
	return n.x > 0 ? rim.r : n.x < 0 ? rim.g : n.y > 0 ? rim.b : rim.a;
}

// A place among the corners (cells from the tile's corner, 0..TILE), between the four round it: one of the
// corners' rows (CORNERS: where height 0 is; UPS: a block up)
vec3 cornerAt(vec2 at, int row)
{
	ivec2 i = ivec2(min(floor(at), vec2(TILE - 1)));
	vec2 f = at - vec2(i);
	vec3 a = texelFetch(texture2, ivec2(i.x, row + i.y), 0).rgb, b = texelFetch(texture2, ivec2(i.x + 1, row + i.y), 0).rgb;
	vec3 c = texelFetch(texture2, ivec2(i.x, row + i.y + 1), 0).rgb, d = texelFetch(texture2, ivec2(i.x + 1, row + i.y + 1), 0).rgb;
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// 0xRRGGBB as a float holds it (Boxes)
vec3 unpacked(float v)
{
	return vec3(floor(v / 65536.0), mod(floor(v / 256.0), 256.0), mod(v, 256.0)) / 255.0;
}

// A box's vertex: where it stands, its colour, its grain, and whether it's land (else collapsed: no area, nothing
// drawn)
vec4 boxVertex(out vec4 color, out float altitude, out vec2 grid, out float layer, out vec2 uv, out vec3 normal)
{
	ivec2 c = ivec2(inTexCoord0.xy + 0.5);
	ivec2 corner = ivec2(inVertexPosition.xz + 0.5);
	vec3 n = inVertexNormal;
	float h = texelFetch(texture2, c, 0).r;
	bool there = h > NO;
	// over a hole, a cell only where it meets it, and its corners drawn in to the hole's edge (a hole can be a
	// fraction of a coarse cell: the cell drawn whole, its coarse heights stood round the hole, against the sky)
	vec2 spot = vec2(corner);
	if (farHole.x > -0.5) {
		there = there && float(c.x + 1) > farHole.x && float(c.x) < farHole.z && float(c.y + 1) > farHole.y && float(c.y) < farHole.w;
		spot = clamp(spot, farHole.xy, farHole.zw);
	}
	float y = h;
	bool top = n.y > 0.5;
	if (there && !top) {
		ivec2 dir = ivec2(n.xz);
		float b = beside(c, dir);
		bool edge = c.x + dir.x < 0 || c.y + dir.y < 0 || c.x + dir.x >= TILE || c.y + dir.y >= TILE || b <= NO;
		bool skirt = inVertexColor.a < 0.5;
		float foot = b > NO ? min(b, h) : h;
		// a wall: from its neighbour's top up to its own; a skirt: only toward a tile's edge (or none beside),
		// hung below that
		float upper = skirt ? foot : h, lower = skirt ? (edge ? foot - SKIRT * farCell : foot) : foot;
		y = inVertexPosition.y > 0.5 ? upper : lower;
	}
	vec3 p = cornerAt(spot, CORNERS);
	vec3 up = cornerAt(spot, UPS); // (a block up there: Tiling::corners)
	vec4 own = texelFetch(texture2, c, 0);
	color = vec4(unpacked(top ? own.g : own.b), inVertexColor.a);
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
		vec3 c0 = texelFetch(texture2, ivec2(c.x, CORNERS + c.y), 0).rgb;
		vec3 c1 = texelFetch(texture2, ivec2(c.x + along.x, CORNERS + c.y + along.y), 0).rgb;
		vec3 outward = (c1 - c0) * float(dir.x + dir.y);
		vec3 seen = (mWorldView * at).xyz; // (from the eye)
		if (dot(mat3(mWorldView) * outward, seen) > 0.0)
			return vec4(0.0, 0.0, 0.0, 1.0);
	}
	// each cell a touch lighter or darker, as the near ground's columns (ground_march: voxelTint), by a hash of where
	// it is (no pattern to line up), fading as it nears a pixel: the cells read near, and the far land stays even
	vec2 cell = vec2(c) + farOrigin.xy + vec2(farOrigin.z * 7919.0, farOrigin.w * 104729.0);
	float noise = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453) * 2.0 - 1.0;
	float pixels = farCell * farScale / max(length((mWorldView * at).xyz) / BS, 1e-3);
	color.rgb *= 1.0 + farTint * noise * smoothstep(1.5, 4.0, pixels);
	return at;
}

void main(void)
{
	vec4 pos = inVertexPosition;
	varAltitude = inTexCoord0.x;
	varGrid = inTexCoord1.xy;
	vec4 own = inVertexColor;
	varLayer = -1.0;
	varUV = vec2(0.0);
	varTop = farBoxes > 0.5 && inVertexNormal.y > 0.5 ? 1.0 : 0.0;
	vec3 normal = inVertexNormal;
	if (farBoxes > 0.5)
		pos = boxVertex(own, varAltitude, varGrid, varLayer, varUV, normal);
	varDay = lightOn(vec3(0.0, 1.0, 0.0), vec3(1.0), 1.0, 1.0, 0.0);
	gl_Position = mWorldViewProj * pos;
	// (linear in clip space, never by z / w: divided, clamped and multiplied
	// back, a triangle reaching behind the eye (w < 0) was clipped wrong)
	bool back = own.a < 0.5 || farBehind > 0.5;
	float z = gl_Position.z, w = gl_Position.w;
	// (the back slice, a level a part of it, finer in front: stand-ins of two levels over one place, a quarter's
	// grandchildren and the quarter's own, fought in one slice, two tiles' blocks through each other)
	float level = farBoxes > 0.5 ? clamp(log2(farCell), 0.0, LEVELS - 1.0) : 0.0;
	float part = 2.0 * BACK / LEVELS; // of the depth range (−1..1)
	float behind = 1.0 - 2.0 * BACK + part * (level + 0.5 + 0.5 * z / max(w, 1e-6)); // (its own part, by its depth)
	gl_Position.z = back ? behind * w : -BACK * w + (1.0 - BACK) * z;
	eyeVec = -(mWorldView * pos).xyz;
	varSeen = length(eyeVec);

	// lit as the near world is (lighting.glsl): in the open, no shadow map out here. By its own way up only some way
	// past the near world (sprint 162): the near world's lit as flat, by the eye's up, and on a small planet the land
	// just past it is already tilted a few degrees, so at a low sun it stood past its own sunset, a black band behind
	// the near land. Its tilt's eased in from there, so the land far off still falls into the night before the eye's.
	float tilted = smoothstep(farCut, farCut * TILTED, varSeen);
	normal = normalize(normal + (1.0 - tilted) * (vec3(0.0, 1.0, 0.0) - faceUp));
	varSkirt = own.a < 0.5 ? 1.0 : 0.0;
	varPlant = own.a > 0.5 && own.a < 0.9 ? 1.0 : 0.0;
	vec4 color = own;
	color.a = 1.0;
	color.rgb *= lightOn(normal, vec3(1.0), 1.0, 1.0, 0.0);
	varColor = color;
}
