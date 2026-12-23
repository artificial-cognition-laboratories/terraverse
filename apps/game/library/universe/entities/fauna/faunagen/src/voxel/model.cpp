// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/voxel/model.h"
#include "library/universe/entities/fauna/faunagen/src/voxel/cover.h"
#include "library/universe/entities/fauna/faunagen/src/gait/walker.h"
#include "library/universe/entities/fauna/faunagen/src/voxel/field.h"
#include "library/universe/entities/fauna/faunagen/src/voxel/paint.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace fauna {

namespace {
constexpr float HIDDEN = 0.87f; // a cube is wholly inside when its middle is this many cubes in (half its diagonal)
constexpr int STILL_FRAMES = 30;    // a walker's frames standing still before it's settled (its tail and ears)
constexpr float SKIN_LEAST = 1.5f; // cubes: the least a joint's corners go with both bones round it
constexpr float SKIN_MOST = 0.9f;  // the most of a corner its other bones may have (its own keeps the rest)
constexpr float LEAST_CUBES = 12;  // along a creature, at least, or its cubes are halved
constexpr int FINER = 3;           // halvings at most: a finch at an eighth of the world's grain
constexpr float MOST_CUBES = 64;   // along a creature, at most, or its cubes are doubled (sprint 195: a giant's)
constexpr int COARSER = 4;         // doublings at most: a giant at the world's whole blocks
// A corner's light by how much of the body crowds it: none, one side, two (or a side and the corner), all three.
constexpr float CORNER_LIGHT[4] = { 1.0f, 0.82f, 0.68f, 0.56f };

// The six ways out of a cube: its face's normal (in its grid), and its corners from the cube's low corner.
struct Side
{
	int axis, way;
	std::array<std::array<int, 3>, 4> corners;
};
// clang-format off
const std::array<Side, 6> SIDES = {{
	{ 0,  1, {{ { 1, 0, 0 }, { 1, 1, 0 }, { 1, 1, 1 }, { 1, 0, 1 } }} },
	{ 0, -1, {{ { 0, 0, 0 }, { 0, 0, 1 }, { 0, 1, 1 }, { 0, 1, 0 } }} },
	{ 1,  1, {{ { 0, 1, 0 }, { 0, 1, 1 }, { 1, 1, 1 }, { 1, 1, 0 } }} },
	{ 1, -1, {{ { 0, 0, 0 }, { 1, 0, 0 }, { 1, 0, 1 }, { 0, 0, 1 } }} },
	{ 2,  1, {{ { 0, 0, 1 }, { 1, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 } }} },
	{ 2, -1, {{ { 0, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 }, { 1, 0, 0 } }} },
}};
// clang-format on

using Cell = std::array<int, 3>;
int64_t key(const Cell &c)
{
	const auto part = [](int v) { return int64_t(v + (1 << 20)) & 0x1fffff; };
	return part(c[0]) | part(c[1]) << 21 | part(c[2]) << 42;
}

// A bone's cubes: laid along it (or the body's grid, a torso's), cube (i, j, k)'s low corner at
// origin + (x·i + y·j + z·k)·grain, each with its colour.
struct Lay
{
	v3f origin, x, y, z;
	float grain;
	v3f at(float i, float j, float k) const { return origin + (x * i + y * j + z * k) * grain; }
	v3f axis(int a) const { return a == 0 ? x : a == 1 ? y : z; }
};
struct Cubes
{
	Lay lay;
	std::unordered_map<int64_t, uint32_t> colour;
	std::vector<Cell> cells;
	bool has(const Cell &c) const { return colour.count(key(c)) > 0; }
};

Lay layOf(const Rig &rig, int bone, const shape::Frame &f, float grain);
Cubes cut(const Rig &rig, const Coat &coat, const Field &field, int bone, const std::vector<shape::Frame> &frames,
		const std::vector<shape::Round> &rounds, float grain);
void eyes(Cubes &skull, const shape::Frame &f, const shape::Round &round);

// Where two bones meet, standing: the child's start, its way, and how far round it a corner goes part way with both;
// and whether the parent's corners go with the child too (a spine, a neck), or only the child's with the parent (a
// limb: a body that went with a swinging leg would web it to its belly).
struct Joint
{
	int parent, child;
	v3f at, way;
	float reach;
	bool both;
};
// Whether a joint's parent bends with its child, by the child's part.
// clang-format off
constexpr bool BOTH_WAYS[] = {
	true,  // Torso: the spine, one skin
	true,  // Neck
	true,  // Skull
	true,  // Snout
	false, // Ear
	false, // Upper: a leg from its body
	true,  // Lower
	true,  // Meta
	true,  // Paw
	true,  // Tail
	false, // Wing: lying on the body, not of it
	true,  // Shank
	true,  // Fan
	false, // Horn: out of the head, not of it
};
// clang-format on
static_assert(sizeof(BOTH_WAYS) == PARTS, "a way for every part");
std::vector<Joint> jointsOf(const Rig &rig, const std::vector<shape::Frame> &frames, const std::vector<shape::Round> &rounds, float grain);
// A corner at `p` (standing) of a cube of `bone`'s: the bones it goes with, and how much.
Model::Corner skinned(v3f p, int bone, const std::vector<Joint> &joints, const std::vector<shape::Frame> &frames);
} // namespace

