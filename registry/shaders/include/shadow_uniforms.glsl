// The shadow map's uniforms (dynamicshadowsrender.cpp sets them), for both the vertex side (shadow_place.glsl) and the
// fragment side (shadow_map.glsl). Terraverse, sprint 159: out of nodes_shader and object_shader, which each had them.
#ifndef SHADOW_UNIFORMS_GLSL
#define SHADOW_UNIFORMS_GLSL
#ifdef ENABLE_DYNAMIC_SHADOWS
uniform sampler2D ShadowMapSampler;
uniform vec3 v_LightDirection; // the way the star's light travels (scene axes), unit
uniform float f_textureresolution;
uniform mat4 m_ShadowViewProj;
uniform float f_shadowfar;
uniform float f_shadow_strength; // 0: no shadows drawn now (the star's down)
uniform vec4 CameraPos;
uniform float xyPerspectiveBias0;
uniform float xyPerspectiveBias1;
uniform float zPerspectiveBias;

#if __VERSION__ >= 130
#define mtsmoothstep smoothstep
#else
float mtsmoothstep(in float edge0, in float edge1, in float x)
{
	float t = clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
	return t * t * (3.0 - 2.0 * t);
}
#endif
#endif
#endif
