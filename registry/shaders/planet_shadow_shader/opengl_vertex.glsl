// The land's depth as the lab's sun sees it (planetarium/bench/shadows.h): lifted as planet_lit_shader lifts it, so its
// shadows fall from the land as drawn. mWorldViewProj is the map's (an identity view, its projection the sun's).
uniform mat4 mWorld;
uniform float litLift;
uniform vec3 litCentreV;

VARYING_ highp float varDepth;

void main(void)
{
	vec4 position = inVertexPosition;
	if (litLift > 0.0) {
		vec3 out_ = normalize((mWorld * position).xyz - litCentreV);
		position.xyz += out_ * (inTexCoord0.x * litLift);
	}
	gl_Position = mWorldViewProj * position;
	varDepth = gl_Position.z;
}
