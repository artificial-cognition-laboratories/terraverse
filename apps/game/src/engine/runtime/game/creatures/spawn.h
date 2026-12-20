// Terraverse: creatures filling the world (sprint 182). Every couple of seconds, about each player, a spot a little
// way off on the ground they stand on; what lives there (a species whose lands take its biome, in the light; or, in
// the dark, one that comes out in it) hatches there, a group of them, while there are fewer than a few about.
#pragma once

#include <map>
#include <random>
#include <string>

namespace engine { struct World; }

namespace creatures {

struct Species;

class Spawner
{
public:
	struct Opts
	{
		engine::World &world;
		const std::map<std::string, Species> &species; // by name
	};
	explicit Spawner(Opts opts);

	void step(float dt);
	// Whether it finds any (a mod's game.worlds.wild): on till one says otherwise, and again when the mods restart.
	void allow(bool on) { m_on = on; }

private:
	Opts m_opts;
	float m_for = 0; // s till it looks again
	bool m_on = true;
	std::mt19937 m_random;
};

} // namespace creatures
