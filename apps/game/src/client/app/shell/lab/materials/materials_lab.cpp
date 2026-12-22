// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/materials/materials_lab.h"
#include "src/client/app/shell/lab/common/intent.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/engine/platform/util/text/base64.h"
#include "library/universe/matter/look/errors.gen.h"
#include "library/platform/error/error.h"
#include <json/json.h>
#include <algorithm>
#include <cstdio>
#include <fstream>

namespace lab {

using intent::refusing;
using intent::text;

namespace {

Json::Value readJson(const std::string &path);
void writeJson(const std::string &path, const Json::Value &v);
std::string hex(uint32_t colour);
// The page's style over the tables' (its fields as looks.json names them), at the size asked
look::Style styleFrom(const Json::Value &intent, const look::Style &base);
// A material's definition, from the page: an object
const Json::Value &definition(const Json::Value &intent);
// Where the page wants it painted: { x, y, z, face }, or the origin's south face
look::Place placeOf(const Json::Value &intent);
// Tiles side by side: cols × rows of them, each size × size, as one image's RGBA bytes
std::string stitch(const std::vector<look::Tile> &tiles, int cols, int rows);

} // namespace

MaterialsLab::MaterialsLab(Opts opts) :
	m_opts(std::move(opts)),
	m_catalogue(std::make_unique<look::Catalogue>(look::Catalogue::load(m_opts.matter))),
	m_candidates(readJson(m_opts.file)),
	m_intents(m_opts.shell)
{
	verbs();
}

void MaterialsLab::verbs()
{
	m_intents.on("materials.state", [this](const Json::Value &) { return state(); });
	m_intents.on("materials.open", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string id = text(intent, "id");
			if (const look::Catalogue::Entry *e = m_catalogue->find(id))
				return m_catalogue->write(*e);
			for (const Json::Value &c : m_candidates["candidates"])
				if (c["id"].asString() == id)
					return c;
			throw std::invalid_argument("no material called \"" + id + "\"");
		});
	});
	// the tile of a material as the page has it: read (refused with where and why), and painted
	m_intents.on("materials.paint", [this](const Json::Value &intent) {
		const look::Material material = m_catalogue->read(definition(intent), "the material");
		const look::Style style = styleFrom(intent, m_catalogue->style());
		const look::Tile tile = look::paint(material, style, (uint32_t)intent.get("seed", 1).asUInt(), placeOf(intent));
		Json::Value out;
		out["size"] = tile.size;
		out["rgba"] = base64_encode(std::string_view((const char *)tile.rgba.data(), tile.rgba.size()));
		return out;
	});
	// a wall of blocks, each painted where it stands (so a vein runs on across them): one image
	m_intents.on("materials.wall", [this](const Json::Value &intent) {
		const look::Material material = m_catalogue->read(definition(intent), "the material");
		const look::Style style = styleFrom(intent, m_catalogue->style());
		const int cols = std::clamp(intent.get("cols", 8).asInt(), 1, 32), rows = std::clamp(intent.get("rows", 4).asInt(), 1, 32);
		std::vector<look::Tile> tiles;
		for (int r = 0; r < rows; r++)
			for (int c = 0; c < cols; c++)
				tiles.push_back(look::paint(material, style, (uint32_t)intent.get("seed", 1).asUInt(),
						{ .x = c, .y = rows - 1 - r, .z = 0, .face = look::Face::South }));
		Json::Value out;
		out["width"] = cols * style.size;
		out["height"] = rows * style.size;
		out["rgba"] = stitch(tiles, cols, rows);
		return out;
	});
	m_intents.on("materials.keep", [this](const Json::Value &intent) {
		const Json::Value &def = definition(intent);
		m_catalogue->read(def, "the material"); // a kept one reads
		Json::Value &all = m_candidates["candidates"];
		Json::Value kept = Json::arrayValue;
		for (const Json::Value &c : all)
			if (c["id"] != def["id"])
				kept.append(c);
		kept.append(def);
		all = kept;
		writeJson(m_opts.file, m_candidates);
		return state();
	});
	m_intents.on("materials.unkeep", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string id = text(intent, "id");
			Json::Value kept = Json::arrayValue;
			for (const Json::Value &c : m_candidates["candidates"])
				if (c["id"].asString() != id)
					kept.append(c);
			m_candidates["candidates"] = kept;
			writeJson(m_opts.file, m_candidates);
			return state();
		});
	});
	// an ore or gem into the game's tables: its rock and inclusions, beside the others or over its old self
	m_intents.on("materials.save", [this](const Json::Value &intent) {
		const Json::Value &def = definition(intent);
		const std::string id = def["id"].asString(), rock = def["rock"].asString();
		const look::Catalogue::Entry *base = m_catalogue->find(rock);
		if (id.empty() || !base || base->rock != base->id || id == rock)
			err::fail(look::errors::BadMaterial, { .detail = "only an ore or gem saves to materials.json: a new id, in a blend "
					"blends.json has (a new blend goes in blends.json by hand, with what it is)" });
		Json::Value entry;
		entry["id"] = id;
		entry["name"] = def["name"];
		entry["rock"] = rock;
		entry["inclusions"] = def["inclusions"];
		m_catalogue->read(entry, "the material"); // as the tables will read it
		const std::string path = m_opts.matter + "/materials.json";
		Json::Value table = readJson(path);
		Json::Value out = Json::arrayValue;
		bool replaced = false;
		for (const Json::Value &m : table["materials"]) {
			const bool same = m["id"].asString() == id;
			out.append(same ? entry : m);
			replaced |= same;
		}
		if (!replaced)
			out.append(entry);
		table["materials"] = out;
		writeJson(path, table);
		m_catalogue = std::make_unique<look::Catalogue>(look::Catalogue::load(m_opts.matter));
		return state();
	});
	m_intents.on("materials.style", [this](const Json::Value &intent) {
		const std::string path = m_opts.matter + "/looks.json";
		Json::Value looks = readJson(path);
		looks["style"] = look::write(styleFrom(intent, m_catalogue->style()));
		writeJson(path, looks);
		m_catalogue = std::make_unique<look::Catalogue>(look::Catalogue::load(m_opts.matter));
		return state();
	});
}

