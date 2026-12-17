// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/scenes/kinds/flora.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "library/universe/worlds/gen/flora/floragen/derive/paint.h"
#include "src/client/app/shell/bridge/bridge.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>

namespace shell {

static int lineageCount() { return (int)flora::presets().size(); } // of a world: one of each preset, till worlds lay out their own
static const int GROUND = 12;   // blocks out from the plant's foot, each way
static double real(terragen::fix v) { return v / (double)terragen::ONE; }

static terragen::fix fixed(const Json::Value &site, const char *field, double lo, double hi)
{
	if (!site[field].isNumeric())
		err::fail(shell::errors::BadIntent, { .detail = std::string("flora: a site's '") + field + "' is a number" });
	const double v = site[field].asDouble();
	if (!(v >= lo && v <= hi))
		err::fail(shell::errors::BadIntent, { .detail = std::string("flora: a site's '") + field + "' is out of range" });
	return (terragen::fix)std::lround(v * terragen::ONE);
}

static u32 hashOf(const std::string &text)
{
	u32 h = 2166136261u; // FNV-1a
	for (const unsigned char c : text)
		h = (h ^ c) * 16777619u;
	return h;
}

static std::string hex(u32 rgb)
{
	char out[8];
	snprintf(out, sizeof(out), "#%06x", rgb & 0xffffff);
	return out;
}

Flora::Flora()
{
	regrow();
}

void Flora::set(const Json::Value &intent)
{
	const Json::Value &site = intent["site"];
	if (!intent["world"].isString() || !intent["lineage"].isInt() || !intent["plant"].isInt() || !site.isObject() || !site["bank"].isBool() || !site["depth"].isInt())
		err::fail(shell::errors::BadIntent, { .detail = "flora.set takes { world, lineage, plant, site }" });
	const int chosen = intent["lineage"].asInt();
	if (chosen < 0 || chosen >= lineageCount())
		err::fail(shell::errors::BadIntent, { .detail = "flora: no such lineage" });
	flora::Site s;
	s.heat = fixed(site, "heat", -1, 1);
	s.wet = fixed(site, "wet", -1, 1);
	s.season = fixed(site, "season", -1, 1);
	s.fertility = fixed(site, "fertility", 0, 1);
	s.sand = fixed(site, "sand", 0, 1);
	s.clay = fixed(site, "clay", 0, 1);
	s.stones = fixed(site, "stones", 0, 1);
	s.wind = fixed(site, "wind", 0, 1);
	s.slope = fixed(site, "slope", 0, 4);
	s.upset = fixed(site, "upset", 0, 1);
	s.light = fixed(site, "light", 0, 1);
	s.depth = site["depth"].asInt();
	if (s.depth < 0 || s.depth > 64)
		err::fail(shell::errors::BadIntent, { .detail = "flora: a site's 'depth' is out of range" });
	s.bank = site["bank"].asBool();
	const Json::Value &life = intent["life"];
	if (!life.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "flora.set takes a life: { age, season }" });
	m_life.age = fixed(life, "age", 0, 1);
	m_life.season = fixed(life, "season", 0, 1);
	// genes set by hand, over the lineage's: by id
	m_genes.clear();
	const Json::Value &genes = intent["genes"];
	if (!genes.isNull() && !genes.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "flora: genes are { id: value }" });
	for (int g = 0; g < (int)flora::Gene::Count; g++) {
		const flora::GeneInfo &info = flora::GENES[g];
		if (!genes.isMember(info.id))
			continue;
		const double lo = real(info.lo), hi = real(info.hi);
		m_genes[g] = fixed(genes, info.id, lo, hi);
	}
	const Json::Value &look = intent["look"];
	if (!look.isNull() && look != "mesh" && look != "game" && look != "voxels")
		err::fail(shell::errors::BadIntent, { .detail = "flora: a look is \"mesh\", \"game\" or \"voxels\"" });
	const Json::Value &grain = intent["leafGrain"];
	if (!grain.isNull() && (!grain.isInt() || (grain.asInt() != 0 && (grain.asInt() < 1 || grain.asInt() > 16 || (grain.asInt() & (grain.asInt() - 1))))))
		err::fail(shell::errors::BadIntent, { .detail = "flora: leafGrain is 0, 1, 2, 4, 8 or 16" });
	if (!intent["push"].isNull() && !intent["push"].isBool())
		err::fail(shell::errors::BadIntent, { .detail = "flora: push is true or false" });
	m_push = intent["push"].isBool() && intent["push"].asBool();
	m_look = look == "voxels" ? Look::Voxels : look == "game" ? Look::Game : Look::Mesh;
	m_leaf_grain = grain.isNull() ? 0 : grain.asInt();
	m_world = intent["world"].asString();
	m_chosen = chosen;
	m_seed = (u32)intent["plant"].asInt();
	m_site = s;
	regrow();
}

