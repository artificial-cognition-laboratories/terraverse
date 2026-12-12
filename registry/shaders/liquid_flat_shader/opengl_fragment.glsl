// The flat water, lit as the grid's (water.glsl, sprint 169): no simulation under it, so only the fine ripples, still
// water's (no current is known here); a side as it faces.
#include "water.glsl"

uniform highp vec3 cameraOffset; // the scene's origin in the world (BS units)
uniform float animationTimer;    // s / 100
uniform lowp vec4 fogColor;
uniform float fogDistance;
uniform float fogShadingParameter;

VARYING_ highp vec3 eyeVec;
VARYING_ highp vec3 varPos;
VARYING_ highp vec3 varToEye;
VARYING_ mediump vec3 varNormal;
VARYING_ lowp vec3 varOwn;
VARYING_ mediump vec2 varLook;

const float BS = 10.0;

void main(void)
{
	vec3 world = (varPos + cameraOffset) / BS; // nodes
	// (a side's the same water as its top, lit as its surface is: a wall of glass mirrored the sky white)
	vec3 n = normalize(varNormal);
	n = n.y > 0.5 ? n / n.y : vec3(0.0, 1.0, 0.0);
	if (varNormal.y > 0.5) {
		vec2 fine = ripples(world.xz, vec2(0.0), animationTimer * 100.0, length(fwidth(world.xz)));
		n -= vec3(fine.x, 0.0, fine.y);
	}
	n = normalize(n);
	vec4 look = waterLook(n, normalize(varToEye), varOwn, varLook.y, varLook.x, 1.0);
	if (varNormal.y > 0.5)
		look = waterFoam(look, waterShore(varLook.y, world.xz, animationTimer * 100.0), varLook.x, 1.0);
	float clarity = clamp(fogShadingParameter - fogShadingParameter * length(eyeVec) / fogDistance, 0.0, 1.0);
	gl_FragColor = waterFogged(look, fogColor.rgb, clarity);
}
