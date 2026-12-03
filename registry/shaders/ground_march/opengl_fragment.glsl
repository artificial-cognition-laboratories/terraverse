// Terraverse: a block's ground drawn from its heights (sprint 135). Each pixel's ray, from the eye through the box,
// stepped column to column across the block's sixteenths (a 2D DDA) to the first column it meets: through its side
// (it came in from beside, between the side's foot and the top) or its top (it came down through it). Undersides are
// never met (an eye in a cave below sees through). Textured, lit and fogged as the map's nodes; its depth written.
//   texture0: the tiles (an array: a layer each)
//   texture1: heights (RG16: the top + 1, 0 none; the sides' foot), sixteenths over the block's floor; its five
//             levels side by side (march::LEVEL_AT), level k's voxel 2^k sixteenths
// The level each pixel's picked as the ground's meshes were (detail::Sight): a voxel no smaller on screen than the
// LOD setting's pixels, by the distance to where its ray comes into the block.
//   texture2: looks (BGRA: b + g·256 the top's layer, r + a·256 the sides')
//   texture3: light, a texel a node column (as a vertex's colour)
uniform mediump sampler2DArray texture0;
uniform highp sampler2D texture1;
uniform lowp sampler2D texture2;
uniform lowp sampler2D texture3;

uniform highp mat4 mWorldViewProj;
uniform highp mat4 mWorldView;
uniform vec3 dayLight;
uniform lowp vec4 fogColor;
uniform float fogDistance;
uniform float fogShadingParameter;
uniform float sightRatio; // a voxel's edge (blocks) = this × its distance (blocks)
uniform vec2 span; // its ground's floor and top, sixteenths: the box (a ray through the air over it never stepped)
uniform float marchDebug; // ground_march_debug: tinted by its level (0 red .. 4 blue)

VARYING_ highp vec3 vLocal;
VARYING_ highp vec3 vEye;

const float BLOCK_BS = 10.0;   // a node, BS
const float STEPS = 16.0;      // sixteenths a node
const int MOST_STEPS = 520;    // a ray crosses at most this many columns
const float GENTLE_RISE = 2.0; // a riser this low wears the top's tile (the mesher's)
const vec3 artificialLight = vec3(1.04, 1.04, 1.04);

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

int level;  // this pixel's level
ivec2 at;  // its place

// a column's top and its sides' foot (top < 0: none)
vec2 column(ivec2 c)
{
	vec2 h = texelFetch(texture1, at + c, 0).rg * 65535.0;
	return vec2(floor(h.r + 0.5) - 1.0, floor(h.g + 0.5));
}

