uniform vec3 litCentre;
uniform vec3 litSun;
uniform vec3 litSecond;
uniform float litShare; // the second star's part of the light
uniform float litOn;    // 0: all lit
uniform float litContour; // blocks between contour lines; 0: none
uniform float litTextured; // 1: its colours its texture's (a globe: planetarium/globe.h)
uniform sampler2D baseTexture;

uniform float litPenumbra; // the star's angular radius
uniform vec4 litOcc0;   // what can eclipse it: xyz where, w radius (0: none)
uniform vec4 litOcc1;
uniform vec4 litOcc2;
uniform vec4 litOcc3;

VARYING_ lowp vec4 varColor;
VARYING_ lowp float varSkirt;
uniform float litParts; // what's drawn: 0 the land, 1 the skirts, 2 both (a globe's all land)
VARYING_ highp vec3 varWorld;
VARYING_ mediump vec3 varNormal;
VARYING_ highp float varHeight;
VARYING_ mediump vec2 varTexCoord;
VARYING_ highp vec2 varBlocks;
uniform sampler2D texture1;   // a far tile's plants (far/tiles/plants_texture.h)
uniform float litPlants;      // 1: they're there, painted on its tops
uniform float litCell;        // its cells' size (blocks)
uniform highp vec2 litBlocks; // its first block, on the tree spots' lattice (far::TileKey::painted)
const int TILE = 32;

// the tile's plants at a cell (far::PlantsTexture)
vec4 plantsAt(ivec2 c)
{
	return texelFetch(texture1, c, 0);
}

// The plants smaller than a tile's voxels, painted (sprint 152): its undergrowth, and crowns too low for a voxel of its
// size (its taller crowns are its voxels: far::canopy), drawn a block at a time from its cells' fields
// (far::paintedPlants), so they look as the near world's from afar at every level: on each block a plant or none, as
// often as their share. Sharp-edged, each pixel a plant or not, till a pixel spans a few blocks: past that the pixel's
// their mean (never a cell's: no cell shows, its fields blended between the four round each pixel). Twin of
// far_globe_shader's: change both.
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

// How much steeper slopes are drawn than they are: a mountain is small beside
// a planet, and a map's hillshade exaggerates too
const float RELIEF = 3.0;

// How much of the star a sphere leaves, seen from a point
float eclipse(vec4 o, vec3 at)
{
	if (o.w <= 0.0)
		return 1.0;
	vec3 to = o.xyz - at;
	float along = dot(to, litSun);
	if (along <= 0.0)
		return 1.0;
	float off = length(to - litSun * along);
	float blur = along * litPenumbra;
	float left = smoothstep(abs(o.w - blur), o.w + blur, off);
	// too far off to cover the star: only ever a bite of it
	float most = blur > o.w ? (o.w / blur) * (o.w / blur) : 1.0;
	return 1.0 - (1.0 - left) * most;
}

// Lines where the height crosses a multiple of `step`, a pixel or two wide;
// none where they'd crowd closer than a few pixels
float contour(float step)
{
	float band = varHeight / step;
	float across = fwidth(band);
	float edge = fwidth(floor(band));
	return edge > 0.0 ? 1.0 - smoothstep(0.15, 0.35, across) : 0.0;
}

void main(void)
{
	// (a pixel's footprint first, before any branch: in one only some pixels take, derivatives are undefined)
	float pixel = max(length(dFdx(varBlocks)), length(dFdy(varBlocks)));
	if ((litParts < 0.5 && varSkirt > 0.5) || (litParts > 0.5 && litParts < 1.5 && varSkirt < 0.5))
		discard;
	vec3 up = normalize(varWorld - litCentre);
	// the land's slope, steeper as RELIEF says; walls (and spheres) keep their own
	// a far tile's vertices carry no normal (far/land/resident.h: packed, it reads
	// zero): its faces are flat, so a face's own is across the position's slopes,
	// turned to face out (away from the planet's centre)
	vec3 n;
	if (dot(varNormal, varNormal) > 1e-8) {
		n = normalize(varNormal);
	} else {
		n = normalize(cross(dFdx(varWorld), dFdy(varWorld)));
		n = dot(n, up) < 0.0 ? -n : n;
	}
	float facing = dot(n, up);
	vec3 ground = facing > 0.5 ? normalize(up + (n - up * facing) * RELIEF) : up;
	// a map's light, from the north-west and 45° up, so relief reads from straight above;
	// flat ground is as lit as it was
	vec3 north = vec3(0.0, 1.0, 0.0) - up * up.y;
	north = dot(north, north) > 1e-6 ? normalize(north) : vec3(1.0, 0.0, 0.0);
	vec3 east = cross(up, north);
	vec3 map = normalize(up + normalize(north - east));
	float hill = clamp(dot(ground, map) / dot(up, map), 0.3, 1.45);
	// as SystemLayer::sphere lights a far body
	float shade = eclipse(litOcc0, varWorld) * eclipse(litOcc1, varWorld) * eclipse(litOcc2, varWorld) * eclipse(litOcc3, varWorld);
	// the star on the slope itself: the ground facing away goes dark first at dusk
	float day = max(dot(ground, litSun), 0.0) * shade * (1.0 - litShare) + max(dot(ground, litSecond), 0.0) * litShare;
	// the night side: only sky-glow on it, deep blue, the land's shapes barely there
	vec3 lit = mix(vec3(1.0), mix(vec3(0.045, 0.06, 0.10), vec3(1.0), day), litOn);
	vec3 base = litTextured > 0.5 ? texture2D(baseTexture, varTexCoord).rgb : varColor.rgb;
	// a far tile's plants, painted on its tops (as far_globe_shader's)
	// (on its sides and skirts only their mean, as a pixel of many sees them: the edge a tile hangs at a seam has
	// its plants, or it shows as a bare line)
	if (litPlants > 0.5) {
		bool top = facing > 0.9 && varSkirt < 0.5;
		base = plants(base, varBlocks / litCell, litBlocks + varBlocks, top ? pixel : 1e6, vec3(1.0));
	}
	vec3 colour = base * lit * mix(1.0, hill, mix(0.6, 1.0, 1.0 - litOn));
	if (litContour > 0.0 && varHeight > 0.5) {
		float major = contour(litContour * 5.0), minor = contour(litContour);
		colour *= 1.0 - max(major * 0.55, minor * 0.3);
	}
	gl_FragColor = vec4(colour, 1.0);
}