void Flora::regrow()
{
	m_lineages = flora::lineages(hashOf(m_world), lineageCount());
	flora::Lineage l = m_lineages.at(m_chosen);
	for (const auto &[g, v] : m_genes)
		l.genes[g] = v;
	m_traits = flora::traits(l, m_site, m_life);
	m_grown = flora::grown(m_traits, l.seed ^ (m_seed * 0x9e3779b9u));
	flora::mesh::Opts opts;
	opts.leaf_grain = m_leaf_grain;
	if (m_look == Look::Game) {
		opts.budget = 12000; // (views/game/plants/catalogue.cpp: CROWN_BUDGET)
		opts.leaves = flora::mesh::Leaves::Merged;
	}
	m_mesh = flora::mesh::build(m_grown.graph, opts);
	m_bend.reset(); // (before what it reads)
	m_bones = flora::bones::of(m_grown.graph);
	m_bend = std::make_unique<flora::bend::Bend>(m_bones);
	m_version++;
}

Json::Value Flora::state() const
{
	Json::Value out;
	Json::Value &list = out["lineages"] = Json::Value(Json::arrayValue);
	for (const flora::Lineage &l : m_lineages) {
		const flora::Preset &p = flora::presets().at(l.preset);
		Json::Value row;
		row["name"] = l.name;
		row["preset"] = p.label;
		row["group"] = p.group;
		row["leaf"] = hex(l.colours.leaf);
		row["bark"] = hex(l.colours.bark);
		row["lives"] = flora::traits(l, m_site, m_life).lives;
		list.append(row);
	}
	// the chosen lineage's genes: what it was born with (or set by hand), and what this site made of them
	const flora::Lineage &l = m_lineages.at(m_chosen);
	Json::Value &genes = out["genes"] = Json::Value(Json::arrayValue);
	for (int g = 0; g < (int)flora::Gene::Count; g++) {
		const flora::GeneInfo &info = flora::GENES[g];
		Json::Value row;
		row["id"] = info.id;
		row["label"] = info.label;
		row["group"] = info.group;
		row["lo"] = real(info.lo);
		row["hi"] = real(info.hi);
		row["whole"] = info.whole;
		const auto set = m_genes.find(g);
		row["value"] = real(set != m_genes.end() ? set->second : l.genes[g]);
		row["grown"] = real(m_traits.genes[g]);
		row["set"] = set != m_genes.end();
		genes.append(row);
	}
	const flora::Strategy s = flora::strategy(m_site);
	Json::Value &st = out["strategy"];
	st["warmth"] = real(s.warmth);
	st["water"] = real(s.water);
	st["light"] = real(s.light);
	st["food"] = real(s.food);
	st["rooting"] = real(s.rooting);
	st["vigour"] = real(s.vigour);
	st["disturbance"] = real(s.disturbance);
	st["strategy"] = flora::KIND_NAMES[(int)s.kind]; // (never a field named `kind`: the bridge's)
	st["limit"] = flora::LIMIT_NAMES[(int)s.limit];
	const flora::Traits &t = m_traits;
	Json::Value &tr = out["traits"];
	tr["lives"] = t.lives;
	tr["why"] = flora::LIMIT_NAMES[(int)t.why];
	tr["evergreen"] = t.evergreen;
	tr["leafing"] = real(t.leafing);
	tr["flowering"] = real(t.flowering);
	tr["leaf"] = hex(t.colours.leaf);
	const double share = 1.0 / (m_grown.voxels.grain * m_grown.voxels.grain * m_grown.voxels.grain);
	Json::Value &b = out["blocks"];
	for (int part = 0; part < (int)flora::Part::Count; part++)
		b[flora::PARTS[part].name] = m_grown.voxels.count[part] * share;
	out["grain"] = m_grown.voxels.grain;
	out["look"] = m_look == Look::Mesh ? "mesh" : m_look == Look::Game ? "game" : "voxels";
	Json::Value &mesh = out["mesh"];
	mesh["quads"] = (Json::UInt64)m_mesh.quads.size();
	mesh["beams"] = (Json::UInt64)m_mesh.beams;
	mesh["leaves"] = (Json::UInt64)m_grown.graph.leaves.size();
	mesh["templates"] = (Json::UInt64)m_mesh.templates;
	mesh["leafGrain"] = m_mesh.leaf_grain;
	mesh["voxelFaces"] = (Json::UInt64)(m_grown.voxels.voxels.size() * 6); // (what the voxels cost, before hiding the faces between them)
	return out;
}