void main(void)
{
	// its level: by the distance to where the ray comes into the box (blocks), as the meshes' rings were
	vec3 o16 = toGrid(vEye), d16 = toGrid(vLocal) - o16;
	{
		vec3 inv16 = 1.0 / d16;
		vec3 ta = (vec3(0.0, span.x, 0.0) - o16) * inv16, tb = (vec3(256.0, span.y, 256.0) - o16) * inv16;
		vec3 tn = min(ta, tb);
		float enter = max(max(tn.x, tn.y), max(tn.z, 0.0));
		float away = length(d16 * enter) / STEPS;
		float edge = sightRatio * max(away, 1e-3);
		level = clamp(int(ceil(log2(max(edge, 1e-6)))) + 4, 0, 4);
		at = levelAt(level);
	}
	// columns across at its level, each `cell` sixteenths; stepped in columns along x and z, in sixteenths up
	int SIDE = 256 >> level;
	float cell = 256.0 / float(SIDE);
	vec3 scale = vec3(1.0 / cell, 1.0, 1.0 / cell);
	vec3 o = o16 * scale;
	vec3 d = d16 * scale;
	// where it's in the box
	vec3 lo = vec3(0.0, span.x, 0.0), hi = vec3(float(SIDE), span.y, float(SIDE));
	vec3 inv = 1.0 / d;
	vec3 ta = (lo - o) * inv, tb = (hi - o) * inv;
	vec3 tmin = min(ta, tb), tmax = max(ta, tb);
	float t0 = max(max(tmin.x, tmin.y), max(tmin.z, 0.0));
	float t1 = min(min(tmax.x, tmax.y), tmax.z);
	if (t0 >= t1)
		discard;
	// came in through a side of the box: from beside its first column
	int across = -1; // 0: along x, 1: along z
	if (t0 > 0.0) {
		if (tmin.x >= tmin.y && tmin.x >= tmin.z)
			across = 0;
		else if (tmin.z >= tmin.y && tmin.z >= tmin.x)
			across = 1;
	}
	vec3 p = o + d * t0;
	ivec2 c = clamp(ivec2(floor(p.xz)), ivec2(0), ivec2(SIDE - 1));
	ivec2 dir = ivec2(sign(d.xz));
	vec2 delta = abs(1.0 / d.xz);
	vec2 next = vec2(
		d.x > 0.0 ? (float(c.x + 1) - o.x) * inv.x : (d.x < 0.0 ? (float(c.x) - o.x) * inv.x : 1e30),
		d.z > 0.0 ? (float(c.y + 1) - o.z) * inv.z : (d.z < 0.0 ? (float(c.y) - o.z) * inv.z : 1e30));
	float t = t0;
	float hit = -1.0;
	int face = -1; // 0 top, 1 ±x side, 2 ±z side
	float low = 0.0; // the column beside's top, a side's (for a gentle riser)
	float beside = -1.0;
	for (int i = 0; i < MOST_STEPS; i++) {
		vec2 h = column(c);
		float out_t = min(min(next.x, next.y), t1);
		if (h.x >= 0.0) {
			float y_in = o.y + d.y * t, y_out = o.y + d.y * out_t;
			if (across >= 0 && y_in <= h.x && y_in >= h.y) {
				hit = t;
				face = 1 + across;
				low = beside < 0.0 ? h.y : beside;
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
		if (next.x < next.y) {
			c.x += dir.x;
			t = next.x;
			next.x += delta.x;
			across = 0;
		} else {
			c.y += dir.y;
			t = next.y;
			next.y += delta.y;
			across = 1;
		}
		if (c.x < 0 || c.y < 0 || c.x >= SIDE || c.y >= SIDE)
			break;
	}
	if (hit < 0.0)
		discard;

	vec3 g = (o + d * hit) / scale;
	vec2 top = column(c);
	vec4 look = floor(texelFetch(texture2, at + c, 0) * 255.0 + 0.5);
	float top_layer = look.b + look.g * 256.0, side_layer = look.r + look.a * 256.0;
	vec2 f = fract(g.xz / STEPS);
	vec2 uv;
	float layer;
	vec3 normal;
	float shade;
	if (face == 0) {
		uv = vec2(f.x, 1.0 - f.y);
		layer = top_layer;
		normal = vec3(0.0, 1.0, 0.0);
		shade = 1.0;
	} else {
		// facing back along the ray's step: u along the side, as the mesher's risers; v down from the column's top
		float v = (top.x - g.y) / STEPS;
		if (face == 1) {
			float s = -float(dir.x);
			uv = vec2(s > 0.0 ? f.y : 1.0 - f.y, v);
			normal = vec3(s, 0.0, 0.0);
			shade = 0.670820;
		} else {
			float s = -float(dir.y);
			uv = vec2(s > 0.0 ? 1.0 - f.x : f.x, v);
			normal = vec3(0.0, 0.0, s);
			shade = 0.836660;
		}
		layer = top.x - low <= GENTLE_RISE * cell ? top_layer : side_layer;
	}
	// the texture's level as far off as the hit is (the box's own is nearer or further: scaled to it)
	vec3 hit_local = toLocal(g);
	float footprint = max(length(dFdx(vLocal)), length(dFdy(vLocal))) / BLOCK_BS *
			length(hit_local - vEye) / max(length(vLocal - vEye), 1e-3);
	vec4 base = textureGrad(texture0, vec3(uv, layer), vec2(footprint, 0.0), vec2(0.0, footprint));

	// lit as a node's vertex: by its column's light, its face shaded (the mesher's flat light)
	vec4 color = texelFetch(texture3, ivec2(vec2(c) * cell / STEPS), 0);
	color.rgb *= shade;
	float nightRatio = 1.0 - color.a;
	color.rgb = color.rgb * (color.a * dayLight.rgb + nightRatio * artificialLight.rgb) * 2.0;
	float brightness = (color.r + color.g + color.b) / 3.0;
	color.b += max(0.0, 0.021 - abs(0.2 * brightness - 0.021) + 0.07 * brightness);
	color = clamp(color, 0.0, 1.0);
	vec4 col = vec4(base.rgb * color.rgb, 1.0);

	vec3 eyeVec = -(mWorldView * vec4(hit_local, 1.0)).xyz;
	float clarity = clamp(fogShadingParameter - fogShadingParameter * length(eyeVec) / fogDistance, 0.0, 1.0);
	float fogColorMax = max(max(fogColor.r, fogColor.g), fogColor.b);
	if (fogColorMax < 0.0000001)
		fogColorMax = 1.0;
	col = mix(fogColor * pow(fogColor / fogColorMax, vec4(2.0 * clarity)), col, clarity);
	if (marchDebug > 0.5) {
		vec3 tints[5] = vec3[5](vec3(1.0, 0.2, 0.2), vec3(1.0, 0.6, 0.1), vec3(0.2, 1.0, 0.2), vec3(0.1, 0.9, 1.0), vec3(0.3, 0.3, 1.0));
		col.rgb = mix(col.rgb, tints[level], 0.7);
	}
	gl_FragColor = vec4(col.rgb, 1.0);

	vec4 clip = mWorldViewProj * vec4(hit_local, 1.0);
	gl_FragDepth = clip.z / clip.w * 0.5 + 0.5;
}
