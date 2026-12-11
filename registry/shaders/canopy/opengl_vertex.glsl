// The canopy, drawn from straight above (sprint 162, views/game/shadows/canopy.h): each crown's height where it stands,
// by its instance's place (the instanced twin; mWorld* are the view's, an identity world)
VARYING_ highp float varHeight; // scene y

void main(void)
{
	vec4 pos = inVertexPosition;
#ifdef USE_INSTANCING
	pos = mat4(inInstance0, inInstance1, inInstance2, inInstance3) * pos;
#endif
	varHeight = pos.y;
	gl_Position = mWorldViewProj * pos;
}
