// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/items/worn.h"

#include "src/engine/build/define/items/inventory.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/util/data/serialize.h"

namespace worn {

Names names(const Inventory &inventory)
{
	Names out;
	const InventoryList *list = inventory.getList(LIST);
	for (u32 i = 0; list && i < out.size() && i < list->getSize(); i++)
		out[i] = list->getItem(i).name;
	return out;
}

void serialize(std::ostream &os, const std::vector<Piece> &pieces)
{
	writeU8(os, (u8)pieces.size());
	for (const Piece &p : pieces) {
		writeU8(os, p.bone);
		writeV3F32(os, p.at);
		p.voxels.serialize(os);
		writeU8(os, p.under.has_value());
		if (p.under)
			writeU32(os, *p.under);
	}
}

std::vector<Piece> deSerialize(std::istream &is)
{
	std::vector<Piece> out;
	const u8 count = readU8(is);
	for (u8 i = 0; i < count; i++) {
		const u8 bone = readU8(is);
		if (bone >= BONES.size())
			throw SerializationError("a piece worn on bone " + std::to_string(bone));
		const v3f at = readV3F32(is);
		out.push_back({ .bone = bone, .at = at, .voxels = voxels::Voxels::deSerialize(is) });
		if (readU8(is))
			out.back().under = readU32(is);
	}
	return out;
}

void serialize(std::ostream &os, const std::optional<gear::Armour> &armour)
{
	writeU8(os, armour.has_value());
	if (!armour)
		return;
	for (const float v : { armour->mass, armour->stops.cut, armour->stops.pierce, armour->stops.blunt, armour->uses })
		writeF32(os, v);
}

std::optional<gear::Armour> armour(std::istream &is)
{
	if (!readU8(is))
		return std::nullopt;
	gear::Armour a;
	for (float *v : { &a.mass, &a.stops.cut, &a.stops.pierce, &a.stops.blunt, &a.uses })
		*v = readF32(is);
	return a;
}

} // namespace worn
