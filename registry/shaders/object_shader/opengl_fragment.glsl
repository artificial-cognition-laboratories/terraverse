#ifdef USE_ARRAY_TEXTURE
	uniform mediump sampler2DArray baseTexture;
#else
	uniform sampler2D baseTexture;
#endif

uniform lowp vec4 fogColor;
uniform float fogDistance;
uniform float fogShadingParameter;

// The cameraOffset is the current center of the visible world.
uniform highp vec3 cameraOffset;
uniform float animationTimer;
#ifdef ENABLE_DYNAMIC_SHADOWS
	// where it falls on the shadow map (shadow_place.glsl, in the vertex shader)
	VARYING_ float cosLight;
	VARYING_ float f_normal_length;
	VARYING_ vec3 shadow_position;
	VARYING_ float perspective_factor;
#endif


VARYING_ vec3 vNormal;
// World position in the visible world (i.e. relative to the cameraOffset.)
// This can be used for many shader effects without loss of precision.
// If the absolute position is required it can be calculated with
// cameraOffset + worldPosition (for large coordinates the limits of float
// precision must be considered).
VARYING_ vec3 worldPosition;
#ifdef USE_INSTANCING
flat VARYING_ vec3 varOwn; // a plant's own colour (variation.glsl: ownOf)
#ifdef USE_SWAY
flat VARYING_ vec3 varField; // a small plant's field's and the land's drift there, for its green (variation.glsl)
#endif
#endif
VARYING_ lowp vec4 varColor;
VARYING_ lowp vec3 varPaint;
CENTROID_ VARYING_ mediump vec2 varTexCoord;
#ifdef USE_ARRAY_TEXTURE
flat VARYING_ uint varTexLayer;
#endif
VARYING_ highp vec3 eyeVec;

#include "shadow_map.glsl"
#include "lighting.glsl"
#include "canopy.glsl"
#include "variation.glsl"
#include "effect_lights.glsl"

#ifdef USE_LEAF_TEXTURE
// Terraverse: a leaf's pattern (2026-12-22), laid over a crown's leaf faces by where they are; its holes seen through
uniform sampler2D texture2;
const float LEAF_REPEAT = 2.0; // times across a block
// (its holes open at every distance, 2026-12-24: closed past a texel a pixel against moiré, 12-23, a crown far off
// was solid; the moiré's a level of detail's to fix)
#endif



void main(void)
{
	vec2 uv = varTexCoord.st;
#ifdef USE_LEAF_TEXTURE
	// (its footprint found first, before any discard or branch: derivatives in one only some pixels take are undefined)
	vec3 leafAt = (worldPosition + cameraOffset) / 10.0 * LEAF_REPEAT; // (BS: 10 a block)
	vec3 leafN = abs(vNormal);
	vec2 leafUV = leafN.x > leafN.y && leafN.x > leafN.z ? leafAt.zy : (leafN.y > leafN.z ? leafAt.xz : leafAt.xy);
#endif

#ifdef USE_ARRAY_TEXTURE
	vec4 base = texture(baseTexture, vec3(uv, float(varTexLayer))).rgba;
#else
	vec4 base = texture2D(baseTexture, uv).rgba;
#endif

	// Handle transparency by discarding pixel as appropriate.
#ifdef USE_DISCARD
	if (base.a == 0.0)
		discard;
#endif
#ifdef USE_DISCARD_REF
	if (base.a < 0.5)
		discard;
#endif

#ifdef USE_LEAF_TEXTURE
	if (varTexCoord.y > 0.5) {
		// (its finest level only: a smaller one averages its holes into its leaves, and far off a crown was all hole)
		vec4 leaf = textureLod(texture2, vec2(fract(leafUV.x), 1.0 - fract(leafUV.y)), 0.0);
		if (leaf.a < 0.5)
			discard;
		// (each channel's share of the brightest: the pattern's shade, not its hue)
		vec3 tint = leaf.rgb / max(max(leaf.r, leaf.g), max(leaf.b, 0.001));
		base.rgb *= mix(vec3(1.0), tint, 0.6);
	}
#endif

#ifdef USE_INSTANCING
	// Terraverse: a plant's colour (its vertices') its own, and drifting across the land as the ground's (variation.glsl)
#ifdef USE_SWAY
	// (a small plant's is its picture's, its vertices white: read off them, no sprite ever drifted, 2026-12-28)
	base.rgb *= varOwn * mix(vec3(1.0), varField, grassy(base.rgb * varPaint));
#else
	base.rgb *= varOwn * driftOf(varColor.rgb, (worldPosition + cameraOffset).xz / 10.0);
#endif
#endif

	// Terraverse: lit as a block is (lighting.glsl), the star only where the shadow map lets it through
	float visible = 1.0;
#ifdef ENABLE_DYNAMIC_SHADOWS
	if (f_shadow_strength > 0.0)
		visible = sunVisible(shadow_position, cosLight);
#endif
	vec4 col = vec4(base.rgb * lightOn(vNormal, varColor.rgb, varColor.a, visible, canopyOver(worldPosition)), 1.0);
	// a fireball's or a torch's glow on what it passes (sprint 183), on its paint as well as its texture: a
	// creature or a body is painted by its vertices (sprint 189: else lit as the light's bare colour)
	col.rgb += base.rgb * varPaint * effectLight(worldPosition, vNormal);

	// Due to a bug in some (older ?) graphics stacks (possibly in the glsl compiler ?),
	// the fog will only be rendered correctly if the last operation before the
	// clamp() is an addition. Else, the clamp() seems to be ignored.
	// E.g. the following won't work:
	//      float clarity = clamp(fogShadingParameter
	//		* (fogDistance - length(eyeVec)) / fogDistance), 0.0, 1.0);
	// As additions usually come for free following a multiplication, the new formula
	// should be more efficient as well.
	// Note: clarity = (1 - fogginess)
	float clarity = clamp(fogShadingParameter
		- fogShadingParameter * length(eyeVec) / fogDistance, 0.0, 1.0);
	float fogColorMax = max(max(fogColor.r, fogColor.g), fogColor.b);
	// Prevent zero division.
	if (fogColorMax < 0.0000001) fogColorMax = 1.0;
	// For high clarity (light fog) we tint the fog color.
	// For this to not make the fog color artificially dark we need to normalize using the
	// fog color's brightest value. We then blend our base color with this to make the fog.
	col = mix(fogColor * pow(fogColor / fogColorMax, vec4(2.0 * clarity)), col, clarity);
	col = vec4(col.rgb, base.a);

	gl_FragColor = col;
}
