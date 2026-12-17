// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/gait/carriage.h"

namespace fauna::carry {

// A bird's neck and head, its head held still in the world as it steps and thrust ahead again (by
// how much it bobs); its wings folded at its sides and its tail flicking as it goes.
class Bird final : public Carriage
{
public:
	struct Opts
	{
		const Rig &rig;
	};
	explicit Bird(Opts opts);

	void step(const Carried &c, Pose &pose) override;
	void reset() override {}

private:
	const Rig &m_rig;
};

} // namespace fauna::carry
