uniform mat4 mWorld;

// The cameraOffset is the current center of the visible world.
uniform highp vec3 cameraOffset;
uniform float animationTimer;

VARYING_ vec3 vNormal;
// World position in the visible world (i.e. relative to the cameraOffset.)
// This can be used for many shader effects without loss of precision.
// If the absolute position is required it can be calculated with
// cameraOffset + worldPosition (for large coordinates the limits of float
// precision must be considered).
VARYING_ vec3 worldPosition;
// The centroid keyword ensures that after interpolation the texture coordinates
// lie within the same bounds when MSAA is en- or disabled.
// This fixes the stripes problem with nearest-neighbor textures and MSAA.
CENTROID_ VARYING_ lowp vec4 varColor;
CENTROID_ VARYING_ mediump vec2 varTexCoord;
// Conditional because 'flat' is not available on old GLSL
#ifdef USE_ARRAY_TEXTURE
flat VARYING_ uint varTexLayer;
#endif

#include "shadow_place.glsl"
#ifdef ENABLE_DYNAMIC_SHADOWS
	VARYING_ float cosLight;
	VARYING_ float f_normal_length;
	VARYING_ vec3 shadow_position;
	VARYING_ float perspective_factor;
#endif

VARYING_ highp vec3 eyeVec;


float smoothCurve(float x)
{
	return x * x * (3.0 - 2.0 * x);
}


float triangleWave(float x)
{
	return abs(fract(x + 0.5) * 2.0 - 1.0);
}


float smoothTriangleWave(float x)
{
	return smoothCurve(triangleWave(x)) * 2.0 - 1.0;
}

#if MATERIAL_WAVING_LIQUID && ENABLE_WAVING_WATER

//
// Simple, fast noise function.
// See: https://gist.github.com/patriciogonzalezvivo/670c22f3966e662d2f83
//
vec4 perm(vec4 x)
{
	return mod(((x * 34.0) + 1.0) * x, 289.0);
}

float snoise(vec3 p)
{
	vec3 a = floor(p);
	vec3 d = p - a;
	d = d * d * (3.0 - 2.0 * d);

	vec4 b = a.xxyy + vec4(0.0, 1.0, 0.0, 1.0);
	vec4 k1 = perm(b.xyxy);
	vec4 k2 = perm(k1.xyxy + b.zzww);

	vec4 c = k2 + a.zzzz;
	vec4 k3 = perm(c);
	vec4 k4 = perm(c + 1.0);

	vec4 o1 = fract(k3 * (1.0 / 41.0));
	vec4 o2 = fract(k4 * (1.0 / 41.0));

	vec4 o3 = o2 * d.z + o1 * (1.0 - d.z);
	vec2 o4 = o3.yw * d.x + o3.xz * (1.0 - d.x);

	return o4.y * d.y + o4.x * (1.0 - d.y);
}

#endif




