// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/floragen/floragen.h"
#include "src/client/app/shell/lab/common/intent.h"
#include "src/engine/build/define/species/species.h"
#include "src/engine/platform/system/filesys.h"
#include <stdexcept>

namespace lab {

using intent::refusing;
using intent::text;

/*
	The game's species edited from the lab (sprint 178; bridge/floragen.ts, floragen.species.*): the whole list of
	what @terraverse/flora grows. A species opened is put on the bench (its lineage, at the site the bench is at), and
	Save keeps the bench as it; New keeps it as another, or as a sibling of the open one (one family, sprint 178); a favourite is added as one. Each kept is thumbnailed from the
	next frame that shows it. Each answers with the list, the bench and the favourites (answered()).
*/
void Floragen::speciesVerbs()
{
	// a change that keeps the bench as `name`: its thumbnail from the next frame that shows it
	const auto kept = [this](const std::string &name) {
		m_game->save(name, m_bench.current().lineage);
		m_editing = name;
		m_thumb = Thumb{ Thumb::Of::Species, name, m_slots[0].hash };
	};
	m_intents.on("floragen.species", [this](const Json::Value &) { return answered(); });
	m_intents.on("floragen.species.open", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string name = text(intent, "name");
			floragen::Specimen s = m_bench.current(); // (where the bench is: the species there)
			s.lineage = m_game->lineageOf(name);
			// (where it can't live, it's stood where it can: the first of the page's places it lives in, so a desert
			// plant opened at the bench's lowland shows itself, not a refusal)
			if (!floragen::specimen::traits(s).lives && intent.isMember("sites"))
				for (const Json::Value &site : intent["sites"]) {
					floragen::Specimen there = s;
					there.site = floragen::specimen::site(site);
					if (floragen::specimen::traits(there).lives) {
						s = std::move(there);
						break;
					}
				}
			m_bench.adopt(std::move(s));
			m_editing = name;
			moved();
			return answered();
		});
	});
	m_intents.on("floragen.species.save", [this, kept](const Json::Value &) {
		return refusing([&] {
			if (!m_editing || !m_game->has(*m_editing))
				throw std::invalid_argument("no species is open to save: open one, or keep the bench as a new one");
			kept(*m_editing);
			return answered();
		});
	});
	m_intents.on("floragen.species.create", [this, kept](const Json::Value &intent) {
		return refusing([&] {
			const std::string asked = intent["name"].isString() ? intent["name"].asString() : "";
			const std::string name = asked.empty() ? m_game->fresh(m_bench.current().lineage) : asked;
			if (m_game->has(name))
				throw std::invalid_argument("there's a species called " + name + " already: open it to change it");
			// (a sibling of the species open: one family, living where it does)
			const bool sibling = intent["sibling"].isBool() && intent["sibling"].asBool();
			if (sibling && (!m_editing || !m_game->has(*m_editing)))
				throw std::invalid_argument("a sibling is of the species open on the bench: open one first");
			const std::optional<std::string> of = m_editing;
			kept(name);
			if (sibling)
				m_game->sibling(name, *of);
			return answered();
		});
	});
	m_intents.on("floragen.species.rename", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string from = text(intent, "from"), to = text(intent, "to");
			m_game->rename(from, to);
			if (m_editing == from)
				m_editing = to;
			return answered();
		});
	});
	m_intents.on("floragen.species.remove", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string name = text(intent, "name");
			m_game->remove(name);
			if (m_editing == name)
				m_editing.reset();
			return answered();
		});
	});
	// a favourite made a species of the game's (sprint 176): its thumbnail its favourite's
	m_intents.on("floragen.toGame", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string id = text(intent, "id");
			const std::string name = m_game->add(id, floragen::specimen::read(m_shelf->specimen(id)).lineage);
			if (fs::PathExists(m_shelf->thumb(id))) {
				fs::CreateAllDirs(fs::RemoveLastPathComponent(m_game->thumb(name)));
				if (!fs::CopyFileContents(m_shelf->thumb(id), m_game->thumb(name)))
					throw std::runtime_error("couldn't copy " + id + "'s thumbnail to " + m_game->thumb(name));
				m_game->thumbed(name);
			}
			return answered();
		});
	});
}

Json::Value Floragen::answered()
{
	Json::Value out;
	out["species"] = m_game->list();
	out["state"] = state();
	out["favourites"] = favourites();
	return out;
}

} // namespace lab
