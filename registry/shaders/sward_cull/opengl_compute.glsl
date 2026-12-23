#version 430
// Terraverse: the grass in view chosen on the GPU (sprint 170, sward::Gpu), as the plants are (plants_cull). Passes
// over the same buffers, by params[0].x:
//   0. the counts zeroed;
//   1. each tuft: out of reach or view, gone; else its detail by how far off it is (16, 8, then 4 voxels a node), and
//      whether it's drawn at all: further off, fewer tufts (those of the highest rank go first, shrinking into the
//      ground as they go, so nothing pops), each a little wider for it; each of its mesh's buffers counted;
//   2. one thread: the commands' instances laid end to end;
//   3. each tuft chosen: its instance written into each of its buffers' commands.
// The CPU says only where the tufts are (a block's at a time, written when they change), which meshes there are, and
// where each block is drawn.
layout(local_size_x = 64) in;

struct Tuft
{
	vec4 local[4]; // its mesh to its block's (columns): turned, on the ground, a little taller or shorter than its mesh
	uint block;    // its block's slot (blocks[])
	uint species;  // which grass (species[]); NONE: a free slot
	uint light;    // as an instance's (SColor)
	float rank;    // 0..1 among its node's: the highest go first
};
struct Species
{
	float top;     // its mesh's height (blocks)
	float radius;  // round its foot, blocks
	uint mesh[3];  // at each detail, finest first; none: ~0u
	uint facing;   // the details (bit 0: finest) whose mesh is a quad turned to face the eye, about its up
	uint pad[2];
};

layout(std430, binding = 0) readonly buffer Tufts { Tuft tufts[]; };
layout(std430, binding = 1) readonly buffer Blocks { mat4 blocks[]; };   // none drawn: all zero
layout(std430, binding = 2) readonly buffer AllSpecies { Species species[]; };
layout(std430, binding = 3) readonly buffer Meshes { uvec2 meshes[]; };   // first command, buffers
layout(std430, binding = 4) buffer Commands { uint commands[]; };         // DrawElementsIndirectCommand, 5 each
layout(std430, binding = 5) buffer Counts { uint counts[]; };             // each command's, then its cursor
layout(std430, binding = 6) buffer Chosen { uvec2 chosen[]; };            // each tuft's mesh + 1 (0: none), its fade
layout(std430, binding = 7) writeonly buffer Instances { uint instances[]; }; // SInstance: 16 floats and a colour

layout(location = 0) uniform vec4 params[9];
// 0: pass, tufts, commands, the instances' room
// 1: the eye (scene, BS), BS
// 2: the near ring's edge, the middle's, the reach (nodes), the species
// 3–8: the view's planes (normal, distance)

const uint NONE = 0xFFFFFFFFu;
const float FADE = 0.08;     // of a rank, the span a tuft shrinks over as it's let go
const float THINNEST = 0.2;  // of the tufts, those left at the reach
const float WIDEST = 1.8;    // a tuft widened at most, standing in for those let go

// Of the tufts, the share drawn this far off (nodes): all in the near ring, thinning to the reach
float kept(float away)
{
	float near = params[2].x, middle = params[2].y, reach = params[2].z;
	if (away <= near)
		return 1.0;
	if (away <= middle)
		return mix(1.0, 0.45, (away - near) / (middle - near));
	return mix(0.45, THINNEST, clamp((away - middle) / (reach - middle), 0.0, 1.0));
}

int levelOf(float away)
{
	return away <= params[2].x ? 0 : away <= params[2].y ? 1 : 2;
}

// Turned about its up so its quad (its mesh's x and y) faces the eye
mat4 facingEye(mat4 world)
{
	vec3 up = normalize(world[1].xyz);
	vec3 to = params[1].xyz - world[3].xyz;
	to -= up * dot(to, up);
	if (dot(to, to) < 1e-6)
		return world;
	to = normalize(to);
	world[0] = vec4(normalize(cross(up, to)) * length(world[0].xyz), 0.0);
	world[2] = vec4(to * length(world[2].xyz), 0.0);
	return world;
}

