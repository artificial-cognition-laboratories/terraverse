// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Plants on a contact sheet (sprint 178: finding the game's base set): lineages grown at a site and meshed as the
// floragen lab's "As in game" look meshes them (the world's voxels), each drawn in a cell of a PNG by a small software
// renderer, lit by a sun, numbered. Beside it a .json of the lineages drawn, by number, to step from or keep.
//
//   sheet draw <preset> <seed> <count> <site> <out>         lineages of a preset, as the lab's roll by kind draws them
//   sheet step <in.json> <index> <count> <stride> <seed> <site> <out> [held genes, comma separated]
//                                                           neighbours of one: each gene a step of up to `stride` of
//                                                           its range, colours a little; the first is it unchanged
//   sheet show <in.json> <site> <out>                       a list as it is ({ lineages: [...] }, or species.json's
//                                                           { species: { name: lineage } })
//   sheet sites                                             the sites it knows
//
// <out> is a path without extension: <out>.png and <out>.json. A cell's plant is fitted to it (its height said in the
// .json); `fit=sheet` in the environment draws them all at one scale.

#include "library/universe/worlds/gen/flora/floragen/src/flora.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/mesh.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/voxels.h"
#include "library/universe/worlds/gen/flora/floragen/src/graph/part.h"
#include "src/engine/build/define/species/species.h"
#include <json/json.h>
#include <zlib.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using flora::fix;
using terragen::ratio;

const int CELL = 300;       // a cell's side, pixels
const int COLUMNS = 6;
const uint32_t SKY = 0xa9bfd3, GROUND = 0x7d8a5c, INK = 0x1c2430;

struct Place
{
	const char *id;
	flora::Site site;
};
flora::Site siteOf(double heat, double wet, double fertility = 0.5, double season = 0, double sand = 0.4, int depth = 4,
		double light = 1, bool bank = false, double wind = 0)
{
	const auto f = [](double v) { return (fix)std::lround(v * terragen::ONE); };
	flora::Site s;
	s.heat = f(heat);
	s.wet = f(wet);
	s.fertility = f(fertility);
	s.season = f(season);
	s.sand = f(sand);
	s.depth = depth;
	s.light = f(light);
	s.bank = bank;
	s.wind = f(wind);
	return s;
}
// as the wiki's and the lab's places (interface/src/wiki/flora.ts), and a few more
const std::vector<Place> &places()
{
	static const std::vector<Place> all{
		{ "temperate", siteOf(0.05, 0.25, 0.6) },
		{ "taiga", siteOf(-0.35, 0.2, 0.35) },
		{ "tundra", siteOf(-0.6, 0.1, 0.25, 0, 0.4, 2) },
		{ "jungle", siteOf(0.7, 0.75, 0.6, 0, 0.3, 6) },
		{ "savanna", siteOf(0.6, -0.15, 0.4, 0.7, 0.5) },
		{ "mediterranean", siteOf(0.3, -0.2, 0.4, -0.6, 0.5, 2) },
		{ "oasis", siteOf(0.7, -0.8, 0.5, 0, 0.6, 4, 1, true) },
		{ "desert", siteOf(0.7, -0.7, 0.3, 0, 0.7, 3) },
		{ "floor", siteOf(0.5, 0.7, 0.6, 0, 0.3, 5, 0.15) },
		{ "subtropic", siteOf(0.4, 0.45, 0.6) },
		{ "headland", siteOf(0.1, 0.3, 0.4, 0, 0.6, 3, 1, false, 0.9) },
	};
	return all;
}
const flora::Site &placeOf(const std::string &id)
{
	for (const Place &p : places())
		if (id == p.id)
			return p.site;
	throw std::invalid_argument("no site \"" + id + "\" (sheet sites lists them)");
}

int presetOf(const std::string &id)
{
	for (size_t p = 0; p < flora::presets().size(); p++)
		if (id == flora::presets()[p].id)
			return (int)p;
	throw std::invalid_argument("no preset \"" + id + "\"");
}

// ---- drawing