Json::Value MaterialsLab::state() const
{
	Json::Value out;
	out["entries"] = Json::arrayValue;
	for (const look::Catalogue::Entry &e : m_catalogue->entries()) {
		Json::Value v;
		v["id"] = e.id;
		v["name"] = e.name;
		v["rock"] = e.rock;
		out["entries"].append(v);
	}
	out["minerals"] = Json::arrayValue;
	for (const std::string &id : m_catalogue->minerals()) {
		const look::Mineral m = *m_catalogue->mineral(id);
		Json::Value v;
		v["id"] = id;
		v["colour"] = hex(m.colour);
		v["lustre"] = look::name(m.lustre);
		v["habit"] = look::name(m.habit);
		out["minerals"].append(v);
	}
	out["fabrics"] = Json::arrayValue;
	for (int f = 0; f <= (int)look::Fabric::Vesicular; f++)
		out["fabrics"].append(look::name((look::Fabric)f));
	out["habits"] = Json::arrayValue;
	for (int h = 0; h <= (int)look::Habit::Speck; h++)
		out["habits"].append(look::name((look::Habit)h));
	out["style"] = look::write(m_catalogue->style());
	out["candidates"] = m_candidates["candidates"];
	out["file"] = m_opts.file;
	return out;
}

namespace {

Json::Value readJson(const std::string &path)
{
	std::ifstream in(path);
	Json::Value v;
	std::string why;
	if (!in || !Json::parseFromStream(Json::CharReaderBuilder(), in, &v, &why))
		err::fail(look::errors::BadTable, { .detail = "couldn't read " + path + (why.empty() ? "" : ": " + why) });
	return v;
}

void writeJson(const std::string &path, const Json::Value &v)
{
	Json::StreamWriterBuilder b;
	b["indentation"] = "\t";
	b["emitUTF8"] = true;
	std::ofstream out(path, std::ios::trunc);
	out << Json::writeString(b, v) << "\n";
	if (!out.good())
		err::fail(look::errors::BadTable, { .detail = "couldn't write " + path });
}

std::string hex(uint32_t colour)
{
	char buf[8];
	std::snprintf(buf, sizeof buf, "#%06x", colour & 0xffffff);
	return buf;
}

look::Style styleFrom(const Json::Value &intent, const look::Style &base)
{
	look::Style s = intent["style"].isObject() ? look::styleOf(intent["style"]) : base;
	s.size = std::clamp(intent.get("size", 16).asInt(), 4, 128);
	s.samples = std::clamp(intent.get("samples", 2).asInt(), 1, 4);
	return s;
}

look::Place placeOf(const Json::Value &intent)
{
	static constexpr std::pair<const char *, look::Face> FACES[] = { { "top", look::Face::Top },
		{ "bottom", look::Face::Bottom }, { "north", look::Face::North }, { "south", look::Face::South },
		{ "east", look::Face::East }, { "west", look::Face::West } };
	const Json::Value &p = intent["place"];
	look::Place out;
	if (!p.isObject())
		return out;
	out.x = p.get("x", 0).asInt();
	out.y = p.get("y", 0).asInt();
	out.z = p.get("z", 0).asInt();
	const std::string face = p.get("face", "south").asString();
	for (const auto &[name, f] : FACES)
		if (face == name)
			out.face = f;
	return out;
}

std::string stitch(const std::vector<look::Tile> &tiles, int cols, int rows)
{
	const int n = tiles.front().size, w = cols * n;
	std::string out((size_t)w * rows * n * 4, '\0');
	for (int t = 0; t < (int)tiles.size(); t++)
		for (int y = 0; y < n; y++)
			std::copy_n(tiles[t].rgba.begin() + (size_t)y * n * 4, n * 4,
					out.begin() + ((size_t)((t / cols) * n + y) * w + (t % cols) * n) * 4);
	return base64_encode(out);
}

const Json::Value &definition(const Json::Value &intent)
{
	if (!intent["material"].isObject())
		err::fail(shell::errors::BadIntent, { .detail = "takes { material }" });
	return intent["material"];
}

} // namespace

} // namespace lab