mat4 worldOf(Tuft t, Species s, float shrink, float widen)
{
	mat4 local = mat4(t.local[0], t.local[1], t.local[2], t.local[3]);
	// shrunk into the ground as it goes; wider where it stands in for others
	local[1] *= shrink;
	local[0] *= widen;
	local[2] *= widen;
	return blocks[t.block] * local;
}

void choose(uint i)
{
	chosen[i] = uvec2(0u);
	Tuft t = tufts[i];
	if (t.species >= uint(params[2].w))
		return;
	mat4 block = blocks[t.block];
	if (block[3][3] == 0.0)
		return; // (its block isn't drawn)
	mat4 at = block * mat4(t.local[0], t.local[1], t.local[2], t.local[3]);
	float bs = params[1].w;
	float away = length(at[3].xyz - params[1].xyz) / bs;
	if (away > params[2].z)
		return;
	float keep = kept(away);
	if (t.rank >= keep)
		return;
	Species s = species[t.species];
	// its ball: round its middle, as tall as it stands and as wide as its grass spreads
	float tall = length(at[1].xyz) / bs * s.top;
	vec3 middle = (at * vec4(0.0, 0.5 * s.top, 0.0, 1.0)).xyz;
	float radius = (max(tall, s.radius) + 0.5) * bs;
	for (int k = 0; k < 6; k++) {
		vec4 plane = params[3 + k];
		if (dot(plane.xyz, middle) + plane.w > radius)
			return;
	}
	int level = levelOf(away);
	uint mesh = NONE;
	for (int l = level; l >= 0 && mesh == NONE; l--) // (a finer one meanwhile, while it's made)
		mesh = s.mesh[l];
	for (int l = level + 1; l < 3 && mesh == NONE; l++)
		mesh = s.mesh[l];
	if (mesh == NONE)
		return;
	chosen[i] = uvec2(mesh + 1u, floatBitsToUint(clamp((keep - t.rank) / FADE, 0.0, 1.0)));
	for (uint b = 0u; b < meshes[mesh].y; b++)
		atomicAdd(counts[meshes[mesh].x + b], 1u);
}

void lay()
{
	uint n = uint(params[0].z), room = uint(params[0].w), at = 0u;
	for (uint c = 0u; c < n; c++) {
		uint count = min(counts[c], room - min(at, room));
		commands[5u * c + 1u] = count;
		commands[5u * c + 4u] = at;
		counts[n + c] = 0u;
		at += count;
	}
}

void place(uint i)
{
	uvec2 picked = chosen[i];
	if (picked.x == 0u)
		return;
	uint mesh = picked.x - 1u;
	Tuft t = tufts[i];
	Species s = species[t.species];
	float bs = params[1].w;
	float away = length((blocks[t.block] * t.local[3]).xyz - params[1].xyz) / bs;
	mat4 world = worldOf(t, s, uintBitsToFloat(picked.y), min(inversesqrt(kept(away)), WIDEST));
	if ((s.facing & (1u << uint(levelOf(away)))) != 0u && mesh == s.mesh[levelOf(away)])
		world = facingEye(world);
	uint n = uint(params[0].z);
	for (uint b = 0u; b < meshes[mesh].y; b++) {
		uint c = meshes[mesh].x + b;
		uint k = atomicAdd(counts[n + c], 1u);
		if (k >= commands[5u * c + 1u])
			continue; // (past the room)
		uint slot = commands[5u * c + 4u] + k;
		for (int col = 0; col < 4; col++)
			for (int row = 0; row < 4; row++)
				instances[17u * slot + uint(col * 4 + row)] = floatBitsToUint(world[col][row]);
		instances[17u * slot + 16u] = t.light;
	}
}

void main()
{
	uint pass = uint(params[0].x), i = gl_GlobalInvocationID.x;
	if (pass == 0u) {
		if (i < 2u * uint(params[0].z))
			counts[i] = 0u;
		return;
	}
	if (pass == 2u) {
		if (i == 0u)
			lay();
		return;
	}
	if (i >= uint(params[0].y))
		return;
	if (pass == 1u)
		choose(i);
	else
		place(i);
}