Model::Model(Opts opts) : m_grain(grainFor(opts.rig, opts.grain))
{
	const Rig &rig = opts.rig;
	const float grain = m_grain;
	const Pose pose = standing(rig);
	std::vector<shape::Frame> frames;
	std::vector<shape::Round> rounds;
	for (size_t b = 0; b < rig.bones.size(); b++) {
		frames.push_back(shape::frame(pose[b]));
		rounds.push_back(shape::round(rig.bones[b], grain));
	}
	const Field field({ .rig = rig, .frames = frames, .rounds = rounds, .reach = cover::reach(rig, grain) });
	const std::vector<Joint> joints = jointsOf(rig, frames, rounds, grain);

	for (int b = 0; b < int(rig.bones.size()); b++) {
		Cubes cubes = cut(rig, opts.coat, field, b, frames, rounds, grain);
		if (b == rig.skull)
			eyes(cubes, frames[size_t(b)], rounds[size_t(b)]);
		m_cubes += cubes.cells.size();
		// whether the body fills a cube of this bone's grid, standing (what shades a corner): asked again and again
		std::unordered_map<int64_t, bool> solid;
		const auto filled = [&](const Cell &c) {
			const auto [it, fresh] = solid.try_emplace(key(c), false);
			if (fresh)
				it->second = field.inside(cubes.lay.at(c[0] + 0.5f, c[1] + 0.5f, c[2] + 0.5f));
			return it->second;
		};
		const shape::Frame &f = frames[size_t(b)];
		for (const Cell &c : cubes.cells) {
			const uint32_t colour = cubes.colour.at(key(c));
			for (const Side &s : SIDES) {
				Cell out = c;
				out[size_t(s.axis)] += s.way;
				if (cubes.has(out))
					continue;
				Face face{ b, {}, f.turnIn(cubes.lay.axis(s.axis) * float(s.way)), {} };
				std::array<float, 4> light;
				for (int i = 0; i < 4; i++) {
					const std::array<int, 3> &k = s.corners[size_t(i)];
					face.corners[size_t(i)] = skinned(cubes.lay.at(float(c[0] + k[0]), float(c[1] + k[1]), float(c[2] + k[2])), b, joints, frames);
					// the corner's two neighbours beside it, and the one across it, in the layer the face looks into
					Cell one = out, two = out;
					const int a = (s.axis + 1) % 3, b2 = (s.axis + 2) % 3;
					one[size_t(a)] += k[size_t(a)] ? 1 : -1;
					two[size_t(b2)] += k[size_t(b2)] ? 1 : -1;
					Cell across = one;
					across[size_t(b2)] = two[size_t(b2)];
					const bool o = filled(one), t = filled(two);
					light[size_t(i)] = CORNER_LIGHT[o && t ? 3 : int(o) + int(t) + int(filled(across))];
					face.colour[size_t(i)] = paint::shaded(colour, light[size_t(i)]);
				}
				// split along the diagonal its light agrees along (a quad's two triangles meet on 0–2), so a dark
				// corner shades its corner, not a streak across it
				if (light[0] + light[2] < light[1] + light[3]) {
					std::rotate(face.corners.begin(), face.corners.begin() + 1, face.corners.end());
					std::rotate(face.colour.begin(), face.colour.begin() + 1, face.colour.end());
				}
				m_faces.push_back(face);
			}
		}
	}
}

