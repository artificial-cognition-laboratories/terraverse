uniform mat4 mWorld;
uniform float animationTimer;
uniform lowp vec4 materialColor;

VARYING_ vec3 vNormal;
VARYING_ vec3 worldPosition;
#ifdef USE_INSTANCING
#include "variation.glsl"
uniform highp vec3 cameraOffset;
flat VARYING_ vec3 varOwn; // a plant's own colour, by where it stands (sprint 162)
#ifdef USE_SWAY
flat VARYING_ vec3 varField; // its field's and the land's drift there, for its green (variation.glsl)
#endif
#endif
VARYING_ lowp vec4 varColor;
VARYING_ lowp vec3 varPaint; // Terraverse: its own colour, without the light: what an effect's light shows (sprint 189)
CENTROID_ VARYING_ mediump vec2 varTexCoord;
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

#ifdef USE_SKINNING
layout (std140) uniform JointMatrices {
	mat4 joints[MAX_JOINTS];
};
#endif

#ifdef USE_PLANT_BONES
uniform sampler2D texture1; // its bones' poses (plants::Bent)
#endif

void main(void)
{
#ifdef USE_SKINNING
	uvec4 jids = inVertexJointIDs;
	vec4 skinPos = inVertexPosition;
	vec3 skinNormal = inVertexNormal;
	// Alternatively: Introduce neutral bone at index 0 with identity matrix?
	if (inVertexWeights != vec4(0.0)) {
		// Note that this deals correctly with a disabled vertex attribute.
		mat4 mSkin =
				inVertexWeights.x * joints[jids.x] +
				inVertexWeights.y * joints[jids.y] +
				inVertexWeights.z * joints[jids.z] +
				inVertexWeights.w * joints[jids.w];
		skinPos = vec4((mSkin * vec4(inVertexPosition.xyz, 1.0)).xyz, 1.0);
		skinNormal = (mSkin * vec4(inVertexNormal, 0.0)).xyz;
	}
#else
	vec4 skinPos = inVertexPosition;
	vec3 skinNormal = inVertexNormal;
#endif
#ifdef USE_PLANT_BONES
	// Terraverse: a bent plant's vertex moved by its bone's pose, a 3×4 matrix in three texels of the bone's row
	// (plants::Bent); its texture coordinate's x is its bone, −1 none (its texture's a single colour)
	int bone = int(floor(inTexCoord0.x + 0.5));
	if (bone >= 0) {
		vec4 r0 = texelFetch(texture1, ivec2(0, bone), 0);
		vec4 r1 = texelFetch(texture1, ivec2(1, bone), 0);
		vec4 r2 = texelFetch(texture1, ivec2(2, bone), 0);
		vec4 p = vec4(skinPos.xyz, 1.0);
		skinPos = vec4(dot(r0, p), dot(r1, p), dot(r2, p), 1.0);
		vec4 n = vec4(skinNormal, 0.0);
		skinNormal = vec3(dot(r0, n), dot(r1, n), dot(r2, n));
	}
#endif
#ifdef USE_INSTANCING
	// Terraverse: placed by its instance (the world transform's the identity: mWorld* are the view's)
	mat4 instanceWorld = mat4(inInstance0, inInstance1, inInstance2, inInstance3);
	vec3 foot = (inInstance3.xyz + cameraOffset) / 10.0;
#ifdef USE_SWAY
	varOwn = tuftOf(foot);
	// (its drift with its field, once a plant: a meadow's are most of the pixels drawn, and these are noise)
	varField = tuftField(foot) * driftOf(vec3(0.0, 1.0, 0.0), foot.xz);
#else
	varOwn = ownOf(foot);
#endif
	float above = skinPos.y; // (blocks over its foot, as made: USE_SWAY's)
	skinPos = instanceWorld * skinPos;
	skinNormal = (instanceWorld * vec4(skinNormal, 0.0)).xyz;
#ifdef USE_SWAY
	// Terraverse (sprint 170): a grass's tuft bent by the wind from its foot up, its tips most, all one way across
	// the land (as the map's small plants are, nodes_shader); gusts roll over it and each tuft shivers in them
	if (above > 0.0) {
		vec3 at = skinPos.xyz + cameraOffset;
		float t = animationTimer * 100.0; // seconds
		float gust = 0.55 + 0.45 * sin(t * 0.4 - at.x * 0.006 - at.z * 0.003);
		float shiver = sin(t * 2.1 + at.x * 0.05 + at.z * 0.03) + 0.4 * sin(t * 4.3 + at.x * 0.11 - at.z * 0.07);
		float tall = length(inInstance1.xyz) / 10.0; // (blocks a mesh a block tall stands: a tall grass sways further)
		float bend = pow(above, 1.5) * gust * (0.2 + 0.6 * min(tall, 1.5)); // BS
		skinPos.x += bend * (1.0 + 0.5 * shiver);
		skinPos.z += bend * 0.35 * sin(t * 1.7 + at.z * 0.05 - at.x * 0.02);
		skinPos.y -= bend * bend * 0.02; // (a bent blade is no longer)
	}
#endif
#endif

#ifdef USE_ARRAY_TEXTURE
	varTexLayer = inVertexAux;
#endif
	varTexCoord = (mTexture * vec4(inTexCoord0.xy, 1.0, 1.0)).st;

	gl_Position = mWorldViewProj * skinPos;

	vNormal = (mWorld * vec4(skinNormal, 0.0)).xyz;
	worldPosition = (mWorld * skinPos).xyz;
	eyeVec = -(mWorldView * skinPos).xyz;

	vec4 color = inVertexColor;
	varPaint = inVertexColor.rgb;

#ifdef USE_INSTANCING
	color *= inInstanceLight_raw.bgra; // (its light, as materialColor is a single draw's)
#else
	color *= materialColor;
#endif

	// Terraverse: the light's left to the fragment (lighting.glsl): how open it is to the sky (halved, as a block's)
	// and, in the alpha, how much of that is the sky's
	varColor = vec4(color.rgb * 2.0, color.a);

#ifdef ENABLE_DYNAMIC_SHADOWS
	if (f_shadow_strength > 0.0) {
		// (nudged along its normal as a block is, near: at 0.1 a body shadowed itself in stripes, 2026-12-22)
		ShadowPlace place = shadowPlace(mWorld * skinPos, vNormal, 1.0, 1e3 * (0.5 + f_textureresolution / 1024.0));
		shadow_position = place.position;
		cosLight = place.cosLight;
		perspective_factor = place.perspective;
		f_normal_length = place.normalLength;
	}
#endif
}
