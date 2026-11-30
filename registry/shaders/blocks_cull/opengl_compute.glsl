#version 430
// Terraverse: the map's blocks culled on the GPU (sprint 137, GpuBlocks). Two passes over the same buffers, by
// params[0].x:
//   0. each block: its transform worked out (the eye's turn, moved to its middle: AtlasView::place, from an anchor
//      near the eye), written as its instance; culled by the view (its mesh's ball);
//   1. each draw command: on (one instance, its block's) if its block's in view, else off.
// The CPU writes the blocks and their commands only when a mesh changes.
layout(local_size_x = 64) in;

struct Block
{
	vec4 centre; // its mesh's origin from the anchor (nodes); w: 1 if held, 0 a free slot
	vec4 ball;   // its mesh's bounding ball: middle (its mesh's coordinates, BS), radius (BS)
};

layout(std430, binding = 0) readonly buffer Blocks { Block blocks[]; };
layout(std430, binding = 1) buffer Commands { uint commands[]; };           // DrawElementsIndirectCommand, 5 each
layout(std430, binding = 2) writeonly buffer Instances { uint instances[]; }; // SInstance: 16 floats and a colour
layout(std430, binding = 3) buffer Visible { uint visible[]; };             // each block's: in view

layout(location = 0) uniform vec4 params[11];
// 0: pass, blocks, commands, BS
// 1–4: the anchor's transform (columns): the eye's turn, and where the anchor lands in the scene (BS)
// 5–10: the view's planes (normal, distance), out of it where above a ball's radius

void place(uint i)
{
	Block b = blocks[i];
	if (b.centre.w == 0.0) {
		visible[i] = 0u;
		return;
	}
	mat4 world = mat4(params[1], params[2], params[3], params[4]);
	world[3].xyz += params[0].w * (mat3(world) * b.centre.xyz);
	for (int col = 0; col < 4; col++)
		for (int row = 0; row < 4; row++)
			instances[17u * i + uint(col * 4 + row)] = floatBitsToUint(world[col][row]);
	instances[17u * i + 16u] = 0xFFFFFFFFu; // (lit by its vertices)
	vec3 middle = (world * vec4(b.ball.xyz, 1.0)).xyz;
	uint seen = 1u;
	for (int k = 0; k < 6; k++) {
		vec4 plane = params[5 + k];
		if (dot(plane.xyz, middle) + plane.w > b.ball.w)
			seen = 0u;
	}
	visible[i] = seen;
}

void main()
{
	uint pass = uint(params[0].x), i = gl_GlobalInvocationID.x;
	if (pass == 0u) {
		if (i < uint(params[0].y))
			place(i);
		return;
	}
	if (i >= uint(params[0].z))
		return;
	commands[5u * i + 1u] = commands[5u * i] == 0u ? 0u : visible[commands[5u * i + 4u]];
}