std::vector<Quad> Model::quads(const Pose &pose) const
{
	std::vector<shape::Frame> frames;
	frames.reserve(pose.size());
	for (const Placed &p : pose)
		frames.push_back(shape::frame(p));
	std::vector<Quad> out;
	out.reserve(m_faces.size());
	for (const Face &f : m_faces) {
		Quad q;
		for (int i = 0; i < 4; i++) {
			const Corner &c = f.corners[size_t(i)];
			v3f at(0, 0, 0);
			for (int k = 0; k < 3 && c.weight[size_t(k)] > 0; k++)
				at += frames[size_t(c.bone[size_t(k)])].world(c.at[size_t(k)]) * c.weight[size_t(k)];
			q.corners[size_t(i)] = at;
		}
		q.colour = f.colour;
		q.normal = frames[size_t(f.bone)].turnOut(f.normal);
		out.push_back(q);
	}
	return out;
}

float grainFor(const Rig &rig, float grain)
{
	const float size = std::max((rig.chest - rig.rump).getLength(), rig.height);
	for (int i = 0; i < FINER && size < LEAST_CUBES * grain; i++)
		grain /= 2;
	for (int i = 0; i < COARSER && size > MOST_CUBES * grain; i++)
		grain *= 2;
	return grain;
}

Pose standing(const Rig &rig)
{
	Walker walker({ /* rig */ rig });
	const Walker::Ground flat = [](float, float) { return 0.0f; };
	Pose pose;
	for (int i = 0; i < STILL_FRAMES; i++)
		pose = walker.step({ /* dt */ 1.0f / 60, /* at */ v3f(0, 0, 0), /* heading */ 0, /* velocity */ v3f(0, 0, 0), /* ground */ flat });
	return pose;
}

