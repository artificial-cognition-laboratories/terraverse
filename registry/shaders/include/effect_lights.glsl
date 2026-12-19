// Lights effects give the world (sprint 183, library/render/effects: an effect's `light`): a few points, each lighting
// what's within its radius, nearly even near it, falling off smoothly to nothing there, brighter on what faces it. Scene units, about the
// camera offset, as worldPosition is. A radius of 0 is none.
#define EFFECT_LIGHTS 8
uniform vec4 effectLightPlace[EFFECT_LIGHTS]; // xyz, w its radius
uniform vec3 effectLightColour[EFFECT_LIGHTS]; // linear, scaled by its brightness

vec3 effectLight(vec3 at, vec3 normal)
{
	vec3 sum = vec3(0.0);
	for (int i = 0; i < EFFECT_LIGHTS; i++) {
		float r = effectLightPlace[i].w;
		if (r <= 0.0)
			continue;
		vec3 to = effectLightPlace[i].xyz - at;
		float d = length(to);
		// nearly even near it, then smoothly to nothing at its radius, as a placed lamp's light falls off
		// block by block (sprint 189: (1 - d/r)^2 was a glare at the hand and dim a step away)
		float x = clamp(d / r, 0.0, 1.0);
		float fall = (1.0 - x * x) * (1.0 - x * x);
		float facing = 0.35 + 0.65 * max(dot(normalize(normal), to / max(d, 1e-3)), 0.0);
		sum += effectLightColour[i] * fall * facing;
	}
	return sum;
}
