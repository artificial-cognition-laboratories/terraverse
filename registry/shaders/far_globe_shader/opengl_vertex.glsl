// The far view on an atlas planet (src/far/layout.cpp, GlobeLayout): its
// tiles are built on the planet, round each tile's middle, and drawn as the
// near world's blocks are (AtlasView: the eye's one map), so no lens here.
// Vertex colours are each face's colour and shade, as the near mesh's are
// in full daylight; they're lit here as the near shader lights them. The
// first texture coordinate is the vertex's height over the sea, in blocks; the
// second where it is in its tile's grid, in cells (far/mesh.h), for the mask.
uniform vec3 dayLight;
uniform float farBehind; // 1: a stand-in, where a finer tile isn't built yet

// The land as boxes the GPU stands (sprint 146, far/tiles/boxes.h): the vertices one buffer of them for every tile,
// each placed by the tile's textures. Its plants are still its mesh (far/land/mesh.h: plantMesh).
uniform float farBoxes;          // 1: these are the boxes
uniform float farCell;           // its cells' size (blocks)
uniform float farWater;          // the sea's datum: a height's altitude is its top over it (the mesh's TCoords)
uniform float farQuarter;        // a stand-in: only its quarter (0..3, TileKey's) over the hole; −1 all of it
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

const float BS = 10.0;
VARYING_ lowp vec4 varColor;
VARYING_ highp vec3 eyeVec;
VARYING_ highp float varAltitude; // m above the sea
VARYING_ lowp vec3 varDay;        // the daylight, for the air
VARYING_ highp float varSeen;     // how far off it's seen, scene units
VARYING_ highp vec2 varGrid;      // in the tile's grid, cells from its corner
VARYING_ lowp float varPlant;     // 1: a plant's (far/land/mesh.cpp: its alpha)
VARYING_ lowp float varSkirt;     // 1: a skirt (alpha 0), for far_view_debug_levels
VARYING_ highp float varLayer;    // the face's grain, a layer of far/grain.h's; −1 none
VARYING_ highp vec2 varUV;        // where on it, blocks (a layer a block, unwrapped: the fragment's mipmap)

// a neighbour's top past a cell's side: in the tile, or its rim's
float beside(ivec2 c, ivec2 n)
{
	ivec2 b = c + n;
	if (b.x >= 0 && b.y >= 0 && b.x < TILE && b.y < TILE)
		return texelFetch(texture2, b, 0).r;
	vec4 rim = texelFetch(texture2, ivec2(n.x != 0 ? c.y : c.x, RIM), 0);
	return n.x > 0 ? rim.r : n.x < 0 ? rim.g : n.y > 0 ? rim.b : rim.a;
}

const float SIDE_X = 0.670820, SIDE_Z = 0.836660; // the faces' shades (land/faces.h: SHADE)

// 0xRRGGBB as a float holds it (Boxes)
vec3 unpacked(float v)
{
	return vec3(floor(v / 65536.0), mod(floor(v / 256.0), 256.0), mod(v, 256.0)) / 255.0;
}

// A box's vertex: where it stands, its colour, its grain, and whether it's land (else collapsed: no area, nothing
// drawn)
vec4 boxVertex(out vec4 color, out float altitude, out vec2 grid, out float layer, out vec2 uv)
{
	ivec2 c = ivec2(inTexCoord0.xy + 0.5);
	ivec2 corner = ivec2(inVertexPosition.xz + 0.5);
	vec3 n = inVertexNormal;
	float h = texelFetch(texture2, c, 0).r;
	bool there = h > NO;
	if (farQuarter >= 0.0) {
		int q = int(farQuarter + 0.5);
		there = there && (c.x >= TILE / 2) == ((q & 1) == 1) && (c.y >= TILE / 2) == ((q & 2) == 2);
	}
	float y = h, shade = 1.0;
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
		shade = abs(n.x) > 0.5 ? SIDE_X : SIDE_Z;
	}
	vec3 p = texelFetch(texture2, ivec2(corner.x, CORNERS + corner.y), 0).rgb;
	vec3 up = texelFetch(texture2, ivec2(corner.x, UPS + corner.y), 0).rgb; // (a block up there: Tiling::corners)
	vec4 own = texelFetch(texture2, c, 0);
	color = vec4(unpacked(top ? own.g : own.b) * shade, inVertexColor.a);
	altitude = y + 0.5 - farWater;
	grid = vec2(corner) * farCell - 0.5;
	// a top's grain a block a layer, as the near ground's textures; a side's up its face, from the face above it
	layer = own.a < 0.0 ? -1.0 : top ? mod(own.a, SIDE) : floor(own.a / SIDE);
	vec2 at2 = vec2(corner) * farCell;
	uv = top ? at2 : vec2(abs(n.x) > 0.5 ? at2.y : at2.x, -(y + 0.5));
	if (!there)
		return vec4(0.0, 0.0, 0.0, 1.0); // (every vertex of it here: no area)
	vec4 at = vec4((p + up * y) * BS, 1.0);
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
	if (farBoxes > 0.5)
		pos = boxVertex(own, varAltitude, varGrid, varLayer, varUV);
	varDay = dayLight;
	gl_Position = mWorldViewProj * pos;
	// (linear in clip space, never by z / w: divided, clamped and multiplied
	// back, a triangle reaching behind the eye (w < 0) was clipped wrong)
	bool back = own.a < 0.5 || farBehind > 0.5;
	float z = gl_Position.z, w = gl_Position.w;
	gl_Position.z = back ? (1.0 - BACK) * w + BACK * z : -BACK * w + (1.0 - BACK) * z;
	eyeVec = -(mWorldView * pos).xyz;
	varSeen = length(eyeVec);

	// as nodes_shader lights a block in full sun
	varSkirt = own.a < 0.5 ? 1.0 : 0.0;
	varPlant = own.a > 0.5 && own.a < 0.9 ? 1.0 : 0.0;
	vec4 color = own;
	color.a = 1.0;
	color.rgb *= dayLight;
	float brightness = (color.r + color.g + color.b) / 3.0;
	color.b += max(0.0, 0.021 - abs(0.2 * brightness - 0.021) + 0.07 * brightness);
	varColor = clamp(color, 0.0, 1.0);
}
