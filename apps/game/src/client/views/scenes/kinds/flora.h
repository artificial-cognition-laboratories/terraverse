// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/scenes/scene.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include <json/json.h>
#include <map>
#include <memory>
#include <vector>

namespace shell {

/*
	The wiki's Flora page: a plant grown by the game's own generator (flora/)
	from the site the page sets, one of a world's lineages at a time. Nothing
	is worked out here but how to draw it.
*/
class Flora
{
public:
	Flora();
	// { world: string, lineage: index, plant: its own seed, look?: "mesh" | "game" | "voxels", push?: bool (a body swept through it, back and forth), leafGrain?: 0 (the budget's) | 1 | 2 | 4 | 8 | 16, life: { age, season } (0..1), genes?: { id: value } (over the lineage's), site: { heat, wet, season, fertility, sand, clay, stones,
	//   depth, wind, slope, upset, bank } }: fails (shell/errors.json) on what isn't one
	void set(const Json::Value &intent);
	// The world's lineages, what the site comes to, and the plant's traits and blocks.
	Json::Value state() const;
	// What's drawn, as the look says: the plant's voxels as boxes, or its mesh (the other empty).
	Scene::Boxes boxes() const;
	Quads::Mesh quads() const;
	Scene::Ground ground() const;
	// A site's soil and its ground's top (0xRRGGBB): the lab's ground is the wiki's
	struct Soil
	{
		u32 soil, top;
	};
	static Soil soil(const flora::Site &site);
	// Whether it's grown again since this was last asked.
	bool takeGrown()
	{
		const bool grown = m_drawn != m_version;
		m_drawn = m_version;
		return grown;
	}
	// `dt` s of its springs (flora::bend), a body swept through it if it's pushed: whether it moved (its quads are new).
	bool bend(float dt);
	// How far back shows all of it.
	float distance() const;
	// A part's colour as the wiki draws it (and the floragen lab): green stems take the leaf's, woody ones the bark's.
	static video::SColor colour(const flora::Traits &traits, flora::Part part);

private:
	void regrow();

	std::string m_world = "terra";
	int m_chosen = 0;
	u32 m_seed = 1;
	flora::Site m_site;
	flora::Life m_life;
	std::map<int, flora::fix> m_genes; // set by hand, by Gene
	std::vector<flora::Lineage> m_lineages;
	flora::Traits m_traits;
	enum class Look { Mesh, Game, Voxels }; // its mesh as the wiki draws it, as the game does (leaves merged, a crown's budget), or its voxels
	Look m_look = Look::Mesh;
	int m_leaf_grain = 0;
	flora::Grown m_grown;
	flora::mesh::Mesh m_mesh;
	std::vector<flora::bones::Bone> m_bones;
	std::unique_ptr<flora::bend::Bend> m_bend; // (reads m_bones)
	bool m_push = false;
	float m_pushed = 0; // s into the sweep
	u64 m_bent = 0;     // its quads' moves
	video::SColor colourOf(flora::Part part) const { return colour(m_traits, part); }
	u64 m_version = 0, m_drawn = 0;
};

} // namespace shell
