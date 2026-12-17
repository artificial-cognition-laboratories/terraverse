// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/gait/carriage.h"
#include "library/universe/entities/fauna/faunagen/src/gait/chain.h"
#include <vector>

namespace fauna::carry {

// A four-legged body's neck and head, held steadier than the body under them; its ears and tail
// following it.
class Quadruped final : public Carriage
{
public:
	struct Opts
	{
		const Rig &rig;
	};
	explicit Quadruped(Opts opts);

	void step(const Carried &c, Pose &pose) override;
	void reset() override;

private:
	const Rig &m_rig;
	Chain m_tail;
	std::vector<Chain> m_ears;
};

} // namespace fauna::carry
