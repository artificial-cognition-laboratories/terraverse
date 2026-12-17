// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_aabb3d.h"
#include "library/universe/form/voxels/voxels.h"
#include <iosfwd>
#include <optional>
#include <vector>

/*
	parts: a catalogue part (sprint 142): a thing made whole and joined into machines, a wheel,
	an engine, a seat, a frame. Its item's voxels are its shape; this is what it is besides.

	A shape's axes are x ahead, y up, z to its right (right-handed). A machine's grid is the
	world's: z ahead, x right. So x and z change places, here and nowhere else.
*/
namespace parts {

struct Part
{
	struct Stuff { float density, friction; }; // kg/m³, Coulomb
	struct Engine
	{
		float power, rpm;         // W, and the fastest it turns
		std::vector<float> gears; // m/s each reaches at that, the first lowest (none: as suits the machine's weight)
		float slip = 0.1f;        // a driven wheel's, as a share of the ground's pace, before it eases off
	};
	float mass = 0;                  // kg, shared among its cells by what each is made of
	std::vector<Stuff> stuffs;       // each of its voxels' colours'
	std::optional<Engine> engine;
	std::optional<v3f> seat;         // where its driver sits: sixteenths from its grid's corner, the machine's axes
	bool propeller = false;          // its machine's engines turn it, pulling ahead (sprint 143)
	std::optional<float> jet;        // N: it pushes ahead by itself, at full throttle in sea level's air (sprint 144)

	// Both throw SerializationError on what isn't a part of these voxels.
	void serialize(std::ostream &os) const;
	static Part deSerialize(std::istream &is, const voxels::Voxels &v);
};

// The shape's axes to the machine's (and back).
inline v3f turned(v3f v) { return v3f(v.Z, v.Y, v.X); }

// Boxes that fill it, each of one stuff, in sixteenths from its grid's corner (the machine's
// axes), their densities such that all of it weighs its mass.
struct Box { aabb3f box; float density, friction; };
std::vector<Box> boxes(const Part &part, const voxels::Voxels &v);

} // namespace parts
