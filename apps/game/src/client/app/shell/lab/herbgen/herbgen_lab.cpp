// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/herbgen/herbgen_lab.h"
#include "src/client/app/shell/lab/common/intent.h"
#include "src/client/app/shell/bridge/scene_rect.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/engine/platform/util/text/base64.h"
#include "library/universe/worlds/gen/flora/herbgen/errors.gen.h"
#include "library/platform/error/error.h"
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace lab {

using intent::refusing;

namespace {

Json::Value readJson(const std::string &path);
void writeFile(const std::string &path, const std::string &bytes);
// A sprite as the page shows it: its size and its RGBA in base64
Json::Value picture(const ::herbgen::Image &i);
// The herb the page sends: { herb }
::herbgen::Herb herbOf(const Json::Value &intent);
constexpr std::pair<const char *, herbgen::Meadow::Layout> LAYOUTS[] = { { "single", herbgen::Meadow::Layout::Single },
	{ "field", herbgen::Meadow::Layout::Field }, { "rows", herbgen::Meadow::Layout::Rows } };

} // namespace

HerbgenLab::HerbgenLab(Opts opts) :
	m_opts(std::move(opts)),
	m_table(readJson(m_opts.file)),
	m_herbs(::herbgen::read(m_table)),
	m_intents(m_opts.shell)
{
	verbs();
}

void HerbgenLab::draw(const Frame &frame)
{
	m_meadow.draw(frame.driver);
}

bool HerbgenLab::mouse(const SEvent &event)
{
	return m_meadow.handle(event);
}

void HerbgenLab::verbs()
{
	m_intents.on("herbgen.state", [this](const Json::Value &) { return state(); });
	m_intents.on("herbgen.open", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string id = intent::text(intent, "id");
			for (const ::herbgen::Herb &h : m_herbs)
				if (h.id == id)
					return ::herbgen::writeAll(h);
			throw std::invalid_argument("no herb called \"" + id + "\"");
		});
	});
	// each stage's sprite and its two pictures, as the painter draws them
	m_intents.on("herbgen.paint", [](const Json::Value &intent) {
		const ::herbgen::Herb h = herbOf(intent);
		Json::Value out;
		out["stages"] = Json::arrayValue;
		for (const ::herbgen::Stage &s : ::herbgen::stages(h)) {
			Json::Value v = picture(::herbgen::paint(h, s));
			v["phase"] = ::herbgen::phaseName(s.phase);
			v["quarters"] = s.height;
			out["stages"].append(v);
		}
		out["produce"] = picture(::herbgen::icon(h, ::herbgen::Icon::Produce));
		out["seed"] = picture(::herbgen::icon(h, ::herbgen::Icon::Seed));
		return out;
	});
	// what the meadow shows: { herb, layout, stage }
	m_intents.on("herbgen.show", [this](const Json::Value &intent) {
		return refusing([&] {
			herbgen::Meadow::Show s;
			s.herb = herbOf(intent);
			s.stages = ::herbgen::stages(s.herb);
			for (const ::herbgen::Stage &st : s.stages)
				s.sprites.push_back(::herbgen::paint(s.herb, st));
			const std::string layout = intent.get("layout", "single").asString();
			const auto l = std::find_if(std::begin(LAYOUTS), std::end(LAYOUTS), [&](const auto &p) { return layout == p.first; });
			if (l == std::end(LAYOUTS))
				throw std::invalid_argument("layout is single, field or rows");
			s.layout = l->second;
			s.stage = std::clamp(intent.get("stage", -1).asInt(), -1, (int)s.stages.size() - 1);
			if (s.stage < 0)
				s.stage = (int)s.stages.size() - 1;
			m_meadow.show(std::move(s));
			return Json::Value();
		});
	});
	m_intents.on("herbgen.place", [this](const Json::Value &intent) {
		m_meadow.place(intent["rect"].isObject() ? shell::sceneRect(intent["rect"]) : core::recti());
		return Json::Value();
	});
	m_intents.on("herbgen.save", [this](const Json::Value &intent) {
		save(herbOf(intent));
		return state();
	});
}

