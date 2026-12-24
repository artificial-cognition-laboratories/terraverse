// The light outdoors, as every world shader takes it (sprint 159): the star, the sky, and the ground's bounce, from the
// body's own air (client/views/game/view/daylight.h sets the uniforms each frame). One function, so a block, an object,
// the ground and the far view are lit alike.
#ifndef LIGHTING_GLSL
#define LIGHTING_GLSL

uniform vec3 sunWay;   // toward the brighter star (scene axes), unit
uniform vec3 sunLight; // its light after the air (its colour, brightest channel 1 in full day; 0 once it's down)
uniform vec3 skyLight; // the sky's light on a surface facing up: its upper half, cosine-weighted, as the sky's drawn
uniform vec3 groundAlbedo; // the ground's colour about the eye (linear; GroundBounce, sprint 161): what it sends back up

// Tuning, by eye against `bun shots:look`: how much each light gives, and what the ground sends back up.
const float SUN = 0.85;   // the star's, on a face square to it
const float SKY = 0.8;    // the sky's, on a face looking straight up
const float BOUNCE = 1.0; // how much of what the ground sends back up reaches what faces it (its albedo's, groundAlbedo)
const vec3 NIGHT = vec3(0.010, 0.012, 0.020); // starlight and airglow: a moonless night isn't black
const vec3 ARTIFICIAL = vec3(1.04, 0.80, 0.56); // a flame's light, as the eye takes it at night (~2400 K, adapted); a held torch's effect light matches it (sprint 189)
// A lamp's tail (sprint 197): its level falls a step a block, and through the light curve its far half is a few
// percent, black on screen: a lamp lit three blocks and no further. Its light raised to this, so what reaches 13
// blocks still shows faintly in the dark (level 4: 22% → 40%, level 1: 3% → 12%); at the lamp it's unchanged.
const float LAMP_TAIL = 0.55;
// The eye's adaptation, done on the light rather than the screen (auto exposure keys on a bright sky at dusk and
// leaves the land black): the outdoor light's level against noon's, lifted by its square root, so a dusk at a
// quarter of noon reads at half, never more than ADAPT. Lamps aren't adapted: a torch at dusk still stands out.
const float NOON = 1.1;   // the outdoor light's luminance at noon, by the terms below (sun high, a clear sky)
const float ADAPT = 2.5;
// Leaves (FOLIAGE, sprint 160) are thin and let light through: the star wraps round a leaf's sides, comes through it from
// behind, and the sky reaches one facing down through the gaps of what's over it.
const float LEAF_WRAP = 0.5;    // how far past side-on the star still reaches a leaf, as a share of its face's
const float LEAF_THROUGH = 0.4; // the star through a leaf from behind, against its face's
const float LEAF_SKY = 0.7;     // the sky on a leaf facing straight down, against one facing up
// Under the crowns (sprint 162: canopy.glsl): the sky straight over is taken, the sky from the sides less so, and the
// ground round about is in their shade too, so it sends back less of the star's
const float CANOPY = 0.75;      // of the sky over a face looking straight up, under crowns all round
const float CANOPY_SIDE = 0.45; // of the sky on a face looking sideways, against one looking up

// The light falling on a surface, to multiply its colour by.
//   normal:   which way it faces (any length; none, a plant's crossed quads: lit from every side alike)
//   open:     how open it is to the sky, its corners' occlusion with it (the mesher's light, 0..1; encode_light's sky falloff in it)
//   sunShare: how much of `open` is the sky's rather than a lamp's (the vertex light's alpha)
//   visible:  how much of the star reaches it (the shadow map's sunVisible; 1 without one)
//   covered:  how much it's under crowns (canopy.glsl's canopyOver; 0 in the open)
//   leaf:     lit as leaves are (FOLIAGE's, in a shader that draws both: the far view's crowns, sprint 178)
vec3 lightOn(vec3 normal, vec3 open, float sunShare, float visible, float covered, bool leaf)
{
	float len = length(normal);
	vec3 n = len > 1e-3 ? normal / len : vec3(0.0);
	float toward = dot(n, sunWay);
	float facing = leaf ? (len > 1e-3 ? max((toward + LEAF_WRAP) / (1.0 + LEAF_WRAP), 0.0) + LEAF_THROUGH * max(-toward, 0.0) : 0.6)
			: (len > 1e-3 ? max(toward, 0.0) : 0.5);
	float up = leaf ? (len > 1e-3 ? mix(LEAF_SKY, 1.0, n.y * 0.5 + 0.5) : 0.85) : (len > 1e-3 ? n.y * 0.5 + 0.5 : 0.6);
	vec3 sky = SKY * skyLight;
	vec3 sun = SUN * sunLight;
	// (the eye's adapted to the open's light, not the shade it's looking into)
	float level = dot(sun * max(sunWay.y, 0.0) + sky, vec3(0.2126, 0.7152, 0.0722));
	vec3 shaded = sky * (1.0 - CANOPY * covered * mix(CANOPY_SIDE, 1.0, max(n.y, 0.0)));
	vec3 ground = BOUNCE * groundAlbedo * (sun * max(sunWay.y, 0.0) * (1.0 - CANOPY * covered) + sky * (1.0 - CANOPY * covered));
	vec3 natural = sun * facing * visible + mix(ground, shaded, up) + NIGHT;
	natural *= min(sqrt(NOON / max(level, 1e-4)), ADAPT);
	vec3 lamp = pow(max(open * (1.0 - sunShare), vec3(0.0)), vec3(LAMP_TAIL));
	return open * sunShare * natural + lamp * ARTIFICIAL;
}

// as the shader's made: leaves where it draws them (FOLIAGE)
vec3 lightOn(vec3 normal, vec3 open, float sunShare, float visible, float covered)
{
#ifdef FOLIAGE
	return lightOn(normal, open, sunShare, visible, covered, true);
#else
	return lightOn(normal, open, sunShare, visible, covered, false);
#endif
}

#endif