Scene::Boxes Flora::boxes() const
{
	Scene::Boxes out;
	out.version = m_version;
	if (m_look != Look::Voxels)
		return out;
	for (int part = 0; part < (int)flora::Part::Count; part++)
		out.looks.push_back({ {}, false, colourOf((flora::Part)part) });
	const float side = 1.f / m_grown.voxels.grain;
	// each column's run of one part is one box (they come sorted by y)
	struct Run { int from, to; };
	std::map<std::array<int, 4>, std::vector<Run>> columns;
	for (const flora::Voxel &v : m_grown.voxels.voxels) {
		std::vector<Run> &runs = columns[{ (int)v.part, v.x, v.z, v.part == flora::Part::Branch ? v.size : 16 }];
		if (!runs.empty() && runs.back().to == v.y - 1)
			runs.back().to = v.y;
		else
			runs.push_back({ v.y, v.y });
	}
	for (const auto &[column, runs] : columns)
		for (const Run &r : runs) {
			const float thick = column[3] / 16.f * side, tall = (r.to - r.from + 1) * side;
			out.boxes.push_back({ v3f(column[1] * side, r.from * side + tall / 2, column[2] * side), v3f(thick, tall, thick), column[0] });
		}
	return out;
}

Quads::Mesh Flora::quads() const
{
	Quads::Mesh out;
	out.version = (m_version * 2 + (m_look != Look::Voxels)) << 32 | (m_bent & 0xffffffff);
	if (m_look == Look::Voxels)
		return out;
	out.quads.reserve(m_mesh.quads.size());
	const std::vector<flora::bend::Pose> *poses = m_bend ? &m_bend->poses() : nullptr;
	for (const flora::mesh::Quad &q : m_mesh.quads) {
		Quads::Quad o;
		const flora::bend::Pose *pose = poses && q.bone >= 0 && q.bone < (int)poses->size() ? &(*poses)[q.bone] : nullptr;
		for (int k = 0; k < 4; k++) {
			const flora::bones::F3 c = pose ? pose->point(q.corner[k]) : q.corner[k];
			o.corner[k] = v3f(c[0], c[1], c[2]);
		}
		const flora::bones::F3 n = pose ? pose->way(q.normal) : q.normal;
		o.normal = v3f(n[0], n[1], n[2]);
		const u32 base = colourOf(q.part).color & 0xffffff;
		for (int k = 0; k < 4; k++)
			o.colour[k] = video::SColor(0xff000000u | flora::mesh::paint::corner(q, k, base));
		out.quads.push_back(o);
	}
	return out;
}