struct Image
{
	int w, h;
	std::vector<uint8_t> rgb;
	std::vector<float> depth;
	Image(int w, int h) : w(w), h(h), rgb((size_t)w * h * 3), depth((size_t)w * h, 1e30f) {}
	void put(int x, int y, uint32_t c)
	{
		if (x < 0 || y < 0 || x >= w || y >= h)
			return;
		uint8_t *p = &rgb[((size_t)y * w + x) * 3];
		p[0] = c >> 16;
		p[1] = (c >> 8) & 255;
		p[2] = c & 255;
	}
	void fill(int x0, int y0, int x1, int y1, uint32_t c)
	{
		for (int y = y0; y < y1; y++)
			for (int x = x0; x < x1; x++)
				put(x, y, c);
	}
};

uint32_t scaled(uint32_t c, float k)
{
	const auto ch = [&](int s) { return (uint32_t)std::clamp((int)std::lround(((c >> s) & 255) * k), 0, 255) << s; };
	return ch(16) | ch(8) | ch(0);
}

// a digit's 3×5 cells, row by row (bit 2 the left)
const uint8_t DIGITS[10][5] = { { 7, 5, 5, 5, 7 }, { 2, 6, 2, 2, 7 }, { 7, 1, 7, 4, 7 }, { 7, 1, 7, 1, 7 }, { 5, 5, 7, 1, 1 },
	{ 7, 4, 7, 1, 7 }, { 7, 4, 7, 5, 7 }, { 7, 1, 1, 1, 1 }, { 7, 5, 7, 5, 7 }, { 7, 5, 7, 1, 7 } };
void number(Image &img, int x, int y, int n, int px)
{
	const std::string s = std::to_string(n);
	img.fill(x - px, y - px, x + (int)s.size() * 4 * px + px, y + 6 * px, 0xffffff);
	for (size_t i = 0; i < s.size(); i++)
		for (int r = 0; r < 5; r++)
			for (int c = 0; c < 3; c++)
				if (DIGITS[s[i] - '0'][r] & (4 >> c))
					img.fill(x + ((int)i * 4 + c) * px, y + r * px, x + ((int)i * 4 + c + 1) * px, y + (r + 1) * px, INK);
}

// The view: turned about y, then tipped toward the eye; x right, y up, z away
struct View
{
	float ca = std::cos(0.6f), sa = std::sin(0.6f), ce = std::cos(0.32f), se = std::sin(0.32f);
	std::array<float, 3> at(const std::array<float, 3> &p) const
	{
		const float x = ca * p[0] - sa * p[2], z0 = sa * p[0] + ca * p[2];
		return { x, p[1] * ce - z0 * se, p[1] * se + z0 * ce };
	}
};

struct Drawn
{
	flora::mesh::Mesh mesh;
	flora::Colours colours;
	bool lives = false, cover = false;
	std::string why;
	float tall = 0, wide = 0;
	size_t fruits = 0;
};

Drawn grownOf(const flora::Lineage &l, const flora::Site &site, const flora::Life &life)
{
	Drawn d;
	const flora::Traits t = flora::traits(l, site, life);
	d.lives = t.lives;
	d.cover = t.cover.on;
	d.why = flora::LIMIT_NAMES[(int)t.why];
	d.colours = t.colours;
	if (!t.lives || t.cover.on)
		return d;
	const flora::Grown g = flora::grown(t, l.seed ^ 0x9e3779b9u, flora::Parts::Wood);
	d.fruits = g.graph.fruits.size();
	flora::mesh::Opts opts;
	opts.leaves = flora::mesh::Leaves::Voxels;
	if (const char *g = std::getenv("gaps")) opts.gaps = std::stof(g); // (the near view's leaf gaps, to see them)
	opts.leaf_grain = t.gene(flora::Gene::Height) >= terragen::toFix(6) ? 8 : 16;
	if (const char *g = std::getenv("grain")) opts.leaf_grain = std::stoi(g); // (a coarser level's, to see it)
	d.mesh = flora::mesh::build(g.graph, opts);
	while (d.mesh.quads.size() * 4 > 400'000 && opts.leaf_grain > 1) {
		opts.leaf_grain /= 2;
		d.mesh = flora::mesh::build(g.graph, opts);
	}
	float lo[3] = { 1e9f, 1e9f, 1e9f }, hi[3] = { -1e9f, -1e9f, -1e9f };
	for (const flora::mesh::Quad &q : d.mesh.quads)
		for (const auto &c : q.corner)
			for (int k = 0; k < 3; k++) {
				lo[k] = std::min(lo[k], c[k]);
				hi[k] = std::max(hi[k], c[k]);
			}
	d.tall = d.mesh.quads.empty() ? 0 : hi[1];
	d.wide = d.mesh.quads.empty() ? 0 : std::max(hi[0] - lo[0], hi[2] - lo[2]);
	return d;
}

