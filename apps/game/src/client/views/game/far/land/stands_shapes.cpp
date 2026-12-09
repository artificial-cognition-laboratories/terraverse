// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Stands' plants' shapes: grown, kept between sessions, merged for coarse cells, and a crown's footprint (stands.cpp
// stamps them into a tile; split at 400 lines).

#include "src/client/views/game/far/land/stands.h"
#include "src/server/world/generate/place/terra_flora.h"
#include "library/life/flora/derive/mesh.h"
#include "library/life/flora/derive/voxels.h"
#include "src/shared/base/exceptions.h"
#include "src/shared/platform/system/filesys.h"
#include "src/shared/platform/system/log.h"
#include "library/trace/trace.h"
#include "library/world/terragen/src/base/parallel.h"
#include <algorithm>
#include <cstring>
#include <fstream>

namespace far {

Stands::Footprint Stands::footprintOf(uint32_t id) const
{
	const Shape &shape = shapeOf(id, true);
	// its leaves' columns: each the lowest and highest of them
	std::map<std::pair<s32, s32>, std::pair<s32, s32>> columns;
	for (const Shape::Voxel &v : shape.voxels)
		if (!v.wood) {
			auto [it, fresh] = columns.try_emplace({ v.dx, v.dz }, v.dy, v.dy);
			it->second.first = std::min<s32>(it->second.first, v.dy);
			it->second.second = std::max<s32>(it->second.second, v.dy);
		}
	Footprint out{ (s32)columns.size(), 0, 0, shape.leaf };
	for (const auto &[at, span] : columns) {
		out.low += (float)span.first;
		out.high += (float)span.second;
	}
	if (out.area) {
		out.low /= (float)out.area;
		out.high /= (float)out.area;
	}
	return out;
}

Stands::Footprint Stands::footprintOf(int lineage, float height) const
{
	std::pair<Footprint, float> reference;
	bool known = false;
	{
		std::lock_guard<std::mutex> hold(m_lock);
		if (const auto found = m_references.find(lineage); found != m_references.end()) {
			reference = found->second;
			known = true;
		}
	}
	if (!known) {
		const flora::Site even;
		const flora::Traits t = flora::traits(o.forest.all()[lineage], even);
		reference = { footprintOf(flora::Forest::idOf(lineage, even, 0)), std::max(1.f, (float)t.gene(flora::Gene::Height) / terragen::ONE) };
		std::lock_guard<std::mutex> hold(m_lock);
		m_references.emplace(lineage, reference);
	}
	const float k = height / reference.second;
	return { (s32)std::lround(reference.first.area * k * k), reference.first.low * k, reference.first.high * k, reference.first.leaf };
}
size_t Stands::trees() const
{
	size_t n = 0;
	for (size_t l = 0; l < o.forest.all().size(); l++)
		n += isTree((int)l);
	return n;
}

void Stands::bake(const std::function<void()> &done) const
{
	std::vector<int> trees;
	for (size_t l = 0; l < o.forest.all().size(); l++)
		if (isTree((int)l))
			trees.push_back((int)l);
	terragen::parallelFor((int32_t)trees.size(), [&](int32_t k) {
		footprintOf(trees[(size_t)k], referenceHeight(trees[(size_t)k]));
		done();
	});
}

bool Stands::isTree(int lineage) const
{
	// (as the forest files it: by its own height gene)
	const flora::Forest::Layer layer = flora::Forest::layerOf(o.forest.all()[(size_t)lineage].genes[(int)flora::Gene::Height]);
	return layer == flora::Forest::Layer::Canopy || layer == flora::Forest::Layer::Understory;
}

float Stands::referenceHeight(int lineage) const
{
	return std::max(1.f, (float)flora::traits(o.forest.all()[lineage], flora::Site{}).gene(flora::Gene::Height) / terragen::ONE);
}

const Stands::Merged &Stands::mergedOf(int lineage, s32 s, s32 steps) const
{
	const auto key = std::make_tuple(lineage, s, steps);
	{
		std::lock_guard<std::mutex> hold(m_lock);
		if (const auto it = m_merged.find(key); it != m_merged.end())
			return it->second;
	}
	const Shape &shape = shapeOf(flora::Forest::idOf(lineage, flora::Site{}, 0), true);
	const float k = (float)steps / HEIGHT_STEPS;
	std::map<std::tuple<s16, s16, s16>, std::pair<float, float>> by; // (di, dy, dj) → wood, leaf
	const auto at = [&](s32 d) { return (s16)down(s / 2 + (int64_t)std::lround(d * k), s); };
	for (const Shape::Voxel &v : shape.voxels) {
		auto &[wood, leaf] = by[{ at(v.dx), at(v.dy), at(v.dz) }];
		if (v.wood)
			wood += k;
		else
			leaf += k * k * k;
	}
	Merged m;
	m.voxels.reserve(by.size());
	for (const auto &[a, n] : by) {
		const s32 wood = (s32)std::lround(n.first), leaf = (s32)std::lround(n.second);
		if (wood || leaf)
			m.voxels.push_back({ std::get<0>(a), std::get<1>(a), std::get<2>(a), wood, leaf });
	}
	std::lock_guard<std::mutex> hold(m_lock);
	return m_merged.emplace(key, std::move(m)).first->second; // (another made it meanwhile: theirs, the same)
}

// A plant's whole-block voxels, worked out once: its wood as the map holds it (the nodes the generator cuts it into,
// terra::woodNodes: not drawn from afar some other way, or the far view's trunks and the near world's part), its
// leaves (and what's green: drawn, never the map's) as the near view draws it at a block a voxel.
const Stands::Shape &Stands::shapeOf(uint32_t id, bool tree) const
{
	// one worker grows an id, any other asking meanwhile waits for it (workers starting on one stretch of land asked
	// for the same lineages' trees at once, and each grew them)
	std::promise<void> growing;
	std::shared_future<void> grown;
	{
		std::lock_guard<std::mutex> hold(m_lock);
		if (const auto found = m_shapes.find(id); found != m_shapes.end())
			return found->second;
		if (const auto other = m_growing.find(id); other != m_growing.end())
			grown = other->second;
		else
			m_growing.emplace(id, growing.get_future().share());
	}
	if (grown.valid()) {
		grown.get(); // (its grower's failure, if it failed)
		std::lock_guard<std::mutex> hold(m_lock);
		return m_shapes.at(id);
	}
	try {
		// kept from another session, else made (and kept): growing a tree and cutting its wood is most of a tile's work
		std::optional<Shape> shape = kept(id, tree);
		if (shape) {
			trace::count("Far tile: shapes read [#]", 1, trace::Fold::Sum);
		} else {
			TF_ZONE("Far tile: shape grown");
			shape = made(id, tree);
			keep(id, tree, *shape);
			trace::count("Far tile: shapes grown [#]", 1, trace::Fold::Sum);
		}
		std::lock_guard<std::mutex> hold(m_lock);
		const Shape &out = m_shapes.emplace(id, std::move(*shape)).first->second;
		m_growing.erase(id);
		growing.set_value();
		return out;
	} catch (...) {
		{
			std::lock_guard<std::mutex> hold(m_lock);
			m_growing.erase(id);
		}
		growing.set_exception(std::current_exception());
		throw;
	}
}

Stands::Shape Stands::made(uint32_t id, bool tree) const
{
	Shape shape;
	const flora::Colours colours = o.forest.traitsOf(id).colours;
	shape.bark = colours.bark;
	shape.leaf = colours.leaf;
	const std::shared_ptr<const flora::Graph> graph = o.forest.graph(id);
	flora::Grown wood;
	wood.graph = *graph;
	for (const flora::Beam &b : flora::beams(*graph))
		if (flora::solid(b, graph->grain))
			wood.wood.push_back(b);
	if (tree)
		for (const v3s16 &n : terra::woodNodes(wood, 0, false))
			shape.voxels.push_back({ n.X, n.Y, n.Z, true });
	// (a small plant's all drawn: the map keeps only its sprig, never its wood)
	for (const flora::mesh::Voxel &v : flora::mesh::voxels(*graph, 1, tree ? flora::mesh::Wood::Thin : flora::mesh::Wood::All))
		if (!tree || (v.part != flora::Part::Wood && v.part != flora::Part::Branch))
			shape.voxels.push_back({ (s16)v.at[0], (s16)v.at[1], (s16)v.at[2], false });
	return shape;
}

namespace {

const char SHAPE_MAGIC[4] = { 'F', 'S', 'H', '2' }; // 2: its colours exact (1: a palette's)

std::string shapePath(const std::string &dir, uint32_t id, bool tree)
{
	char name[32];
	std::snprintf(name, sizeof(name), "%08x%s.shape", id, tree ? "t" : "s");
	return dir + DIR_DELIM + name;
}

} // namespace

// A plant's shape as kept: none if it isn't, or is another layout's (made again, and written over).
std::optional<Stands::Shape> Stands::kept(uint32_t id, bool tree) const
{
	if (o.shapes.empty())
		return std::nullopt;
	std::ifstream in(shapePath(o.shapes, id, tree), std::ios::binary);
	char magic[4];
	if (!in || !in.read(magic, 4) || std::memcmp(magic, SHAPE_MAGIC, 4) != 0)
		return std::nullopt;
	Shape shape;
	u32 count = 0;
	in.read((char *)&shape.bark, 4).read((char *)&shape.leaf, 4).read((char *)&count, 4);
	shape.voxels.resize(count);
	for (Shape::Voxel &v : shape.voxels) {
		u8 wood = 0;
		in.read((char *)&v.dx, 2).read((char *)&v.dy, 2).read((char *)&v.dz, 2).read((char *)&wood, 1);
		v.wood = wood != 0;
	}
	if (!in)
		return std::nullopt; // (cut short: made again)
	return shape;
}

// Written whole under another name, then moved over (safeWriteToFile): a reader never sees half of one. One that can't
// be kept is said in the log and grown again another time: a cache never ends the session.
void Stands::keep(uint32_t id, bool tree, const Shape &shape) const
{
	if (o.shapes.empty())
		return;
	std::string out(SHAPE_MAGIC, 4);
	out.append((const char *)&shape.bark, 4).append((const char *)&shape.leaf, 4);
	const u32 count = (u32)shape.voxels.size();
	out.append((const char *)&count, 4);
	for (const Shape::Voxel &v : shape.voxels) {
		out.append((const char *)&v.dx, 2).append((const char *)&v.dy, 2).append((const char *)&v.dz, 2);
		out.push_back((char)v.wood);
	}
	const std::string to = shapePath(o.shapes, id, tree);
	if (!fs::CreateAllDirs(o.shapes) || !fs::safeWriteToFile(to, out))
		errorstream << "far plants: can't keep a plant's shape at " << to << std::endl;
}

} // namespace far