bool Flora::bend(float dt)
{
	if (!m_bend || m_look == Look::Voxels || (!m_push && m_bend->resting()))
		return false;
	std::vector<flora::bend::Body> bodies;
	if (m_push) {
		// a player's body walked through its foot and back: across, a pause, back, a pause
		static const float ACROSS = 3, PAUSE = 1.5f, WIDE = 2.5f;
		m_pushed = std::fmod(m_pushed + dt, 2 * (ACROSS + PAUSE));
		const float leg = std::fmod(m_pushed, ACROSS + PAUSE), along = std::min(leg / ACROSS, 1.f);
		const float x = (m_pushed < ACROSS + PAUSE ? -1 : 1) * WIDE * (1 - 2 * along);
		bodies.push_back({ { x, 0.35f, 0.15f }, { x, 1.35f, 0.15f }, 0.35f });
	}
	m_bend->step(dt, bodies);
	m_bent++;
	return true;
}

// A part's colour: green stems take the leaf's, woody ones the bark's; half-woody (a palm's, a tree fern's) the bark's.
video::SColor Flora::colour(const flora::Traits &traits, flora::Part part)
{
	const flora::Colours &c = traits.colours;
	const bool barked = traits.gene(flora::Gene::Woody) >= flora::ratio(25, 100);
	const u32 rgb = part == flora::Part::Flesh && barked ? c.bark : flora::colourOf(part, c);
	return video::SColor(255, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
}

// A site's soil (0xRRGGBB, by its sand, clay and richness), and its ground's top: the soil greener the more grows on it.
Flora::Soil Flora::soil(const flora::Site &site)
{
	const flora::Strategy s = flora::strategy(site);
	const double sand = real(site.sand), clay = real(site.clay), rich = real(site.fertility);
	const double cover = std::clamp(real(s.vigour) * 1.6, 0.0, 1.0), water = real(s.water);
	const double soil[3] = { 92 + 110 * sand + 40 * clay - 40 * rich, 74 + 95 * sand - 30 * rich, 56 + 60 * sand - 25 * clay - 25 * rich };
	const double grass[3] = { 150 - 70 * water, 150 - 10 * water, 80 - 20 * water };
	Soil out{};
	for (int i = 0; i < 3; i++) {
		out.soil = out.soil << 8 | (u32)std::clamp(soil[i], 0.0, 255.0);
		out.top = out.top << 8 | (u32)std::clamp(soil[i] + (grass[i] - soil[i]) * cover, 0.0, 255.0);
	}
	return out;
}

// The site's ground, flat: its soil's colour, greener the more grows on it.
Scene::Ground Flora::ground() const
{
	const Soil soil = Flora::soil(m_site);
	Scene::Ground g;
	g.version = m_version;
	g.width = g.depth = 2 * GROUND + 1;
	g.corner = v3f(-GROUND - 0.5f, 0, -GROUND - 0.5f);
	g.cell = g.rise = 1;
	g.floor = -1;
	g.top.assign((size_t)g.width * g.depth, 0);
	for (int z = 0; z < g.depth; z++)
		for (int x = 0; x < g.width; x++) {
			u32 h = (u32)x * 0x27d4eb2du ^ (u32)z * 0x165667b1u;
			h = (h ^ (h >> 15)) * 0x2c1b3c6du;
			const double shade = 0.94 + ((h >> 8) & 255) / 255.0 * 0.12;
			u32 c = 0;
			for (int i = 2; i >= 0; i--)
				c = (c << 8) | (u32)std::clamp(((soil.top >> (8 * i)) & 255) * shade, 0.0, 255.0);
			g.colours.push_back(c);
		}
	return g;
}

float Flora::distance() const
{
	return std::max(2.f * m_grown.voxels.top, 3.f * m_grown.voxels.reach) / m_grown.voxels.grain + 2.5f;
}

} // namespace shell
