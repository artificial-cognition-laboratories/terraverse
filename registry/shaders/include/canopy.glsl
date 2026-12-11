// The canopy over a place (sprint 162): how much of the sky straight over it the crowns round the eye take, from the
// height of the highest crown over each spot, seen from straight above (views/game/shadows/canopy.h). Drawn in the
// shadows' pass: without them, none.
#ifndef CANOPY_GLSL
#define CANOPY_GLSL
#ifdef ENABLE_DYNAMIC_SHADOWS
uniform sampler2D canopyMap;  // a texel a spot: its highest crown's height (scene y) + CANOPY_LIFT; 0 none
uniform vec4 canopyPlace;     // its corner (scene x, z), a scene unit's share of its width, 1 drawn (0: none)

const float CANOPY_LIFT = 10000.0; // (Canopy::LIFT)
const float CANOPY_SPREAD = 15.0;  // scene units either side the crowns over a place are looked for (the sky's wide)
const float CANOPY_UNDER = 20.0;   // scene units under a crown's top a place is under it in full (its top leaves: not)
const float CANOPY_GAPS = 1.6;     // its crowns are drawn coarse, with gaps between their voxels: under a crown, ~60% of
                                   // the spots looked at find it, and that's under it in full

// 0 open .. 1 under crowns all round, for a place in the scene
float canopyOver(vec3 at)
{
	if (canopyPlace.w < 0.5)
		return 0.0;
	vec2 uv = (at.xz - canopyPlace.xy) * canopyPlace.z;
	vec2 edge = min(uv, 1.0 - uv);
	float inside = smoothstep(0.0, 0.1, min(edge.x, edge.y)); // (fading out toward its edge)
	if (inside <= 0.0)
		return 0.0;
	float step = CANOPY_SPREAD * canopyPlace.z;
	float cover = 0.0;
	for (int dz = -1; dz <= 1; dz++)
		for (int dx = -1; dx <= 1; dx++) {
			float top = texture2D(canopyMap, uv + vec2(float(dx), float(dz)) * step).r;
			if (top > 0.5)
				cover += smoothstep(0.25 * CANOPY_UNDER, CANOPY_UNDER, top - CANOPY_LIFT - at.y);
		}
	return inside * min(1.0, CANOPY_GAPS * cover / 9.0);
}
#else
float canopyOver(vec3 at)
{
	return 0.0;
}
#endif
#endif
