// A body's land from its tiles, lit from where its star is (planetarium/lit.h).
uniform mat4 mWorld;
// 1: stand-ins (planetarium/lit.h): their depth squeezed into just short of the
// far plane, in order, so they show only where nothing's drawn yet
uniform float litBehind;
// the lab's (planetarium/bench): each block over the sea drawn this many scene units higher, out from the centre
uniform float litLift;
uniform vec3 litCentreV;

VARYING_ lowp vec4 varColor;
VARYING_ lowp float varSkirt; // 1: a skirt, hung below a tile's edge to fill a crack (far/mesh.cpp)
VARYING_ highp vec3 varWorld;
VARYING_ mediump vec3 varNormal;
VARYING_ highp float varHeight;
VARYING_ mediump vec2 varTexCoord;
VARYING_ highp vec2 varBlocks; // a far tile's: where in it, blocks from its corner (far/tiles/workers.cpp onPlanet)

void main(void)
{
	// (a tile's world is a translation only: a way in the world is the same way in its own)
	vec4 position = inVertexPosition;
	if (litLift > 0.0) {
		vec3 out_ = normalize((mWorld * position).xyz - litCentreV);
		position.xyz += out_ * (inTexCoord0.x * litLift);
	}
	varWorld = (mWorld * position).xyz;
	varNormal = (mWorld * vec4(inVertexNormal, 0.0)).xyz;
	// blocks over the sea (far/tiles.cpp onPlanet)
	varHeight = inTexCoord0.x;
	// a globe's: where on its texture (planetarium/globe.h)
	varTexCoord = inTexCoord0.xy;
	varBlocks = inTexCoord1.xy;
	varColor = inVertexColor;
	varSkirt = inVertexColor.a < 0.5 ? 1.0 : 0.0;
	gl_Position = mWorldViewProj * position;
	if (litBehind > 0.5)
		gl_Position.z = 0.9980 * gl_Position.w + 0.0019 * gl_Position.z; // (linear in clip space: by z / w, clamped, a triangle behind the eye was clipped wrong)
}