namespace {
// A torso's cubes on the body's own grid (the three of them one block, seamless); any other bone's along it, its
// line through the middle of a row of cubes
Lay layOf(const Rig &rig, int bone, const shape::Frame &f, float grain)
{
	if (rig.bones[size_t(bone)].part == Part::Torso)
		return Lay{ v3f(0, 0, 0), v3f(1, 0, 0), v3f(0, 1, 0), v3f(0, 0, 1), grain };
	return Lay{ f.from - (f.side + f.tall) * (grain / 2), f.side, f.tall, f.dir, grain };
}

Cubes cut(const Rig &rig, const Coat &coat, const Field &field, int bone, const std::vector<shape::Frame> &frames,
		const std::vector<shape::Round> &rounds, float grain)
{
	const shape::Frame &f = frames[size_t(bone)];
	Cubes cubes{ layOf(rig, bone, f, grain), {}, {} };
	// the bone's box, in its grid
	const aabb3f &box = field.box(bone);
	int lo[3] = { std::numeric_limits<int>::max(), std::numeric_limits<int>::max(), std::numeric_limits<int>::max() };
	int hi[3] = { std::numeric_limits<int>::min(), std::numeric_limits<int>::min(), std::numeric_limits<int>::min() };
	for (int corner = 0; corner < 8; corner++) {
		const v3f p((corner & 1) ? box.MaxEdge.X : box.MinEdge.X, (corner & 2) ? box.MaxEdge.Y : box.MinEdge.Y, (corner & 4) ? box.MaxEdge.Z : box.MinEdge.Z);
		const v3f d = p - cubes.lay.origin;
		const float in[3] = { d.dotProduct(cubes.lay.x) / grain, d.dotProduct(cubes.lay.y) / grain, d.dotProduct(cubes.lay.z) / grain };
		for (int a = 0; a < 3; a++) {
			lo[a] = std::min(lo[a], int(std::floor(in[a])));
			hi[a] = std::max(hi[a], int(std::ceil(in[a])));
		}
	}
	for (int k = lo[2]; k <= hi[2]; k++)
		for (int j = lo[1]; j <= hi[1]; j++)
			for (int i = lo[0]; i <= hi[0]; i++) {
				const v3f at = cubes.lay.at(i + 0.5f, j + 0.5f, k + 0.5f);
				const Field::Here here = field.at(at, bone);
				// the body's where it's this bone's; and its own round's (what it shares at its joints) deep
				// enough inside to be hidden standing, there to fill a joint as it bends
				const bool own = here.owner == bone && here.inside;
				const bool shared = here.own <= 0 && here.depth >= HIDDEN * grain;
				// its fur: just outside the body, where this bone's the nearest
				const bool fur = !here.inside && here.owner == bone && cover::tuft(rig, rig.bones[size_t(bone)].part, -here.depth, i, j, k, grain);
				if (!own && !shared && !fur)
					continue;
				const paint::Cube cube{ i, j, k, at, bone };
				uint32_t colour = paint::colour(rig, coat, f, rounds[size_t(bone)], cube, grain);
				// snow and ice on what's open to the sky
				if (rig.frost > 0) {
					int open = 0;
					while (open < 3 && field.at(at + v3f(0, grain * float(open + 1), 0), -1).inside)
						open++;
					if (const auto snow = cover::frost(rig, open < 3 ? open : 99, at, grain))
						colour = paint::shaded(*snow, paint::fleck(i, j, k));
				}
				cubes.colour[key({ i, j, k })] = colour;
				cubes.cells.push_back({ i, j, k });
			}
	return cubes;
}

std::vector<Joint> jointsOf(const Rig &rig, const std::vector<shape::Frame> &frames, const std::vector<shape::Round> &rounds, float grain)
{
	std::vector<Joint> joints;
	for (int b = 0; b < int(rig.bones.size()); b++) {
		const int parent = rig.bones[size_t(b)].parent;
		if (parent < 0)
			continue;
		const Girth &g = rounds[size_t(b)].from;
		joints.push_back(Joint{ parent, b, frames[size_t(b)].from, frames[size_t(b)].dir, std::max(SKIN_LEAST * grain, std::min(g.half_wide, g.half_tall)),
				BOTH_WAYS[size_t(rig.bones[size_t(b)].part)] });
	}
	return joints;
}

// Across a joint's plane a corner goes half with each bone, easing to its own bone's alone a reach off it, along
// the child's way; and only so far out round the joint (a torso's corner far down its flank from a shoulder stays
// the torso's). The same of a corner either bone's cubes share: one skin.
Model::Corner skinned(v3f p, int bone, const std::vector<Joint> &joints, const std::vector<shape::Frame> &frames)
{
	struct Pull
	{
		int bone;
		float weight;
	};
	std::vector<Pull> pulls;
	for (const Joint &j : joints) {
		if ((j.parent != bone || !j.both) && j.child != bone)
			continue;
		const v3f off = p - j.at;
		const float along = off.dotProduct(j.way);
		const float round = (off - j.way * along).getLength();
		const float near = std::clamp(2 - round / (1.25f * j.reach), 0.0f, 1.0f);
		const float child = std::clamp(0.5f + 0.5f * along / j.reach, 0.0f, 1.0f); // its share with the child
		const float other = (j.child == bone ? 1 - child : child) * near;
		if (other > 0)
			pulls.push_back({ j.child == bone ? j.parent : j.child, other });
	}
	std::sort(pulls.begin(), pulls.end(), [](const Pull &a, const Pull &b) { return a.weight > b.weight; });
	pulls.resize(std::min<size_t>(pulls.size(), 2));
	float others = 0;
	for (const Pull &pull : pulls)
		others += pull.weight;
	const float scale = others > SKIN_MOST ? SKIN_MOST / others : 1;
	Model::Corner c{ { bone, 0, 0 }, { 1 - others * scale, 0, 0 }, { frames[size_t(bone)].local(p), v3f(0, 0, 0), v3f(0, 0, 0) } };
	for (size_t k = 0; k < pulls.size(); k++) {
		c.bone[k + 1] = pulls[k].bone;
		c.weight[k + 1] = pulls[k].weight * scale;
		c.at[k + 1] = frames[size_t(pulls[k].bone)].local(p);
	}
	return c;
}

// An eye on each side of the skull: the cube on its outside nearest where an eye sits (two thirds along, high on
// its side)
void eyes(Cubes &skull, const shape::Frame &f, const shape::Round &round)
{
	for (const int side : { -1, 1 }) {
		const float t = 0.65f;
		const float wide = round.from.half_wide + (round.to.half_wide - round.from.half_wide) * t;
		const float tall = round.from.half_tall + (round.to.half_tall - round.from.half_tall) * t;
		const v3f want = f.world(v3f(float(side) * wide, 0.3f * tall, t * f.length));
		float best = std::numeric_limits<float>::max();
		const Cell *at = nullptr;
		for (const Cell &c : skull.cells) {
			if (skull.has({ c[0] + side, c[1], c[2] }))
				continue;
			const float d = (skull.lay.at(c[0] + 0.5f, c[1] + 0.5f, c[2] + 0.5f) - want).getLengthSQ();
			if (d < best) {
				best = d;
				at = &c;
			}
		}
		if (at)
			skull.colour[key(*at)] = paint::EYE;
	}
}
} // namespace

} // namespace fauna
