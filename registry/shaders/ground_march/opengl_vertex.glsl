// Terraverse: a block's ground drawn from its heights (sprint 135, march::Pass). The box's corners in the block's flat
// space (BS, node 0's middle at 0); the eye brought into it, for each pixel's ray.
uniform highp mat4 mWorld;
uniform highp vec3 cameraPosition;
uniform highp vec3 cameraOffset;
uniform vec2 spans[16]; // each part's ground's floor and top, sixteenths over the block's floor: its box only so tall

const float BLOCK_BS = 10.0;

VARYING_ highp vec3 vLocal;
VARYING_ highp vec3 vEye;
flat VARYING_ vec4 vPart; // the part's box, sixteenths over the block's corner: x, z, floor, top (marched only in it)

void main(void)
{
	// (the box's corners at the block's floor or over its top: brought to its ground's)
	vec4 p = inVertexPosition;
	int part = int(inVertexColor.g * 255.0 + 0.5);
	vec2 span = spans[part];
	p.y = ((p.y > 0.0 ? span.y : span.x) / 16.0 - 0.5) * BLOCK_BS;
	vPart = vec4(float(part % 4) * 64.0, float(part / 4) * 64.0, span);
	vLocal = p.xyz;
	vEye = (inverse(mWorld) * vec4(cameraPosition - cameraOffset, 1.0)).xyz;
	gl_Position = mWorldViewProj * p;
}
