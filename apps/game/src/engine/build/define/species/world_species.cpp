// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/species/world_species.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace species {

std::shared_ptr<const flora::Table> WorldSpecies::boot(const Opts &o)
{
	const std::string path = o.world + DIR_DELIM "species.json";
	std::vector<flora::Species> declared;
	try {
		for (const sidecar::Content::Plant &p : o.declared) {
			Json::Value json;
			Json::CharReaderBuilder reader;
			std::string errors;
			std::istringstream in(p.json);
			if (!Json::parseFromStream(reader, in, &json, &errors))
				throw std::invalid_argument("species " + p.name + ": its definition isn't JSON: " + errors);
			declared.push_back(read(p.name, json));
		}
	} catch (const std::invalid_argument &e) {
		throw std::runtime_error(std::string("a mod's plant: ") + e.what());
	}
	Slots kept;
	if (fs::PathExists(path)) {
		std::ifstream file(path);
		std::stringstream text;
		text << file.rdbuf();
		try {
			kept = slots(text.str());
		} catch (const std::invalid_argument &e) {
			throw std::runtime_error("species.json: " + std::string(e.what()));
		}
	}
	std::shared_ptr<const flora::Table> table;
	try {
		table = std::make_shared<const flora::Table>(settle(kept, std::move(declared)));
	} catch (const std::invalid_argument &e) {
		throw std::runtime_error(std::string("plant species: ") + e.what());
	}
	if (slotsOf(*table) != kept && !fs::safeWriteToFile(path, slotsText(slotsOf(*table))))
		throw std::runtime_error("The world's plant species can't be kept (species.json)");
	int gone = 0;
	for (const std::optional<flora::Species> &s : *table)
		gone += s ? 0 : 1;
	infostream << "World: " << table->size() - gone << " plant species, " << gone << " gone" << std::endl;
	return table;
}

} // namespace species
