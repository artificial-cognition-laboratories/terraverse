// Where a point falls on the shadow map (Luanti's perspective-distorted map), nudged off its surface so it doesn't
// shade itself. The vertex shaders place their vertices; ground_march places each pixel's hit. Terraverse, sprint 159:
// out of nodes_shader's and object_shader's vertex shaders.
#ifndef SHADOW_PLACE_GLSL
#define SHADOW_PLACE_GLSL
#include "shadow_uniforms.glsl"
#ifdef ENABLE_DYNAMIC_SHADOWS

vec4 getRelativePosition(in vec4 position)
{
	vec2 l = position.xy - CameraPos.xy;
	vec2 s = l / abs(l);
	s = (1.0 - s * CameraPos.xy);
	l /= s;
	return vec4(l, s);
}

float getPerspectiveFactor(in vec4 relativePosition)
{
	float pDistance = length(relativePosition.xy);
	float pFactor = pDistance * xyPerspectiveBias0 + xyPerspectiveBias1;
	return pFactor;
}

vec4 applyPerspectiveDistortion(in vec4 position)
{
	vec4 l = getRelativePosition(position);
	float pFactor = getPerspectiveFactor(l);
	l.xy /= pFactor;
	position.xy = l.xy * l.zw + CameraPos.xy;
	position.z *= zPerspectiveBias;
	return position;
}

struct ShadowPlace
{
	vec3 position;     // on the map (−1..1), for sunVisible (shadow_map.glsl)
	float cosLight;    // how squarely the surface faces the star (its normal's; a plant's, none, from the side)
	float perspective; // the map's stretch here, for the soft shadows' radius
	float normalLength; // its normal's length: 0, a plant's crossed quads, which face no way
};

// `world`: the point with the world transform applied (as m_ShadowViewProj takes it), `normal` the same; `offset` and
// `bias` how far it's nudged along its normal and toward the star (nodes 2 and 1, objects their own)
ShadowPlace shadowPlace(vec4 world, vec3 normal, float offset, float bias)
{
	ShadowPlace s;
	s.normalLength = length(normal);
	s.perspective = getPerspectiveFactor(getRelativePosition(m_ShadowViewProj * world));
	vec3 n = vec3(0.0);
	float shift, z_bias;
	if (s.normalLength > 0.0) {
		n = normal / s.normalLength;
		s.cosLight = max(1e-5, dot(n, -v_LightDirection));
		float sinLight = pow(1.0 - pow(s.cosLight, 2.0), 0.5);
		shift = offset * s.perspective * s.perspective * sinLight * min(f_shadowfar, 500.0) /
				xyPerspectiveBias1 / f_textureresolution;
		z_bias = bias * sinLight / s.cosLight;
	} else {
		s.cosLight = clamp(dot(v_LightDirection, normalize(vec3(v_LightDirection.x, 0.0, v_LightDirection.z))), 1e-2, 1.0);
		float sinLight = pow(1.0 - pow(s.cosLight, 2.0), 0.5);
		shift = 0.0;
		z_bias = 3.6e3 * sinLight / s.cosLight;
	}
	z_bias *= s.perspective * s.perspective / f_textureresolution / f_shadowfar;
	s.position = applyPerspectiveDistortion(m_ShadowViewProj * (world + vec4(shift * n, 0.0))).xyz;
#if !defined(ENABLE_TRANSLUCENT_FOLIAGE) || !defined(MATERIAL_TYPE) || MATERIAL_TYPE != TILE_MATERIAL_WAVING_LEAVES
	s.position.z -= z_bias;
#endif
	return s;
}

#endif
#endif
