// The liquid layer's fine water, lit (water.glsl, sprint 169): each pixel's normal from the simulation's own surface
// (the columns' unsnapped heights, between their middles: the tops are drawn on sixteenths, the light follows the
// water) and fine ripples carried by each column's current; as deep as its column's water.
#include "water.glsl"

uniform sampler2D texture0; // per column: r its top as drawn, g its ground, b its surface unsnapped, a its foam (sixteenths over the base; −1e9: none)
uniform sampler2D texture1; // per column: r g its current (x, z), nodes/s
uniform highp vec4 waterGrid;   // scene x, y, z of the grid's corner at its base; columns a side
uniform highp vec4 waterColour; // the liquid's; columns a node
uniform highp vec3 cameraOffset; // the scene's origin in the world (BS units)
uniform float animationTimer;    // s / 100
uniform lowp vec4 fogColor;
uniform float fogDistance;
uniform float fogShadingParameter;

VARYING_ highp vec3 eyeVec;
VARYING_ highp vec3 varPos;
VARYING_ highp vec3 varToEye;
VARYING_ highp vec2 varCol;
VARYING_ mediump vec3 varSide;
VARYING_ mediump float varOpen;

const float BS = 10.0;
const float NONE = -1.0e8;
const float CLIFF = 4.0; // sixteenths: a step this big beside it is a ledge or a wall, not its surface sloping

// A column's surface (sixteenths), or `here`'s where it's dry or past a ledge (so its slope stops at a bank)
float surfaceAt(ivec2 c, float here)
{
	int size = int(waterGrid.w);
	if (c.x < 0 || c.y < 0 || c.x >= size || c.y >= size)
		return here;
	float s = texelFetch(texture0, c, 0).b;
	return s > NONE && abs(s - here) < CLIFF ? s : here;
}

// The surface between the columns' middles (sixteenths)
float surfaceBetween(vec2 p, float here)
{
	vec2 at = p - 0.5;
	ivec2 c = ivec2(floor(at));
	vec2 f = at - floor(at);
	return mix(mix(surfaceAt(c, here), surfaceAt(c + ivec2(1, 0), here), f.x),
		mix(surfaceAt(c + ivec2(0, 1), here), surfaceAt(c + ivec2(1, 1), here), f.x), f.y);
}

void main(void)
{
	float res = waterColour.a;
	vec3 world = (varPos + cameraOffset) / BS; // nodes
	float time = animationTimer * 100.0;
	float span = length(fwidth(world.xz));
	vec3 n;
	float deep, foam = 0.0;
	if (dot(varSide, varSide) > 0.5) {
		// a column's side: the same water as its top, lit as its surface is (a wall of glass mirrored the sky white)
		n = vec3(0.0, 1.0, 0.0);
		deep = 1.0;
	} else {
		ivec2 c = ivec2(floor(varCol));
		vec4 t = texelFetch(texture0, c, 0);
		float here = t.b > NONE ? t.b : t.r;
		// sixteenths up over columns across: × res / 16 nodes a node
		const float E = 0.5;
		float sx = (surfaceBetween(varCol + vec2(E, 0.0), here) - surfaceBetween(varCol - vec2(E, 0.0), here)) / (2.0 * E) * res / 16.0;
		float sz = (surfaceBetween(varCol + vec2(0.0, E), here) - surfaceBetween(varCol - vec2(0.0, E), here)) / (2.0 * E) * res / 16.0;
		vec2 fine = ripples(world.xz, texelFetch(texture1, c, 0).rg, time, span);
		n = normalize(vec3(-sx - fine.x, 1.0, -sz - fine.y));
		deep = t.g > NONE ? (here - t.g) / 16.0 : 4.0;
		foam = max(t.a, waterShore(deep, world.xz, time));
	}
	vec4 look = waterLook(n, normalize(varToEye), waterColour.rgb, deep, varOpen, 1.0);
	look = waterFoam(look, foam, varOpen, 1.0);
	float clarity = clamp(fogShadingParameter - fogShadingParameter * length(eyeVec) / fogDistance, 0.0, 1.0);
	gl_FragColor = waterFogged(look, fogColor.rgb, clarity);
}
