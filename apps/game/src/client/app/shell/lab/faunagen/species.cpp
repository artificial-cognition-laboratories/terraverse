// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/faunagen/faunagen.h"
#include "src/client/app/shell/lab/common/intent.h"
#include "src/shared/platform/system/filesys.h"
#include <stdexcept>

namespace lab {

using intent::refusing;
using intent::text;

/*
	The game's creatures edited from the lab (sprint 177; bridge/faunagen.ts, faunagen.species.*): the whole list of
	what @terraverse/fauna has. A species opened is put on the bench, and Save keeps the bench as it; New keeps it as
	another; a favourite is added as one. Each kept is thumbnailed from the next frame drawn.
*/
void Faunagen::speciesVerbs()
{
	// a change that keeps the bench as `name`: its thumbnail from the next frame drawn
	const auto kept = [this](const std::string &name) {
		m_game->save(name, m_bench.current());
		m_editing = name;
		m_thumb = Thumb{ Thumb::Of::Species, name };
	};
	m_intents.on("faunagen.species", [this](const Json::Value &) { return answered(); });
	m_intents.on("faunagen.species.open", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string name = text(intent, "name");
			m_bench.adopt(m_game->specimenOf(name));
			moved();
			m_editing = name;
			return answered();
		});
	});
	m_intents.on("faunagen.species.save", [this, kept](const Json::Value &) {
		return refusing([&] {
			if (!m_editing || !m_game->has(*m_editing))
				throw std::invalid_argument("no creature is open to save: open one, or keep the bench as a new one");
			kept(*m_editing);
			return answered();
		});
	});
	m_intents.on("faunagen.species.create", [this, kept](const Json::Value &intent) {
		return refusing([&] {
			const std::string asked = intent["name"].isString() ? intent["name"].asString() : "";
			const std::string name = asked.empty() ? m_game->fresh(m_bench.current()) : asked;
			if (m_game->has(name))
				throw std::invalid_argument("there's a creature called " + name + " already: open it to change it");
			kept(name);
			return answered();
		});
	});
	m_intents.on("faunagen.species.rename", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string from = text(intent, "from"), to = text(intent, "to");
			m_game->rename(from, to);
			if (m_editing == from)
				m_editing = to;
			return answered();
		});
	});
	m_intents.on("faunagen.species.remove", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string name = text(intent, "name");
			m_game->remove(name);
			if (m_editing == name)
				m_editing.reset();
			return answered();
		});
	});
	m_intents.on("faunagen.species.temper", [this](const Json::Value &intent) {
		return refusing([&] {
			m_game->temper(text(intent, "name"), text(intent, "temper"));
			return answered();
		});
	});
	// a favourite made a creature of the game's: its thumbnail its favourite's
	m_intents.on("faunagen.toGame", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string id = text(intent, "id");
			const std::string name = m_game->add(id, faunagen::specimen::read(m_shelf->specimen(id)));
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

Json::Value Faunagen::answered()
{
	Json::Value out;
	out["species"] = m_game->list();
	out["state"] = state();
	out["favourites"] = favourites();
	return out;
}

Json::Value Faunagen::favourites()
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
