// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// herbs.json into the game: each herb's sprites and pictures written into the textures folder (the old ones taken
// away), and crops.json's plants, nodes and items written from them. Run by hand (bun bake:herbs), its output kept.
// herbgen_bake <herbs.json> <crops.json> <textures dir>
#include "library/universe/worlds/gen/flora/herbgen/herbgen.h"
#include "library/universe/worlds/gen/flora/herbgen/tools/io.h"
#include <filesystem>
#include <iostream>

using namespace herbgen;

int main(int argc, char **argv)
{
	if (argc != 4) {
		std::cerr << "herbgen_bake <herbs.json> <crops.json> <textures dir>\n";
		return 2;
	}
	try {
		const Baked baked = bake(read(io::readJson(argv[1])), io::readJson(argv[2]));
		namespace fs = std::filesystem;
		fs::create_directories(argv[3]);
		for (const auto &f : fs::directory_iterator(argv[3]))
			if (f.path().filename().string().rfind("herb_", 0) == 0)
				fs::remove(f.path());
		for (const auto &[file, image] : baked.images)
			io::writeFile((fs::path(argv[3]) / file).string(), png(image));
		io::writeJson(argv[2], baked.crops);
		std::cout << baked.crops["plants"].size() << " plants, " << baked.images.size() << " pictures\n";
	} catch (const std::exception &e) {
		std::cerr << "herbgen_bake: " << e.what() << "\n";
		return 1;
	}
}
