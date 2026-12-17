#version 430
// Terraverse: the plants in view chosen on the GPU (sprint 136, plants::GpuDraw). Three passes over the same buffers,
// by params[0].x:
//   0. the counts zeroed (each thread one; a buffer clear on the CPU's side didn't take);
//   1. each plant: culled by the view (its ball), its detail picked by the ground's rule (detail::Sight: its voxels
//      never smaller than the LOD setting's pixels), its mesh at that detail; each of its mesh's buffers counted;
//   2. one thread: the commands' instances laid end to end (each command's first, its count);
//   3. each plant chosen: its instance written into each of its buffers' commands.
// Crowns keep to a budget (sprint 140): pass 1 tallies what the crowns in view would cost at their own detail and one
// and two coarser; pass 2 picks how many coarser next frame's are drawn (load[3]), so a dense wood costs no frames.
// The CPU says only where the plants are, which meshes there are, and where each block is drawn. Run once a look
// (plants::Cull): the eye's, and the sun's for the shadow map (sprint 160), each with its own commands and instances.
layout(local_size_x = 64) in;

struct Plant
{
	vec4 local[4]; // its mesh to its block's (columns)
	uint block;    // its block's slot (blocks[])
	uint species;  // which plant (species[]); NONE: a free slot
	uint light;    // its light, as an instance's (SColor)
	uint flags;    // 1: mirrored, 2: a crown (else a small plant: only near)
};
struct Species
{
	vec4 ball;     // its mesh's middle (xyz) and radius (w), in its own units (nodes)
	uint mesh[5];  // its mesh at each detail, finest first (16, 8, 4, 2, 1 voxels a node); none: ~0u
	uint pad[3];
};

layout(std430, binding = 0) readonly buffer Plants { Plant plants[]; };
layout(std430, binding = 1) readonly buffer Blocks { mat4 blocks[]; };
layout(std430, binding = 2) readonly buffer AllSpecies { Species species[]; };
layout(std430, binding = 3) readonly buffer Meshes { uvec2 meshes[]; }; // first command, buffers
layout(std430, binding = 4) buffer Commands { uint commands[]; };      // DrawElementsIndirectCommand, 5 each
layout(std430, binding = 5) buffer Counts { uint counts[]; };          // each command's, then its cursor
layout(std430, binding = 6) buffer Chosen { uint chosen[]; };          // each plant's mesh + 1 (0: none)
layout(std430, binding = 7) writeonly buffer Instances { uint instances[]; }; // SInstance: 16 floats and a colour
layout(std430, binding = 8) readonly buffer Hidden { uint hidden[]; };  // plants drawn by the CPU (bent)
layout(std430, binding = 9) buffer Wanted { uint wanted[]; };          // each species × detail: its nearest plant's distance;
                                                                         // then each block slot: its crowns not drawn (sprint 181)
                                                                         // (float bits; NONE: none), when asked (sprint 138)
layout(std430, binding = 10) buffer Load { uint load[]; };             // the crowns' indices at 0, 1, 2 coarser; how many coarser
layout(std430, binding = 11) readonly buffer Follow { uint follow[]; }; // the Load whose coarsening is taken: its own, or
                                                                         // the eye's for the sun's look (sprint 174)

layout(location = 0) uniform vec4 params[11];
// 0: pass, plants, commands (each winding's), hidden
// 1: the eye (scene, BS), how far small plants are drawn (nodes)
// 2: the sight's pixels over its scale, how far crowns are drawn (nodes), BS, the instances' room
// 3–8: the view's planes (normal, distance), out of it where above a ball's radius
// 9: whether the meshes wanted are asked this frame (Wanted written), the species, the crowns' budget (indices), the
//    finest detail drawn (0: as near as it's wanted; the sun's look for shadows, 2: no finer than 4 voxels a node,
//    sprint 160)
// 10: the centre crowns are taken out to their range from (scene, BS; the eye's look: the eye), the block slots
// Detail is picked by distance from the eye, so the sun's look casts each crown as the eye's draws it (sprint 174)

const float BS = 10.0;
const uint NONE = 0xFFFFFFFFu;

uint command(uint mesh, uint part, bool mirrored)
{
	return meshes[mesh].x + part + (mirrored ? uint(params[0].z) : 0u);
}

// A mesh's indices, all its buffers'
uint cost(uint mesh)
{
	uint n = 0u;
	for (uint b = 0u; b < meshes[mesh].y; b++)
		n += commands[5u * (meshes[mesh].x + b)];
	return n;
}

