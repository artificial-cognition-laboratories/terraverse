// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/items/moving.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/util/data/serialize.h"

namespace moving {

namespace {
// An enum's place, checked: `most` of them
template <class E> E one(std::istream &is, E most, const char *what)
{
	const u8 v = readU8(is);
	if (v >= (u8)most)
		throw SerializationError("a gun's " + std::string(what) + " of " + std::to_string(v));
	return (E)v;
}
}

void serialize(std::ostream &os, const std::optional<Works> &works)
{
	writeU8(os, works.has_value());
	if (!works)
		return;
	writeU8(os, (u8)works->action);
	writeU8(os, (u8)works->loads);
	for (const f32 v : { works->interval, works->recoil, works->draw, works->zoom })
		writeF32(os, v);
	writeU8(os, (u8)works->pieces.size());
	for (const Piece &p : works->pieces) {
		writeU8(os, (u8)p.part);
		for (const v3f &v : { p.at, p.by, p.about, p.turn })
			writeV3F32(os, v);
		p.voxels.serialize(os);
	}
}

std::optional<Works> deSerialize(std::istream &is)
{
	if (!readU8(is))
		return std::nullopt;
	Works w;
	w.action = one(is, arms::Action::Count, "action");
	w.loads = one(is, (arms::Loads)2, "way of loading");
	for (float *v : { &w.interval, &w.recoil, &w.draw, &w.zoom })
		*v = readF32(is);
	const u8 count = readU8(is);
	for (u8 i = 0; i < count; i++) {
		const arms::works::Part part = one(is, arms::works::Part::Count, "part");
		const v3f at = readV3F32(is), by = readV3F32(is), about = readV3F32(is), turn = readV3F32(is);
		w.pieces.push_back({ .part = part, .at = at, .by = by, .about = about, .turn = turn, .voxels = voxels::Voxels::deSerialize(is) });
	}
	return w;
}

} // namespace moving
