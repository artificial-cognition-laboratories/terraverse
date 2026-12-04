// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

class BiomeManager;
class NodeDefManager;

// The generator's biomes (assets/world/biomes.json: what terragen's land is made of where) into
// `biomes`, their blocks resolved by name in `ndef`. The server's generator and a client's land
// maker (generate/maker) read the same file, so they place the same blocks. Throws on a bad one.
void readBiomes(BiomeManager &biomes, const NodeDefManager &ndef);