void triangle(Image &img, const std::array<float, 3> a, const std::array<float, 3> b, const std::array<float, 3> c, uint32_t colour,
		int x0, int y0)
{
	const int lx = std::max(x0, (int)std::floor(std::min({ a[0], b[0], c[0] })));
	const int hx = std::min(x0 + CELL - 1, (int)std::ceil(std::max({ a[0], b[0], c[0] })));
	const int ly = std::max(y0, (int)std::floor(std::min({ a[1], b[1], c[1] })));
	const int hy = std::min(y0 + CELL - 1, (int)std::ceil(std::max({ a[1], b[1], c[1] })));
	const float area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
	if (std::fabs(area) < 1e-6f)
		return;
	for (int y = ly; y <= hy; y++)
		for (int x = lx; x <= hx; x++) {
			const float px = x + 0.5f, py = y + 0.5f;
			const float w0 = ((b[0] - px) * (c[1] - py) - (b[1] - py) * (c[0] - px)) / area;
			const float w1 = ((c[0] - px) * (a[1] - py) - (c[1] - py) * (a[0] - px)) / area;
			const float w2 = 1 - w0 - w1;
			if (w0 < 0 || w1 < 0 || w2 < 0)
				continue;
			const float z = w0 * a[2] + w1 * b[2] + w2 * c[2];
			float &d = img.depth[(size_t)y * img.w + x];
			if (z >= d)
				continue;
			d = z;
			img.put(x, y, colour);
		}
}

// One plant in the cell at (x0, y0), `scale` pixels a block (fitted to it if 0)
void draw(Image &img, const Drawn &d, int x0, int y0, float scale)
{
	img.fill(x0, y0, x0 + CELL, y0 + CELL * 4 / 5, SKY);
	img.fill(x0, y0 + CELL * 4 / 5, x0 + CELL, y0 + CELL, GROUND);
	if (d.mesh.quads.empty())
		return;
	const View v;
	if (scale <= 0)
		scale = std::min(CELL * 0.72f / std::max(d.tall, 0.1f), CELL * 0.85f / std::max(d.wide * 1.1f, 0.1f));
	const float ox = x0 + CELL / 2.f, oy = y0 + CELL * 4 / 5.f + 4;
	const std::array<float, 3> sun{ -0.45f, 0.8f, -0.4f };
	for (const flora::mesh::Quad &q : d.mesh.quads) {
		std::array<std::array<float, 3>, 4> s;
		for (int k = 0; k < 4; k++) {
			const std::array<float, 3> p = v.at(q.corner[k]);
			s[k] = { ox + p[0] * scale, oy - p[1] * scale, p[2] };
		}
		const float lit = std::max(0.f, q.normal[0] * sun[0] + q.normal[1] * sun[1] + q.normal[2] * sun[2]);
		const float sky = (q.shade[0] + q.shade[1] + q.shade[2] + q.shade[3]) / 4;
		const float fleck = q.fleck == 0 ? 0.88f : q.fleck == 2 ? 1.1f : 1;
		const uint32_t c = scaled(flora::colourOf(q.part, d.colours), (0.42f + 0.28f * sky + 0.5f * lit) * fleck);
		triangle(img, s[0], s[1], s[2], c, x0, y0);
		triangle(img, s[0], s[2], s[3], c, x0, y0);
	}
}

