// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/entities/fauna/faunagen/src/gait/gaits.h"
#include "library/universe/entities/fauna/faunagen/src/genes/genes.h"
#include <array>
#include <cstdint>
#include <vector>

/*
	A creature's body at rest: its bones (a tree: each a length and its girth
	at either end) and where they join. Metres, in the body's frame: +y up,
	+z ahead, +x to its right, the ground at y = 0 under the middle of its
	torso. A rig is what genes make once; a pose (pose.h) is where its
	bones are this frame.
*/
namespace fauna {

// What a bone is: how it's posed and drawn.
enum class Part : uint8_t
{
	Torso,
	Neck,
	Skull,
	Snout,
	Ear,
	Upper, // a leg's: upper arm, thigh
	Lower, // forearm, shin
	Meta,  // the long foot bones: a deer's cannon; none in a bear (plantigrade)
	Paw,   // what stands on the ground: a hoof, a paw, a sole; a bird's toes
	Tail,  // a tail's segment
	Wing,  // a bird's: arm, forearm and hand, each a bone, a slab folded along its side
	Shank, // a bird's bare tarsus: its long, thin foot bone (in a leg's meta)
	Fan,   // a bird's tail: a flat fan of feathers
	Horn,  // a horn's or an antler's segment, or a tine
	Count,
};
constexpr size_t PARTS = size_t(Part::Count);

// Half its width (across, x) and half its height, at one end.
struct Girth
{
	float half_wide, half_tall;
};

struct Bone
{
	Part part;
	int parent;  // its index; -1 for the root
	float length;
	Girth from, to;
	Region region;
};

// A four-legged rig's legs in order: left front, right front, left hind, right hind. (A bird's: left, right.)
enum class Foot : uint8_t
{
	LeftFront,
	RightFront,
	LeftHind,
	RightHind,
};

// How a leg folds: which way its middle joint bends, and how its long foot bone (if it has one) is held.
enum class Fold : uint8_t
{
	Fore, // its elbow behind, its cannon about plumb: a foreleg
	Hind, // its stifle ahead, its cannon parallel to its thigh (the pantograph): a hind leg
	Bird, // its knee ahead, hidden in the body, its bare foot bone about plumb from the heel
};

struct Leg
{
	bool front;    // a forelimb (a bird has none to stand on)
	Fold fold;
	float side;    // −1 left, +1 right
	v3f joint;     // where it meets the body at rest: shoulder or hip, body frame
	int upper, lower, meta, paw; // bones; meta is −1 for a leg without one
	float reach;   // upper + lower + meta: the most it reaches, joint to ankle
	float rest;    // its joint's height over the ground standing (joint to ankle, straight down)
	float out;     // m: how far out to its side its foot stands from its joint (a lizard's, sprawled)
	float splay;   // 0..1: its middle joint bending back or ahead (0) .. out and up, a lizard's elbow (1)
};

// A bird's wing, folded along its side at rest: its three bones, from the shoulder.
struct Wing
{
	float side;  // −1 left, +1 right
	v3f joint;   // the shoulder, body frame
	int arm, fore, hand;
};

// A bone held in the head's frame (a horn, an antler's beam or tine): metres from where the neck meets the skull,
// x to its right, y up from its crown, z along its face.
struct HeadBone
{
	int bone;
	v3f from, to;
};

// An arm, hanging from its shoulder: upper arm, forearm and hand.
struct Arm
{
	float side; // −1 left, +1 right
	v3f joint;  // the shoulder, body frame
	int upper, lower, hand;
};

struct Rig
{
	Plan plan;
	std::vector<Bone> bones;

	// The torso's sections, rump to chest, and the points they run between at rest.
	std::vector<int> torso;
	v3f rump, chest; // the spine's ends, body frame
	float flex;      // 0..1: how far the spine bends at a gallop
	float wave;      // how far the spine swings side to side as it walks: 1 a mammal's, more a lizard's, 0 a bird's
	std::vector<Leg> legs;       // what it stands on: a quadruped's in Foot's order, a bird's left and right
	std::vector<Wing> wings;     // a bird's, left and right
	std::vector<Arm> arms;       // a biped's, left and right
	float hold = 0;              // 0..1: its arms hanging .. held out ahead
	float lurch = 0;             // 0..1: its walk steady .. lurching, its head lolling
	std::vector<Gait> gaits;     // what it moves in, slowest first (a hopping bird only hops)
	std::vector<int> neck;
	v3f neck_foot;   // where the neck leaves the chest, body frame
	v3f neck_rest;   // the neck's line at rest, from its foot (its length is its bones')
	int skull, snout;
	float snout_turn; // radians: how far the snout (a beak) turns down from the face
	std::vector<int> ears;       // none for a bird
	std::vector<HeadBone> horns; // a quadruped's horns or antlers, both sides (none for most)
	float ear_rise;  // radians: how far ears stand up from out sideways
	std::vector<int> tail; // root first
	float tail_droop; // radians below the spine's line, at rest

	float bob;       // 0..1: how far its head holds still as it walks and then thrusts (a pigeon's: 1)

	// what covers it (sprint 195), 0 for none: fur standing out past its rounds, snow and ice caked on top
	float shag = 0, frost = 0;

	float mass;      // kg: its shapes' volume as flesh
	float height;    // m: the top of it standing (its back, or a bird's head)
	float hip;       // m: its legs' mean standing height, the length gaits are scaled by (Froude)
	float top_froude; // the fastest it gallops, as v²/(g·hip): slender bodies reach higher
};

// A surface gene as the rig keeps it: nothing below a threshold, so an individual's drift from none gives none.
inline float surface(float gene)
{
	return gene < 0.05f ? 0.0f : gene;
}

// The mass of bones drawn as this rig's beams, as flesh (kg).
float massOf(const std::vector<Bone> &bones);

// The four-legged plan's rig (rig/quadruped.cpp).
Rig quadruped(const Creature &c);
// A bird's (rig/bird.cpp).
Rig bird(const Creature &c);
// A biped's: two legs, upright, with arms (rig/biped.cpp).
Rig biped(const Creature &c);

} // namespace fauna
