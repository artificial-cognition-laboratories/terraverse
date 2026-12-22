// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/floragen/floragen.h"
#include "src/client/app/shell/lab/floragen/ground.h"
#include "src/client/app/shell/lab/floragen/sizes.h"
#include "src/client/app/shell/lab/common/intent.h"
#include "src/client/app/shell/bridge/scene_rect.h"
#include <cstring>
#include <functional>
#include <stdexcept>

namespace lab {

using intent::number;
using intent::refusing;
using intent::text;
using intent::whole;

// The page's verbs (bridge/types.ts, floragen.*): each a move, answered with the lab's state
void Floragen::verbs()
{
	// a move of the bench's: the views follow it, and the page gets where it's got to
	const auto bench = [this](const char *verb, std::function<void(const Json::Value &)> move) {
		m_intents.on(verb, [this, move](const Json::Value &intent) {
			return refusing([&] {
				move(intent);
				moved();
				return state();
			});
		});
	};
	m_intents.on("floragen.state", [this](const Json::Value &) { return state(); });
	// (a new plant, or a favourite, on the bench: no species is open on it, so Save can't overwrite one with it)
	bench("floragen.start", [this](const Json::Value &i) {
		m_bench.start((int)whole(i, "preset"), whole(i, "seed"));
		m_editing.reset();
	});
	bench("floragen.gene", [this](const Json::Value &i) { m_bench.gene(text(i, "id"), number(i, "value")); });
	bench("floragen.site", [this](const Json::Value &i) { m_bench.place(floragen::specimen::site(i["site"])); });
	bench("floragen.ground", [this](const Json::Value &i) {
		m_bench.stand({ floragen::ground::shapeOf(text(i, "shape")), number(i, "steep") });
	});
	bench("floragen.life", [this](const Json::Value &i) {
		flora::Life life;
		life.age = (flora::fix)(std::clamp(number(i, "age"), 0.0, 1.0) * flora::ONE);
		life.season = (flora::fix)(std::clamp(number(i, "season"), 0.0, 1.0) * flora::ONE);
		m_bench.life(life);
	});
	bench("floragen.individual", [this](const Json::Value &i) { m_bench.individual(whole(i, "individual")); });
	bench("floragen.hold", [this](const Json::Value &i) {
		if (!i["held"].isBool())
			throw std::invalid_argument("floragen.hold takes { id, held }");
		m_bench.hold(text(i, "id"), i["held"].asBool() ? floragen::Bench::Hold::Held : floragen::Bench::Hold::Free);
	});
	bench("floragen.stride", [this](const Json::Value &i) { m_bench.stride(number(i, "share")); });
	bench("floragen.roll", [this](const Json::Value &i) {
		const std::string how = text(i, "how");
		if (how != "kind" && how != "anywhere")
			throw std::invalid_argument("a roll is \"kind\" or \"anywhere\"");
		m_bench.roll(how == "kind" ? floragen::Bench::Roll::Kind : floragen::Bench::Roll::Anywhere);
	});
	bench("floragen.take", [this](const Json::Value &i) { m_bench.take(whole(i, "index")); });
	bench("floragen.shuffle", [this](const Json::Value &) { m_bench.shuffle(); });
	bench("floragen.back", [this](const Json::Value &) {
		if (!m_bench.back())
			throw std::invalid_argument("nothing to go back to");
	});
	bench("floragen.spread", [this](const Json::Value &i) {
		if (!i["sites"].isArray())
			throw std::invalid_argument("floragen.spread takes { sites: [site] }");
		std::vector<flora::Site> sites;
		for (const Json::Value &s : i["sites"])
			sites.push_back(floragen::specimen::site(s));
		m_bench.spread(std::move(sites));
	});
	bench("floragen.open", [this](const Json::Value &i) {
		m_bench.adopt(floragen::specimen::read(m_shelf->specimen(text(i, "id"))));
		m_editing.reset();
	});
	bench("floragen.look", [this](const Json::Value &i) {
		const std::string look = text(i, "look");
		for (size_t k = 0; k < std::size(floragen::LOOKS); k++)
			if (look == floragen::LOOKS[k]) {
				m_look = (floragen::Look)k;
				return;
			}
		throw std::invalid_argument("a look is game, fine, block1, block2 or block4");
	});
	bench("floragen.size", [this](const Json::Value &i) {
		const std::string size = text(i, "size");
		for (int s = 0; s < floragen::SIZE_COUNT; s++)
			if (size == floragen::SIZES[s].id) {
				m_size = s;
				return;
			}
		throw std::invalid_argument("no size class \"" + size + "\"");
	});
	// where the page left room for each view (window pixels by then): null hides one
	m_intents.on("floragen.place", [this](const Json::Value &intent) {
		const auto at = [](const Json::Value &rect) { return rect.isObject() ? shell::sceneRect(rect) : core::recti(); };
		m_main.place(at(intent["main"]));
		for (size_t i = 0; i < m_near.size(); i++)
			m_near[i].place(at(intent["near"][(Json::ArrayIndex)i]));
		for (size_t i = 0; i < m_spread.size(); i++)
			m_spread[i].place(at(intent["spread"][(Json::ArrayIndex)i]));
		return Json::Value();
	});
	m_intents.on("floragen.favourites", [this](const Json::Value &) { return favourites(); });
	m_intents.on("floragen.favourite", [this](const Json::Value &intent) {
		return refusing([&] {
			const Json::Value specimen = floragen::specimen::json(m_bench.current());
			Json::Value about; // (what the page lists it by)
			about["size"] = floragen::SIZES[m_size].id;
			about["preset"] = specimen["lineage"]["kind"];
			about["name"] = specimen["lineage"]["name"];
			const std::string id = m_shelf->add(specimen, text(intent, "note"), about);
			m_thumb = Thumb{ Thumb::Of::Favourite, id, m_slots[0].hash }; // cut from the next frame that shows it
			Json::Value out;
			out["id"] = id;
			out["favourites"] = favourites();
			return out;
		});
	});
	m_intents.on("floragen.note", [this](const Json::Value &intent) {
		return refusing([&] {
			m_shelf->note(text(intent, "id"), text(intent, "note"));
			return favourites();
		});
	});
	m_intents.on("floragen.remove", [this](const Json::Value &intent) {
		return refusing([&] {
			m_shelf->remove(text(intent, "id"));
			return favourites();
		});
	});
	// a favourite as the file has it, as text: what copy puts on the clipboard
	m_intents.on("floragen.entry", [this](const Json::Value &intent) {
		return refusing([&] {
			Json::StreamWriterBuilder writer;
			writer["indentation"] = "\t";
			Json::Value out;
			out["text"] = Json::writeString(writer, m_shelf->entry(text(intent, "id")));
			return out;
		});
	});
}

Json::Value Floragen::favourites()
{
	Json::Value out = m_shelf->list();
	const std::map<std::string, std::string> added = m_game->added();
	for (Json::Value &f : out) {
		const auto it = added.find(f["id"].asString());
		f["about"]["game"] = it == added.end() ? Json::Value() : Json::Value(it->second);
	}
	return out;
}

} // namespace lab