void writePng(const std::string &path, const Image &img)
{
	std::vector<uint8_t> raw;
	raw.reserve((size_t)img.h * (img.w * 3 + 1));
	for (int y = 0; y < img.h; y++) {
		raw.push_back(0);
		raw.insert(raw.end(), img.rgb.begin() + (size_t)y * img.w * 3, img.rgb.begin() + (size_t)(y + 1) * img.w * 3);
	}
	uLongf size = compressBound(raw.size());
	std::vector<uint8_t> z(size);
	if (compress2(z.data(), &size, raw.data(), raw.size(), 6) != Z_OK)
		throw std::runtime_error("couldn't compress " + path);
	z.resize(size);
	std::ofstream out(path, std::ios::binary);
	const auto be = [&](std::vector<uint8_t> &o, uint32_t v) { for (int s = 24; s >= 0; s -= 8) o.push_back((v >> s) & 255); };
	const auto chunk = [&](const char *type, const std::vector<uint8_t> &data) {
		std::vector<uint8_t> o;
		be(o, (uint32_t)data.size());
		std::vector<uint8_t> body(type, type + 4);
		body.insert(body.end(), data.begin(), data.end());
		o.insert(o.end(), body.begin(), body.end());
		be(o, (uint32_t)crc32(0, body.data(), (uInt)body.size()));
		out.write((const char *)o.data(), (std::streamsize)o.size());
	};
	out.write("\x89PNG\r\n\x1a\n", 8);
	std::vector<uint8_t> ihdr;
	be(ihdr, img.w);
	be(ihdr, img.h);
	ihdr.insert(ihdr.end(), { 8, 2, 0, 0, 0 });
	chunk("IHDR", ihdr);
	chunk("IDAT", z);
	chunk("IEND", {});
	if (!out)
		throw std::runtime_error("couldn't write " + path);
}

// ---- lineages

flora::Lineage stepped(const flora::Lineage &from, double stride, std::mt19937 &rng, const std::vector<std::string> &held)
{
	flora::Lineage l = from;
	std::uniform_real_distribution<double> u(-1, 1);
	for (int g = 0; g < (int)flora::Gene::Count; g++) {
		const flora::GeneInfo &info = flora::GENES[g];
		if (std::find(held.begin(), held.end(), info.id) != held.end())
			continue;
		const double lo = info.lo / (double)terragen::ONE, hi = info.hi / (double)terragen::ONE;
		double v = l.genes[g] / (double)terragen::ONE + u(rng) * stride * (hi - lo);
		v = std::clamp(v, lo, hi);
		if (info.whole)
			v = std::round(v);
		l.genes[g] = (fix)std::lround(v * terragen::ONE);
	}
	if (std::find(held.begin(), held.end(), "colours") == held.end()) {
		const auto drift = [&](uint32_t c) {
			const float k = 1 + (float)(u(rng) * stride * 0.4);
			const int dr = (int)(u(rng) * stride * 30), dg = (int)(u(rng) * stride * 30);
			const auto ch = [&](int s, int d) { return (uint32_t)std::clamp((int)(((c >> s) & 255) * k) + d, 0, 255) << s; };
			return ch(16, dr) | ch(8, dg) | ch(0, 0);
		};
		l.colours.leaf = drift(l.colours.leaf);
		l.colours.bark = drift(l.colours.bark);
		l.colours.fruit = drift(l.colours.fruit);
		l.colours.bloom = drift(l.colours.bloom);
	}
	l.seed = (uint32_t)rng();
	return l;
}

std::vector<flora::Lineage> read(const std::string &path)
{
	std::ifstream in(path);
	Json::Value json;
	Json::CharReaderBuilder reader;
	std::string errors;
	if (!in || !Json::parseFromStream(reader, in, &json, &errors))
		throw std::invalid_argument(path + " doesn't read: " + errors);
	std::vector<flora::Lineage> out;
	if (json["lineages"].isArray())
		for (const Json::Value &l : json["lineages"])
			out.push_back(species::lineage(l));
	else if (json["species"].isObject())
		for (const std::string &name : json["species"].getMemberNames())
			out.push_back(species::lineage(json["species"][name]));
	else
		throw std::invalid_argument(path + " has neither lineages nor species");
	return out;
}

