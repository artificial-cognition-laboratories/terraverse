// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <map>
#include <string>
#include <vector>

class BiomeManager;
class NodeDefManager;

// The generator's biomes (assets/world/biomes.json: what terragen's land is made of where) into
// `biomes`, their blocks resolved by name in `ndef`. The server's generator and a client's land
// maker (generate/maker) read the same file, so they place the same blocks. Throws on a bad one.
void readBiomes(BiomeManager &biomes, const NodeDefManager &ndef);

// What a biome's soil is like beyond its blocks (sprint 194): what grows on its top (a cover in
// assets/matter/covers.json, "" none) and how it lies ("weathered", "sand", "gravel"), by biome name.
// Throws on a value it doesn't know.
struct BiomeGround
{
	std::string cover;
	std::string laid;
};
std::map<std::string, BiomeGround> readBiomeGround();
// Every cover a biome names, once, in name order: the covered soils there are
std::vector<std::string> biomeCovers();
