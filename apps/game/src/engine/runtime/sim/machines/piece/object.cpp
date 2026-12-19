// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/machines/piece/object.h"
#include "src/engine/runtime/sim/machines/piece/header.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/util/data/serialize.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemdef.h"
#include <map>
#include <random>
#include <sstream>

namespace piece {

namespace {

const char MAGIC[] = "TFO1";
const char MAGIC_PART_2[] = "TFO2";
const char MAGIC_PART[] = "TFO3";
const char CARRIER[] = "core:part"; // what a part's cells are on its grid: pointed at, never drawn

} // namespace

u64 freshId()
{
	static std::mt19937_64 random{ std::random_device{}() };
	u64 id;
	do
		id = random();
	while (id == 0);
	return id;
}

ObjectText split(const std::string &text)
{
	const bool part = text.compare(0, 4, MAGIC_PART) == 0, part_2 = text.compare(0, 4, MAGIC_PART_2) == 0;
	if (!part && !part_2 && text.compare(0, 4, MAGIC) != 0) // a piece from before objects
		return { std::nullopt, "", text, text, std::nullopt };
	std::istringstream is(text, std::ios::binary);
	is.ignore(4);
	ObjectText out;
	out.id = readU64(is);
	if (*out.id == 0)
		throw SerializationError("object: no id");
	if (part || part_2)
		out.form = deSerializeString16(is);
	if (part) {
		if (readU8(is))
			out.box = aabb3f(readV3F32(is), readV3F32(is));
		return out;
	}
	out.design = deSerializeString32(is);
	out.built = deSerializeString32(is);
	return out;
}

Object::Object(IGameDef *gamedef) :
	m_gamedef(gamedef), m_id(freshId()), m_design(gamedef), m_built(gamedef)
{
}

Object Object::of(IGameDef *gamedef, const std::string &item)
{
	Object o(gamedef);
	o.m_form = item;
	o.fill();
	return o;
}

void Object::read(const std::string &text)
{
	const ObjectText p = split(text);
	m_form = p.form;
	if (m_form.empty()) {
		m_design.read(p.design);
		m_built.read(p.built);
	} else {
		fill();
	}
	m_id = p.id ? *p.id : freshId();
}

std::string Object::write() const
{
	std::ostringstream os(std::ios::binary);
	os.write(m_form.empty() ? MAGIC : MAGIC_PART, 4);
	writeU64(os, m_id);
	if (!m_form.empty()) { // its cells are its item's: its box is all that's read without it
		os << serializeString16(m_form);
		writeU8(os, m_box.has_value());
		if (m_box) {
			writeV3F32(os, m_box->MinEdge);
			writeV3F32(os, m_box->MaxEdge);
		}
		return os.str();
	}
	os << serializeString32(m_design.write());
	os << serializeString32(m_built.write());
	return os.str();
}

void Object::renew()
{
	m_id = freshId();
}

void Object::build()
{
	m_built.read(m_design.write());
}

void Object::fill()
{
	const ItemDefinition &def = m_gamedef->idef()->get(m_form);
	content_t carrier;
	if (!def.part || !def.voxels || !m_gamedef->ndef()->getId(CARRIER, carrier))
		throw SerializationError("object: no part \"" + m_form + "\" in this world");
	std::map<v3s16, shape::Shape> nodes;
	const auto &size = def.voxels->size();
	for (int z = 0; z < size[2]; z++)
		for (int y = 0; y < size[1]; y++)
			for (int x = 0; x < size[0]; x++)
				if (def.voxels->at(x, y, z)) { // (a shape's x is the machine's z: parts::turned)
					const v3s16 c(z, y, x);
					nodes[v3s16(c.X >> 4, c.Y >> 4, c.Z >> 4)].set(v3s16(c.X & 15, c.Y & 15, c.Z & 15), true);
				}
	m_design = Piece(m_gamedef);
	for (const auto &[p, cells] : nodes) {
		m_design.map().setNode(p, MapNode(carrier));
		m_design.map().setShape(p, cells);
	}
	build();
	m_box = boxOf(m_built.write());
}

Piece Object::unbuilt() const
{
	Piece out(m_gamedef);
	m_design.each([&](v3s16 p, MapNode n, const shape::Shape *designed) {
		const MapNode b = m_built.node(p);
		if (b.getContent() != n.getContent()) {
			out.map().setNode(p, n);
			if (designed)
				out.map().setShape(p, *designed);
			return;
		}
		const shape::Shape *built = m_built.shape(p);
		if (!built)
			return; // built whole: all of it
		shape::Shape left;
		bool any = false;
		const shape::Shape want = designed ? *designed : shape::Shape::whole();
		for (s16 x = 0; x < shape::STEPS; x++)
			for (s16 y = 0; y < shape::STEPS; y++)
				for (s16 z = 0; z < shape::STEPS; z++)
					if (want.has({ x, y, z }) && !built->has({ x, y, z })) {
						left.set({ x, y, z }, true);
						any = true;
					}
		if (any) {
			out.map().setNode(p, n);
			out.map().setShape(p, left);
		}
	});
	return out;
}

} // namespace piece
