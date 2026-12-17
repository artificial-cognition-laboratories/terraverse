// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/gait/carriage.h"

namespace fauna::carry {

// A biped's trunk upright over its hips, swaying over each planted foot as much as it lurches; its head on its
// neck, lolling as it lurches; its arms swinging against its legs, or held out ahead, and raised and brought down
// together in a blow.
class Biped final : public Carriage
{
public:
	struct Opts
	{
		const Rig &rig;
	};
	explicit Biped(Opts opts);

	void step(const Carried &c, Pose &pose) override;
	void reset() override {}

private:
	const Rig &m_rig;
};

} // namespace fauna::carry