void choose(uint i)
{
	chosen[i] = 0u;
	for (uint h = 0u; h < uint(params[0].w); h++)
		if (hidden[h] == i)
			return;
	Plant p = plants[i];
	bool asking = params[9].x > 0.5;
	if (p.species >= uint(params[9].y)) {
		// (a free slot: NONE; or one the species table hasn't, which would be read as garbage: a crown of it not drawn)
		if (asking && p.species != NONE && (p.flags & 2u) != 0u)
			atomicAdd(wanted[5u * uint(params[9].y) + p.block], 1u);
		return;
	}
	mat4 world = blocks[p.block] * mat4(p.local[0], p.local[1], p.local[2], p.local[3]);
	Species s = species[p.species];
	vec3 foot = world[3].xyz;
	float away = length(foot - params[1].xyz) / BS;
	bool crown = (p.flags & 2u) != 0u;
	// (a crown by how far across: the far view gives up a column's whole, Draw::plant; a small plant by how far)
	// (each crown its block has that can't be drawn, counted, in view or not: the far view keeps the column's own
	// till none are, Draw::plant, sprint 181)
	uint missed = 5u * uint(params[9].y) + p.block;
	if (crown ? length((foot - params[10].xyz).xz) / BS > params[2].y : away > min(params[1].w, params[2].y)) {
		if (asking && crown)
			atomicAdd(wanted[missed], 1u);
		return;
	}
	int exponent = int(ceil(log2(params[2].x * max(away, 1e-3))));
	int coarser = crown ? int(follow[3]) : 0;
	int least = int(params[9].w);
	if (asking && crown && s.mesh[clamp(max(exponent + 4 + coarser, least), 0, 4)] == NONE)
		atomicAdd(wanted[missed], 1u);
	// what it wants, in view or not (turned to, it's there): its detail's nearest asked for (positive floats' bits
	// order as they do)
	if (params[9].x > 0.5)
		atomicMin(wanted[p.species * 5u + uint(clamp(exponent + 4 + coarser, 0, 4))], floatBitsToUint(away));
	vec3 middle = (world * vec4(s.ball.xyz, 1.0)).xyz;
	float radius = s.ball.w * length(world[0].xyz);
	for (int k = 0; k < 6; k++) {
		vec4 plane = params[3 + k];
		if (dot(plane.xyz, middle) + plane.w > radius)
			return;
	}
	if (crown)
		for (int k = 0; k < 3; k++) {
			uint m = s.mesh[clamp(exponent + 4 + k, 0, 4)];
			if (m != NONE)
				atomicAdd(load[k], cost(m));
		}
	uint mesh = s.mesh[clamp(max(exponent + 4 + coarser, least), 0, 4)];
	if (mesh == NONE)
		return;
	bool mirrored = (p.flags & 1u) != 0u;
	chosen[i] = (mesh + 1u) | (mirrored ? 0x80000000u : 0u);
	for (uint b = 0u; b < meshes[mesh].y; b++)
		atomicAdd(counts[command(mesh, b, mirrored)], 1u);
}

void lay()
{
	uint n = 2u * uint(params[0].z), room = uint(params[2].w), at = 0u;
	for (uint c = 0u; c < n; c++) {
		uint count = min(counts[c], room - min(at, room));
		commands[5u * c + 1u] = count;
		commands[5u * c + 4u] = at;
		counts[n + c] = 0u;
		at += count;
	}
	// one coarser when over, one finer when that would be well under (else it flickers between the two)
	uint was = load[3], budget = uint(params[9].z);
	if (was < 2u && load[was] > budget)
		load[3] = was + 1u;
	else if (was > 0u && load[was - 1u] < budget * 4u / 5u)
		load[3] = was - 1u;
}

void place(uint i)
{
	uint picked = chosen[i];
	if (picked == 0u)
		return;
	bool mirrored = (picked & 0x80000000u) != 0u;
	uint mesh = (picked & 0x7FFFFFFFu) - 1u;
	Plant p = plants[i];
	mat4 world = blocks[p.block] * mat4(p.local[0], p.local[1], p.local[2], p.local[3]);
	uint n = 2u * uint(params[0].z);
	for (uint b = 0u; b < meshes[mesh].y; b++) {
		uint c = command(mesh, b, mirrored);
		uint k = atomicAdd(counts[n + c], 1u);
		if (k >= commands[5u * c + 1u])
			continue; // (past the room)
		uint slot = commands[5u * c + 4u] + k;
		for (int col = 0; col < 4; col++)
			for (int row = 0; row < 4; row++)
				instances[17u * slot + uint(col * 4 + row)] = floatBitsToUint(world[col][row]);
		instances[17u * slot + 16u] = p.light;
	}
}

void main()
{
	uint pass = uint(params[0].x), i = gl_GlobalInvocationID.x;
	if (pass == 0u) {
		if (i < 4u * uint(params[0].z))
			counts[i] = 0u;
		if (params[9].x > 0.5 && i < 5u * uint(params[9].y))
			wanted[i] = NONE;
		if (params[9].x > 0.5 && i < uint(params[10].w))
			wanted[5u * uint(params[9].y) + i] = 0u;
		if (i < 3u)
			load[i] = 0u;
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
