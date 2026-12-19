// Effects' voxels (sprint 183, src/engine/render/effects): a unit cube drawn once a voxel, its instance's world
// its place and size, its light its colour (sRGB) and, in alpha, its emission (0 to 8, a 32nd a step)
VARYING_ lowp vec3 varColour;
VARYING_ mediump float varEmission;
VARYING_ mediump float varLit;

const vec3 SUN = vec3(0.37, 0.86, 0.35); // the scene's light from above, a little to the side (as Quads light)

void main(void)
{
	vec4 pos = inVertexPosition;
	vec3 normal = inVertexNormal;
#ifdef USE_INSTANCING
	mat4 world = mat4(inInstance0, inInstance1, inInstance2, inInstance3);
	pos = world * pos;
	normal = normalize(mat3(world) * normal);
	vec4 light = inInstanceLight_raw.bgra;
#else
	vec4 light = vec4(1.0);
#endif
	varColour = light.rgb;
	varEmission = light.a * 8.0;
	varLit = 0.55 + 0.45 * max(dot(normal, SUN), 0.0) + 0.1 * normal.y;
	gl_Position = mWorldViewProj * pos;
}