void main(void)
{
#ifdef USE_INSTANCING
	// Terraverse: placed by its instance (a block's batched draw: the world transform's the identity, mWorld* the view's)
	mat4 instanceWorld = mat4(inInstance0, inInstance1, inInstance2, inInstance3);
	vec4 vertexPosition = instanceWorld * inVertexPosition;
	vec3 vertexNormal = (instanceWorld * vec4(inVertexNormal, 0.0)).xyz;
#else
	vec4 vertexPosition = inVertexPosition;
	vec3 vertexNormal = inVertexNormal;
#endif
#ifdef USE_ARRAY_TEXTURE
	varTexLayer = inVertexAux;
#endif
	varTexCoord = inTexCoord0.st;

	vec4 wpos = mWorld * vertexPosition;
// OpenGL < 4.3 does not support continued preprocessor lines
#if (MATERIAL_TYPE == TILE_MATERIAL_WAVING_LEAVES && ENABLE_WAVING_LEAVES) || (MATERIAL_TYPE == TILE_MATERIAL_WAVING_PLANTS && ENABLE_WAVING_PLANTS)
	float disp_x;
	float disp_z;

	float tOffset = (wpos.x + wpos.y) * 0.001 + wpos.z * 0.002;
	disp_x = (smoothTriangleWave(animationTimer * 23.0 + tOffset) +
		smoothTriangleWave(animationTimer * 11.0 + tOffset)) * 0.4;
	disp_z = (smoothTriangleWave(animationTimer * 31.0 + tOffset) +
		smoothTriangleWave(animationTimer * 29.0 + tOffset) +
		smoothTriangleWave(animationTimer * 13.0 + tOffset)) * 0.5;
#endif

	vec4 pos = vertexPosition;
#if MATERIAL_WAVING_LIQUID && ENABLE_WAVING_WATER
	// Generate waves with Perlin-type noise.
	// The constants are calibrated such that they roughly
	// correspond to the old sine waves.
	vec3 wavePos = wpos.xyz + cameraOffset;
	// The waves are slightly compressed along the z-axis to get
	// wave-fronts along the x-axis.
	wavePos.x /= WATER_WAVE_LENGTH * 3.0;
	wavePos.z /= WATER_WAVE_LENGTH * 2.0;
	wavePos.z += animationTimer * WATER_WAVE_SPEED * 10.0;
	pos.y += (snoise(wavePos) - 1.0) * WATER_WAVE_HEIGHT * 5.0;
#elif MATERIAL_TYPE == TILE_MATERIAL_WAVING_LEAVES && ENABLE_WAVING_LEAVES
	pos.x += disp_x;
	pos.y += disp_z * 0.1;
	pos.z += disp_z;
#elif MATERIAL_TYPE == TILE_MATERIAL_WAVING_PLANTS
	// Terraverse: a small plant (client/sprigs) carries its height over its
	// foot, in blocks, as how far its normal is longer than one: it bends in
	// the wind from its foot up, its tips most, whatever the setting says
	float sway = length(vertexNormal) - 1.0;
	if (sway > 0.001) {
		vec3 at = wpos.xyz + cameraOffset;
		float t = animationTimer * 100.0; // seconds
		// gusts roll across the land; each plant shivers in them
		float gust = 0.55 + 0.45 * sin(t * 0.4 - at.x * 0.006 - at.z * 0.003);
		float shiver = sin(t * 2.1 + at.x * 0.05 + at.z * 0.03) + 0.4 * sin(t * 4.3 + at.x * 0.11 - at.z * 0.07);
		float bend = pow(sway, 1.5) * gust * 0.9; // node units (BS 10)
		pos.x += bend * (1.0 + 0.5 * shiver);
		pos.z += bend * 0.35 * sin(t * 1.7 + at.z * 0.05 - at.x * 0.02);
		pos.y -= bend * bend * 0.04; // (a bent stem is no longer)
	}
#if ENABLE_WAVING_PLANTS
	// bottom of plant doesn't wave
	else if (varTexCoord.y < 0.05) {
		pos.x += disp_x;
		pos.z += disp_z;
	}
#endif
#endif
#if MATERIAL_TYPE == TILE_MATERIAL_WAVING_LEAVES || MATERIAL_TYPE == TILE_MATERIAL_WAVING_PLANTS
	// Prevent z-fighting of oversized plants (not a small plant: it's its own solid shape)
	if (length(vertexNormal) < 1.001)
		pos.z += fract(wpos.y * 0.1) * 0.1;
#endif

	worldPosition = (mWorld * pos).xyz;
	gl_Position = mWorldViewProj * pos;

	eyeVec = -(mWorldView * pos).xyz;
	// (a small plant's is longer: see above; some are zero, kept so)
	vec3 unitNormal = length(vertexNormal) > 1.001 ? normalize(vertexNormal) : vertexNormal;
#ifdef SECONDSTAGE
	normalPass = normalize((unitNormal+1)/2);
#endif
	vNormal = unitNormal;

	// Terraverse: the light's left to the fragment (lighting.glsl): how open it is to the sky (the pre-baked
	// colours are halved, to keep from overflowing) and, in the alpha, how much of that is the sky's
	varColor = vec4(inVertexColor.rgb * 2.0, inVertexColor.a);

#ifdef ENABLE_DYNAMIC_SHADOWS
	if (f_shadow_strength > 0.0) {
#if MATERIAL_TYPE == TILE_MATERIAL_WAVING_PLANTS && ENABLE_WAVING_PLANTS
		// The shadow shaders don't apply waving when creating the shadow-map.
		// We are using the not waved vertexPosition to avoid ugly self-shadowing.
		vec4 shadow_pos = vertexPosition;
#else
		vec4 shadow_pos = pos;
#endif
		// (biased twice what the smoothed ground was: whole blocks' sharp edges shadowed themselves, 2026-12-22)
		ShadowPlace place = shadowPlace(mWorld * shadow_pos, vNormal, 2.0, 2.0);
		shadow_position = place.position;
		cosLight = place.cosLight;
		perspective_factor = place.perspective;
		f_normal_length = place.normalLength;
	}
#endif
}
