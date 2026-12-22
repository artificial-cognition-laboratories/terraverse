// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/faunagen/faunagen.h"
#include "src/client/app/shell/lab/common/intent.h"
#include "src/client/app/shell/bridge/scene_rect.h"
#include <functional>
#include <stdexcept>

namespace lab {

using intent::number;
using intent::refusing;
using intent::text;
using intent::whole;

// The page's verbs (bridge/faunagen.ts, faunagen.*): each a move, answered with the lab's state
void Faunagen::verbs()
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
	m_intents.on("faunagen.state", [this](const Json::Value &) { return state(); });
	// one of its sounds heard (the sounds row): nothing on the bench changes
	m_intents.on("faunagen.sound", [this](const Json::Value &i) {
		return refusing([&] {
			m_sounds.play(text(i, "event"), text(i, "set"), text(i, "file"));
			return state();
		});
	});
	// (a new creature, or a favourite, on the bench: no game creature is open on it, so Save can't overwrite one with it)
	bench("faunagen.start", [this](const Json::Value &i) {
		m_bench.start(text(i, "preset"));
		m_editing.reset();
	});
	bench("faunagen.gene", [this](const Json::Value &i) { m_bench.gene(text(i, "id"), number(i, "value")); });
	bench("faunagen.coat", [this](const Json::Value &i) {
		try {
			m_bench.coat(text(i, "part"), faunagen::specimen::rgb(text(i, "colour")));
		} catch (const std::runtime_error &e) {
			throw std::invalid_argument(e.what());
		}
	});
	bench("faunagen.individual", [this](const Json::Value &i) { m_bench.individual(whole(i, "individual")); });
	bench("faunagen.hold", [this](const Json::Value &i) {
		if (!i["held"].isBool())
			throw std::invalid_argument("faunagen.hold takes { id, held }");
		m_bench.hold(text(i, "id"), i["held"].asBool() ? faunagen::Bench::Hold::Held : faunagen::Bench::Hold::Free);
	});
	bench("faunagen.stride", [this](const Json::Value &i) { m_bench.stride(number(i, "share")); });
	bench("faunagen.roll", [this](const Json::Value &i) {
		const std::string how = text(i, "how");
		if (how != "kind" && how != "anywhere")
			throw std::invalid_argument("a roll is \"kind\" or \"anywhere\"");
		m_bench.roll(how == "kind" ? faunagen::Bench::Roll::Kind : faunagen::Bench::Roll::Anywhere);
	});
	bench("faunagen.take", [this](const Json::Value &i) { m_bench.take(whole(i, "index")); });
	bench("faunagen.shuffle", [this](const Json::Value &) { m_bench.shuffle(); });
	bench("faunagen.back", [this](const Json::Value &) {
		if (!m_bench.back())
			throw std::invalid_argument("nothing to go back to");
	});
	bench("faunagen.open", [this](const Json::Value &i) {
		m_bench.adopt(faunagen::specimen::read(m_shelf->specimen(text(i, "id"))));
		m_editing.reset();
	});
	// how it's walked: not a move of the bench's, so nothing to take back
	m_intents.on("faunagen.walk", [this](const Json::Value &i) {
		return refusing([&] {
			const double speed = number(i, "speed"), turn = number(i, "turn");
			if (!(speed >= 0 && speed <= 30))
				throw std::invalid_argument("a walk's speed is 0 to 30 m/s");
			if (!(turn >= -3 && turn <= 3))
				throw std::invalid_argument("a walk turns at most 3 radians a second");
			const std::string ground = text(i, "ground");
			for (size_t g = 0; g < faunagen::GROUNDS.size(); g++)
				if (ground == faunagen::GROUNDS[g].id) {
					m_walk = { (float)speed, (float)turn, (faunagen::Ground)g };
					return state();
				}
			throw std::invalid_argument("no ground \"" + ground + "\"");
		});
	});
	// a bird standing takes off; one flying comes down under its circle (a click on the ground brings it down there)
	m_intents.on("faunagen.fly", [this](const Json::Value &) {
		return refusing([&] {
			m_main.fly();
			return state();
		});
	});
	// how they're drawn: cubes at a grain, or bones
	m_intents.on("faunagen.look", [this](const Json::Value &i) {
		return refusing([&] {
			const std::string look = text(i, "look");
			for (size_t l = 0; l < faunagen::LOOKS.size(); l++)
				if (look == faunagen::LOOKS[l].id) {
					m_look = (faunagen::Look)l;
					return state();
				}
			throw std::invalid_argument("no look \"" + look + "\"");
		});
	});
	// where the page left room for each view (window pixels by then): null hides one
	m_intents.on("faunagen.place", [this](const Json::Value &intent) {
		const auto at = [](const Json::Value &rect) { return rect.isObject() ? shell::sceneRect(rect) : core::recti(); };
		m_main.place(at(intent["main"]));
		for (size_t i = 0; i < m_near.size(); i++)
			m_near[i].place(at(intent["near"][(Json::ArrayIndex)i]));
		return Json::Value();
	});
	m_intents.on("faunagen.strike", [this](const Json::Value &) {
		m_main.strike();
		for (faunagen::View &view : m_near)
			view.strike();
		return Json::Value();
	});
	m_intents.on("faunagen.favourites", [this](const Json::Value &) { return favourites(); });
	m_intents.on("faunagen.favourite", [this](const Json::Value &intent) {
		return refusing([&] {
			const faunagen::Specimen &s = m_bench.current();
			Json::Value about;
			about["preset"] = s.preset;
			about["plan"] = fauna::row(s.creature.plan).id;
			const std::string id = m_shelf->add(faunagen::specimen::json(s), text(intent, "note"), about);
			m_thumb = Thumb{ Thumb::Of::Favourite, id }; // cut from the next frame drawn
			Json::Value out;
			out["id"] = id;
			out["favourites"] = favourites();
			return out;
		});
	});
	m_intents.on("faunagen.note", [this](const Json::Value &intent) {
		return refusing([&] {
			m_shelf->note(text(intent, "id"), text(intent, "note"));
			return favourites();
		});
	});
	m_intents.on("faunagen.remove", [this](const Json::Value &intent) {
		return refusing([&] {
			m_shelf->remove(text(intent, "id"));
			return favourites();
		});
	});
	// a favourite as the file has it, as text: what copy puts on the clipboard
	m_intents.on("faunagen.entry", [this](const Json::Value &intent) {
		return refusing([&] {
			Json::StreamWriterBuilder writer;
			writer["indentation"] = "\t";
			Json::Value out;
			out["text"] = Json::writeString(writer, m_shelf->entry(text(intent, "id")));
			return out;
		});
	});
}

} // namespace lab
