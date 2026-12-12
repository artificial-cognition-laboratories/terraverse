// The liquid layer's flat water (client/world/sim/water/faces.cpp): a map block's faces, each its liquid's colour, and
// in its texture coordinates how open it is to the sky and how deep the water under it is (nodes). Lit by the
// fragment, as the grid's (water.glsl, sprint 169).
uniform mat4 mWorld;

VARYING_ highp vec3 eyeVec;
VARYING_ highp vec3 varPos;   // scene
VARYING_ highp vec3 varToEye; // scene
VARYING_ mediump vec3 varNormal;
VARYING_ lowp vec3 varOwn;
VARYING_ mediump vec2 varLook; // how open, how deep

void main(void)
{
	vec4 p = vec4(inVertexPosition.xyz, 1.0);
	gl_Position = mWorldViewProj * p;
	eyeVec = -(mWorldView * p).xyz;
	// (a block's transform only moves it: the scene's axes are its)
	vec3 eye = -transpose(mat3(mWorldView)) * mWorldView[3].xyz;
	varToEye = eye - p.xyz;
	varPos = (mWorld * p).xyz;
	varNormal = inVertexNormal;
	varOwn = inVertexColor.rgb;
	varLook = inTexCoord0.xy;
}
