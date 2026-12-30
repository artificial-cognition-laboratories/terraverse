// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The figure at rest as armour is drawn round it (assets/misc/figure.json, read by terra) is the skeleton's own.
#include "tests/library/check.h"
#include "library/universe/entities/figure/figure.h"
#include <fstream>
#include <json/json.h>
#include <map>

using namespace figure;

namespace {

// standing, arms hanging: the bones as the figure's built
Bones standing()
{
	constexpr float S = FIGURE_SCALE;
	Bones b;
	b.hips.at = v3f(0, HIP_HEIGHT * S, 0);
	b.chest.at = v3f(0, HIPS_TALL * S, 0);
	b.head.at = v3f(0, CHEST_TALL * S, 0);
	for (int side : { 0, 1 }) {
		const float x = side ? -1.f : 1.f;
		b.upper[side].at = v3f(x * SHOULDER_OUT * S, SHOULDER_UP * S, 0);
		b.fore[side].at = v3f(0, -UPPER_ARM * S, 0);
		b.hand[side].at = v3f(0, -FOREARM * S, 0);
		b.thigh[side].at = v3f(x * HIP_WIDE * S, HIP_HEIGHT * S, 0);
		b.shin[side].at = v3f(0, -THIGH * S, 0);
	}
	return b;
}

} // namespace

TEST_CASE("figure.json: every bone's joint and box as the skeleton has them")
{
	std::ifstream in(FIGURE_REST);
	Json::Value table;
	REQUIRE(in);
	in >> table;

	std::map<std::string, std::pair<v3f, Bone>> placed;
	eachBonePlaced(standing(), [&](const Bone &bone, const core::matrix4 &m) {
		placed.emplace(bone.name, std::pair(m.getTranslation(), bone));
	});
	// (its paired bones by the skeleton's names: the left, on the viewer's right)
	const std::map<std::string, std::string> LEFT = { { "upperArm", "upper_arm.l" }, { "forearm", "forearm.l" },
		{ "hand", "hand.l" }, { "thigh", "thigh.l" }, { "shin", "shin.l" } };
	constexpr float SIXTEENTHS = 16 / FIGURE_SCALE;
	CHECK(table["bones"].size() == 8);
	for (const Json::Value &row : table["bones"]) {
		const std::string id = row["id"].asString();
		CAPTURE(id);
		const auto left = LEFT.find(id);
		const auto it = placed.find(left == LEFT.end() ? id : left->second);
		REQUIRE(it != placed.end());
		const auto &[joint, bone] = it->second;
		const auto same = [&](const char *field, v3f v) {
			CAPTURE(field);
			for (int axis = 0; axis < 3; axis++)
				CHECK(row[field][axis].asFloat() == doctest::Approx(v[axis] * SIXTEENTHS).epsilon(0.001));
		};
		same("at", v3f(-joint.X, joint.Y, joint.Z)); // (the viewer's right is the figure's left)
		same("size", bone.size);
		same("centre", bone.centre);
	}
}
