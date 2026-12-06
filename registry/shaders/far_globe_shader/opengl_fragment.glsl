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
uniform vec2 farMaskSize;       // texels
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
VARYING_ lowp float varSkirt;
VARYING_ lowp vec3 varDay;
VARYING_ highp vec2 varGrid;
VARYING_ highp float varLayer;
VARYING_ highp vec2 varUV;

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
			if (texture2D(farPlanted, (column + 0.5) / farMaskSize).r > 0.5)
				discard;
		}
		if (all(greaterThanEqual(column, vec2(0.0))) && all(lessThan(column, farMaskSize)) && bit >= 0.0 && bit < 32.0) {
			vec4 near = texture2D(baseTexture, (column + 0.5) / farMaskSize);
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

	vec4 col = vec4(varColor.rgb, 1.0);
	// the block's texture's grain over the cell's colour: its own near, fading to none (the mean) as its texels
	// shrink under a pixel (its array has no mipmaps: where they'd average it, it's faded)
	if (varLayer >= 0.0) {
		float texels = max(length(across), length(down)) * 16.0; // a pixel's footprint, texels (Grain::SIZE)
		float grain = textureLod(texture3, vec3(fract(varUV), floor(varLayer + 0.5)), 0.0).r * 2.0;
		col.rgb = clamp(col.rgb * mix(grain, 1.0, smoothstep(0.5, 1.0, texels)), 0.0, 1.0);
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
