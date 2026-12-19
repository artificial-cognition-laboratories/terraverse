// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The starter set (sprint 176): the plant species @terraverse/flora declares, written once and kept as data. The
// founders of flora::STARTER_SEED, then the floragen lab's favourites (lab/candidates.json), each a species of the
// mod's, named by its lineage. Run by apps/game/scripts/bake/flora-starter.sh:
//   starter <candidates.json> <species.json>

#include "library/universe/worlds/gen/flora/floragen/src/flora.h"
#include "src/engine/build/define/species/species.h"
#include <fstream>
#include <iostream>
#include <sstream>

int main(int argc, char **argv)
{
	if (argc != 3) {
		std::cerr << "usage: starter <candidates.json> <species.json>" << std::endl;
		return 2;
	}
	try {
		std::vector<flora::Lineage> lineages = flora::lineages(flora::STARTER_SEED, flora::STARTER_COUNT);
		std::ifstream in(argv[1]);
		Json::Value candidates;
		Json::CharReaderBuilder reader;
		std::string errors;
		if (!in || !Json::parseFromStream(reader, in, &candidates, &errors))
			throw std::invalid_argument(std::string(argv[1]) + " doesn't read: " + errors);
		std::vector<std::string> from(lineages.size()); // each's favourite, if one
		for (const Json::Value &c : candidates["candidates"]) {
			lineages.push_back(species::lineage(c["specimen"]["lineage"]));
			from.push_back(c["id"].asString());
		}
		const flora::Table table = flora::tableOf(lineages, "flora");
		Json::Value out;
		out["about"] = "The starter set (sprint 176): flora::STARTER_SEED's founders, then the floragen lab's favourites. "
			"Written by apps/game/scripts/bake/flora-starter.sh; a species here is kept as it's written, by its id.";
		for (size_t i = 0; i < table.size(); i++) {
			const flora::Species &s = *table[i];
			flora::check(s);
			const std::string name = s.id.substr(s.id.find(':') + 1);
			out["species"][name] = species::json(s.lineage);
			// (which favourite each of the lab's is: the lab marks it, and adding it again changes it)
			if (!from[i].empty())
				out["lab"][from[i]] = name;
		}
		Json::StreamWriterBuilder writer;
		writer["indentation"] = "\t";
		std::ofstream file(argv[2]);
		file << Json::writeString(writer, out) << "\n";
		if (!file)
			throw std::runtime_error(std::string("can't write ") + argv[2]);
		std::cout << "wrote " << table.size() << " species (" << flora::STARTER_COUNT << " founders, "
				<< table.size() - flora::STARTER_COUNT << " favourites) to " << argv[2] << std::endl;
	} catch (const std::exception &e) {
		std::cerr << "starter: " << e.what() << std::endl;
		return 1;
	}
}