// Over its old self, or after the rest (a spot names its plant by its place, so none moves); then the table baked
void HerbgenLab::save(const ::herbgen::Herb &h)
{
	std::vector<::herbgen::Herb> herbs = m_herbs;
	const auto at = std::find_if(herbs.begin(), herbs.end(), [&](const ::herbgen::Herb &o) { return o.id == h.id; });
	if (at != herbs.end())
		*at = h;
	else
		herbs.push_back(h);
	const ::herbgen::Baked baked = ::herbgen::bake(herbs, readJson(m_opts.crops)); // (throws first, nothing written)
	Json::Value table = m_table;
	table["herbs"] = Json::arrayValue;
	for (const ::herbgen::Herb &each : herbs)
		table["herbs"].append(::herbgen::write(each));
	Json::StreamWriterBuilder b;
	b["indentation"] = "\t";
	b["emitUTF8"] = true;
	writeFile(m_opts.file, Json::writeString(b, table) + "\n");
	namespace fs = std::filesystem;
	fs::create_directories(m_opts.textures);
	for (const auto &f : fs::directory_iterator(m_opts.textures))
		if (f.path().filename().string().rfind("herb_", 0) == 0)
			fs::remove(f.path());
	for (const auto &[file, image] : baked.images)
		writeFile((fs::path(m_opts.textures) / file).string(), ::herbgen::png(image));
	writeFile(m_opts.crops, Json::writeString(b, baked.crops) + "\n");
	m_table = table;
	m_herbs = herbs;
}

Json::Value HerbgenLab::state() const
{
	Json::Value out;
	out["genes"] = Json::arrayValue;
	constexpr const char *KINDS[] = { "number", "whole", "colour", "choice" };
	for (const ::herbgen::Gene &g : ::herbgen::genes()) {
		Json::Value v;
		v["id"] = g.id;
		v["label"] = g.label;
		v["kind"] = KINDS[(size_t)g.kind];
		v["lo"] = g.lo;
		v["hi"] = g.hi;
		v["choices"] = Json::arrayValue;
		for (const char *c : g.choices)
			v["choices"].append(c);
		out["genes"].append(v);
	}
	out["herbs"] = Json::arrayValue;
	for (const ::herbgen::Herb &h : m_herbs) {
		Json::Value v = ::herbgen::write(h);
		Json::Value brief;
		brief["id"] = h.id;
		brief["name"] = h.name;
		brief["habit"] = v["habit"];
		out["herbs"].append(brief);
	}
	out["file"] = m_opts.file;
	out["pixels"] = ::herbgen::PIXELS;
	return out;
}

namespace {

Json::Value readJson(const std::string &path)
{
	std::ifstream in(path);
	Json::Value v;
	std::string why;
	if (!in || !Json::parseFromStream(Json::CharReaderBuilder(), in, &v, &why))
		err::fail(::herbgen::errors::BadTable, { .detail = "couldn't read " + path + (why.empty() ? "" : ": " + why) });
	return v;
}

void writeFile(const std::string &path, const std::string &bytes)
{
	std::ofstream out(path, std::ios::binary | std::ios::trunc);
	out << bytes;
	if (!out.good())
		err::fail(::herbgen::errors::BadTable, { .detail = "couldn't write " + path });
}

Json::Value picture(const ::herbgen::Image &i)
{
	Json::Value v;
	v["width"] = i.width;
	v["height"] = i.height;
	v["rgba"] = base64_encode(std::string_view((const char *)i.rgba.data(), i.rgba.size()));
	return v;
}

::herbgen::Herb herbOf(const Json::Value &intent)
{
	if (!intent["herb"].isObject())
		err::fail(shell::errors::BadIntent, { .detail = "takes { herb }" });
	return ::herbgen::readHerb(intent["herb"]);
}

} // namespace

} // namespace lab
