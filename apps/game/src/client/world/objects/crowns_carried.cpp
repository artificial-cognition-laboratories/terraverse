// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/objects/crowns_carried.h"

#include "src/client/world/objects/content_cao.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/runtime/sim/machines/piece/machine.h"
#include "src/engine/platform/base/constants.h"

namespace objects {

std::vector<plants::Riding::Carried> crownsCarried(ClientEnvironment &env, v3f near, float range)
{
	std::vector<plants::Riding::Carried> out;
	std::vector<DistanceSortedActiveObject> objects;
	env.getActiveObjects(near, range, objects);
	for (const DistanceSortedActiveObject &d : objects) {
		auto *obj = dynamic_cast<GenericCAO *>(d.obj);
		const piece::Machine *machine = obj ? obj->getMachine() : nullptr;
		const core::matrix4 *frame = obj ? obj->getAbsolutePosRotMatrix() : nullptr;
		if (!machine || !frame || machine->crowns().empty())
			continue;
		// as its parts are drawn: its frame, then the first part's grid (its node (0, 0, 0) at the origin)
		const core::matrix4 grid = *frame * machine->scaling();
		for (const piece::Machine::Crown &c : machine->crowns()) {
			core::matrix4 foot;
			foot.setTranslation(intToFloat(c.foot, BS));
			out.push_back({ c.sprig, grid * foot });
		}
	}
	return out;
}

} // namespace objects
