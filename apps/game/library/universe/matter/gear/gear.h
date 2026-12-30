// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Json { class Value; }

/*
	Gear (sprint 203): what a tool, a weapon or armour is like in what it's made of. An item is form × material: the
	form (an axe) is assets/world/forms.json's, the material (bronze) assets/matter/gear.json's, and every number
	between them is worked out here, never authored. Each is against the form in steel, which forms.json describes.

	Pure, floats: it decides how things handle, never the land. No threads; a Materials is immutable once loaded.
*/
namespace gear {

// What a material can be made into, roughly: a form takes groups, or materials by name.
// Glass: keen, and shatters. Heavy: a blunt head, never an edge. Edge: too brittle for a whole head, so it's set in a steel body.
enum class Group : uint8_t { Wood, Bone, Stone, Glass, Metal, Heavy, Edge, Cloth, Hide, Composite, Count };
inline constexpr std::array<std::string_view, (size_t)Group::Count> GROUPS = {
	"wood", "bone", "stone", "glass", "metal", "heavy", "edge", "cloth", "hide", "composite" };

struct Material
{
	std::string id, name;
	std::string of;        // the substance or blend it is
	Group group = Group::Metal;
	float density = 0;     // kg/m³, its pores and all
	float hardness = 0;    // Vickers
	float strength = 0;    // MPa
	float toughness = 0;   // J/m²
	float conducts = 0;    // W/(m·K)
	float keen = 1;        // how fine an edge it takes, against ground steel's
};

// A blow's harm, by how it's done.
struct Harm
{
	float cut = 0, pierce = 0, blunt = 0;
	float total() const { return cut + pierce + blunt; }
};

struct Form
{
	std::string id;
	float head = 0, haft = 0; // cm³ (no haft: shears are all blade)
	Harm harm;                // in steel
	std::vector<std::string> takes; // groups, or materials' ids
};

// A form in a material.
struct Worked
{
	float mass = 0;  // kg
	float swing = 1; // × the time steel's takes to swing
	float pace = 1;  // × as fast as steel's at its work (digging, chopping)
	Harm harm;
	float uses = 0;  // how many blows it lasts
	int grade = 1;   // the hardest rock it bites as it should, of GRADES (rock's: rockGrade)
};

// How armour's made, as a whole suit in the material it's measured in (sprint 205: assets/world/armour.json).
struct Construction
{
	std::string id, measured;
	std::vector<std::string> takes; // groups, or materials' ids
	float litres = 0; // of its material in the suit
	float rest = 0;   // kg: what else is in it (padding, straps, the steel a gem's set in)
	Harm stops;       // the share of each kind it turns aside
	float uses = 0;   // blows it stands
	float lining = 0; // clo: how warm the rest is
};

// A construction in a material: the suit, or one piece of it.
struct Armour
{
	float mass = 0;   // kg
	Harm stops;       // the share of each kind it turns aside, 0 to 1, where it covers
	float uses = 0;   // blows it stands
	float warmth = 0; // clo, over what it covers
};

// Where a piece is worn, and its share of the body: of a suit's mass, and of the blows that land anywhere.
enum class Slot : uint8_t { Head, Chest, Legs, Feet, Hands, Count };
using PerSlot = std::array<float, (size_t)Slot::Count>;
inline constexpr PerSlot SHARES = { 0.15f, 0.42f, 0.23f, 0.08f, 0.12f };

class Materials
{
public:
	// assets/matter's: gear.json, and the substances and blends it names. Fails with BAD_TABLE.
	static Materials load(const std::string &dir);

	const std::vector<Material> &all() const { return m_all; }
	const Material *find(const std::string &id) const; // null for one there isn't
	const Material &steel() const { return *find("steel"); } // what every form's measured against (load checks it's there)

	// A form as forms.json has it. Fails with BAD_FORM, naming a group or a material there isn't.
	Form form(const std::string &id, const Json::Value &v) const;
	Worked work(const Form &form, const Material &material) const;

	// A construction as armour.json has it. Fails with BAD_CONSTRUCTION, naming what's wrong.
	Construction construction(const std::string &id, const Json::Value &v) const;
	// One piece of a suit so made, of a material the construction takes.
	Armour piece(const Construction &construction, const Material &material, Slot slot) const;

private:
	explicit Materials(std::vector<Material> all) : m_all(std::move(all)) {}
	std::vector<Material> m_all;
};

// Rock by how hard it is to break, 1 to GRADES: soft (chalk, shale, coal), firm (limestone, sandstone, slate), hard
// (granite, basalt), and beyond rock (metal). `strength`: MPa to crush it.
inline constexpr int GRADES = 4;
int rockGrade(double strength);

// Whether the form can be made of it.
bool takes(const Form &form, const Material &material);
bool takes(const Construction &construction, const Material &material);

// How much of what they'd have they still move at, carrying `kg` of armour on the body: 1 with none.
float pace(float kg);

} // namespace gear
