// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <array>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

/*
	The figure's moves as data (sprint 130): every recorded stride and move it plays, read from the motion store
	(assets/motion: a file a clip, store.cpp) at start, in place of headers compiled in. Each move is
	a role the figure plays ("walk", "punch_right") and one or more variants of it ("kimodo", "mocap"), one of them
	chosen. Read once, checked once: past load, every role the figure plays is there, whole.
*/
namespace figure {

// The recorded skeleton's joints, in the order every frame lists them.
enum Joint { HIPS, CHEST, CHEST4, NECK, HEAD, HEAD_END, RIGHTSHOULDER, RIGHTELBOW, RIGHTWRIST, LEFTSHOULDER, LEFTELBOW,
	LEFTWRIST, RIGHTHIP, RIGHTKNEE, RIGHTANKLE, RIGHTTOE, LEFTHIP, LEFTKNEE, LEFTANKLE, LEFTTOE, JOINTS };
constexpr int PHASES = 32; // a stride's samples

// Each joint against the hips, in legs: x right, y up, z ahead (the hips' own: y their height).
using Frame = std::array<std::array<float, 3>, JOINTS>;
using Down = std::array<bool, 2>; // each foot on the ground, right then left

// A stride, averaged from several.
struct Cycle
{
	float pace;   // legs/s
	float period; // s a stride
	int strides;  // averaged
	float way;    // degrees it went, against the way it faced: 0 ahead, 90 its right
	std::array<Frame, PHASES> at;
	std::array<Down, PHASES> down; // low and still, in most of its strides
	std::string about;             // where it came from: a prompt and seed, or a recording
	float score = -1;              // a candidate's, 0..1 (bun sweep:motion); shipped, -1
	std::string notes;             // and what its scoring noticed
};

// A move played once.
struct Clip
{
	float fps;
	int frames;
	int off, back; // a jump: the frames it leaves the ground, and is back on it (a strike: its first and last)
	int hit;       // a strike: the frame it lands; a jump's, -1
	float pace;    // legs/s it went, in the air
	std::vector<Frame> at;
	std::vector<Down> down;
	std::string about;
	float score = -1;
	std::string notes;
};

// The store isn't there, or isn't what the figure needs: which file, and what's wrong with it.
struct CatalogueError : std::runtime_error
{
	using std::runtime_error::runtime_error;
};

class Catalogue
{
public:
	template <typename T> struct Role
	{
		std::string chosen;
		std::map<std::string, T> variants;
	};

	// Whether every role the figure plays must be there: the store's must (a test's piece of one needn't).
	enum class Whole { REQUIRED, PARTIAL };
	// Read from the motion store (a folder: motion.json, and <role>/<variant>.json a clip). Throws CatalogueError.
	static Catalogue open(const std::string &dir);
	// Read from a whole catalogue's text (`where` names it in errors). Throws CatalogueError.
	static Catalogue parse(const std::string &text, const std::string &where, Whole whole = Whole::REQUIRED);
	// From its roles, read already (the motion store's bake, baked.h): held to what parse holds them to. Throws
	// CatalogueError.
	static Catalogue made(std::map<std::string, Role<Cycle>> cycles, std::map<std::string, Role<Clip>> clips,
			const std::string &where, Whole whole = Whole::REQUIRED);

	// A role's chosen variant. Every role the figure plays is there (load made sure).
	const Cycle &cycle(const std::string &role) const;
	const Clip &clip(const std::string &role) const;
	bool hasClip(const std::string &role) const { return m_clips.count(role) > 0; } // (one the figure can play without)

	const std::map<std::string, Role<Cycle>> &cycles() const { return m_cycles; }
	const std::map<std::string, Role<Clip>> &clips() const { return m_clips; }
	// The same, with another of a role's variants chosen. Throws CatalogueError if it hasn't that one.
	Catalogue choosing(const std::string &role, const std::string &variant) const;
	// The same, without one variant (discarded): a role choosing it goes back to its first.
	Catalogue without(const std::string &role, const std::string &variant) const;

private:
	std::map<std::string, Role<Cycle>> m_cycles;
	std::map<std::string, Role<Clip>> m_clips;
};

// The roles the figure plays: a catalogue without each of them is refused.
extern const std::array<const char *, 15> CYCLE_ROLES;
extern const std::array<const char *, 6> CLIP_ROLES;

/*
	The catalogue the figures are playing now. Swapped whole (another variant made active, one discarded): a
	figure partway through a clip keeps the catalogue it started it from, so nothing it holds goes away under it.
*/
class Library
{
public:
	explicit Library(Catalogue first);
	std::shared_ptr<const Catalogue> current() const { return m_current; }
	// Builds the candidate first: if it throws, nothing's changed.
	void choose(const std::string &role, const std::string &variant);
	void replace(Catalogue next);

private:
	std::shared_ptr<const Catalogue> m_current;
};

} // namespace figure
