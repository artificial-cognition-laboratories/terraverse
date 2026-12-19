// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/machines/workshop/design.h"

#include "src/engine/runtime/sim/machines/workshop/motion.h"
#include "src/engine/platform/base/exceptions.h"

namespace workshop {

piece::Machine assemble(IGameDef *gamedef, const Design &design)
{
	if (design.parts.empty())
		throw SerializationError("a machine of no parts");
	piece::Machine m(gamedef);
	std::vector<u64> ids;
	for (const Design::Part &p : design.parts)
		ids.push_back(m.add({ piece::Object::of(gamedef, p.item), piece::Pose{ p.corner, 0 } }).object.id());
	for (const Design::Joint &j : design.joints) {
		if (j.from >= ids.size() || j.to >= ids.size() || j.from == j.to)
			throw SerializationError("a joint between parts it hasn't");
		m.links().push_back({ ids[j.from], ids[j.to], j.joint, j.at, j.axis, j.spring, j.control });
	}
	m.setFront(v3s16(0, 0, 1));
	return m;
}

Designs::Designs(const Opts &opts) : m_gamedef(opts.gamedef)
{
	for (const auto &[item, design] : opts.designs) {
		try {
			const piece::Machine m = assemble(m_gamedef, design);
			compile(m, opts.materials, m_gamedef);
			m_texts[item] = m.write();
		} catch (const std::exception &e) {
			throw BaseException("machine " + item + ": " + e.what());
		}
	}
}

piece::Machine Designs::make(const std::string &item) const
{
	piece::Machine m(m_gamedef);
	m.read(m_texts.at(item));
	m.renew();
	return m;
}

} // namespace workshop