void sheet(const std::vector<flora::Lineage> &lineages, const flora::Site &site, const std::string &out)
{
	flora::Life life;
	if (const char *season = std::getenv("season"))
		life.season = (fix)std::lround(std::atof(season) * terragen::ONE);
	if (const char *age = std::getenv("age"))
		life.age = (fix)std::lround(std::atof(age) * terragen::ONE);
	std::vector<Drawn> drawn;
	float tallest = 0, widest = 0;
	for (const flora::Lineage &l : lineages) {
		drawn.push_back(grownOf(l, site, life));
		tallest = std::max(tallest, drawn.back().tall);
		widest = std::max(widest, drawn.back().wide);
	}
	const char *fit = std::getenv("fit");
	const float one = fit && std::string(fit) == "sheet" ? std::min(CELL * 0.72f / std::max(tallest, 0.1f), CELL * 0.85f / std::max(widest * 1.1f, 0.1f)) : 0;
	const int columns = std::min<int>(COLUMNS, std::max<int>(1, (int)lineages.size()));
	const int rows = ((int)lineages.size() + columns - 1) / columns;
	Image img(columns * CELL + (columns - 1) * 2, rows * CELL + (rows - 1) * 2);
	img.fill(0, 0, img.w, img.h, INK);
	Json::Value listed;
	listed["lineages"] = Json::Value(Json::arrayValue);
	for (size_t i = 0; i < drawn.size(); i++) {
		const int x0 = (int)(i % columns) * (CELL + 2), y0 = (int)(i / columns) * (CELL + 2);
		draw(img, drawn[i], x0, y0, one);
		number(img, x0 + 6, y0 + 6, (int)i, 3);
		if (!drawn[i].lives)
			img.fill(x0 + CELL - 20, y0 + 6, x0 + CELL - 6, y0 + 20, 0xc03030);
		Json::Value l = species::json(lineages[i]);
		l["_sheet"]["tall"] = std::round(drawn[i].tall * 10) / 10;
		l["_sheet"]["wide"] = std::round(drawn[i].wide * 10) / 10;
		l["_sheet"]["lives"] = drawn[i].lives;
		l["_sheet"]["why"] = drawn[i].why;
		l["_sheet"]["fruits"] = (Json::UInt64)drawn[i].fruits;
		listed["lineages"].append(l);
		std::printf("%2zu %-12s %-14s %5.1f tall %5.1f wide%s%s\n", i, lineages[i].name.c_str(), flora::presets()[lineages[i].preset].id,
				drawn[i].tall, drawn[i].wide, drawn[i].lives ? "" : ("  dies: " + drawn[i].why).c_str(),
				drawn[i].fruits ? ("  " + std::to_string(drawn[i].fruits) + " fruit").c_str() : "");
	}
	writePng(out + ".png", img);
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "\t";
	std::ofstream(out + ".json") << Json::writeString(writer, listed) << "\n";
}

} // namespace

int main(int argc, char **argv)
{
	try {
		const std::vector<std::string> a(argv + 1, argv + argc);
		if (a.size() == 1 && a[0] == "sites") {
			for (const Place &p : places())
				std::printf("%s\n", p.id);
			return 0;
		}
		if (a.size() == 6 && a[0] == "draw") {
			const int preset = presetOf(a[1]);
			const uint32_t seed = (uint32_t)std::stoul(a[2]);
			std::vector<flora::Lineage> ls;
			for (int i = 0; i < std::stoi(a[3]); i++)
				ls.push_back(flora::sampled(preset, seed * 1000 + i));
			sheet(ls, placeOf(a[4]), a[5]);
			return 0;
		}
		if ((a.size() == 8 || a.size() == 9) && a[0] == "step") {
			const std::vector<flora::Lineage> from = read(a[1]);
			const flora::Lineage &one = from.at(std::stoul(a[2]));
			std::vector<std::string> held;
			if (a.size() == 9) {
				std::stringstream s(a[8]);
				for (std::string g; std::getline(s, g, ',');)
					held.push_back(g);
			}
			std::mt19937 rng((uint32_t)std::stoul(a[5]));
			std::vector<flora::Lineage> ls{ one };
			for (int i = 1; i < std::stoi(a[3]); i++)
				ls.push_back(stepped(one, std::stod(a[4]), rng, held));
			sheet(ls, placeOf(a[6]), a[7]);
			return 0;
		}
		if (a.size() == 4 && a[0] == "show") {
			sheet(read(a[1]), placeOf(a[2]), a[3]);
			return 0;
		}
		std::cerr << "usage: see the top of library/universe/worlds/gen/flora/floragen/tools/sheet.cpp" << std::endl;
		return 2;
	} catch (const std::exception &e) {
		std::cerr << "sheet: " << e.what() << std::endl;
		return 1;
	}
}
