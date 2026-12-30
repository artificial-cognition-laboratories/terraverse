// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/mods/sidecar/content_held.h"

#include "src/engine/platform/util/text/base64.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/runtime/mods/sidecar/sidecar.h"
#include <algorithm>
#include <sstream>

namespace sidecar::content {

voxels::Voxels voxelsOf(const std::string &item, const mp::Value &v)
{
	const auto &size = v.at("size").asArray();
	if (size.size() != 3)
		throw Error(item + ": voxels have a size in x, y and z");
	std::array<u16, 3> s;
	for (size_t k = 0; k < 3; k++) {
		const s64 n = size[k].asInt();
		if (n < 1 || n > voxels::Voxels::MAX_SIDE)
			throw Error(item + ": a side of " + std::to_string(n) + " voxels");
		s[k] = (u16)n;
	}
	std::vector<u32> palette;
	for (const mp::Value &c : v.at("palette").asArray())
		palette.push_back((u32)(c.asInt() & 0xFFFFFF));
	// (a byte a cell, in base64: a gun is half a million of them)
	const std::string bytes = base64_decode(v.at("cells").asString());
	std::vector<u8> cells(bytes.begin(), bytes.end());
	const s64 grain = v.at("grain").asInt();
	// where the hands go (sprint 191): { carry, grip, support }, in cells from the grid's corner
	std::optional<voxels::Handles> handles;
	if (const mp::Value &h = v.at("hold"); !h.isNil()) {
		static constexpr const char *CARRIES[] = { "hand", "pistol", "long" };
		const std::string carry = h.at("carry").asString();
		const auto found = std::find(std::begin(CARRIES), std::end(CARRIES), carry);
		if (found == std::end(CARRIES))
			throw Error(item + ": it's carried in the hand, as a pistol or long, not " + carry);
		const auto point = [&](const mp::Value &p) { const auto a = three(item, p); return v3f(a[0], a[1], a[2]); };
		handles = voxels::Handles{ .carry = (voxels::Carry)(found - std::begin(CARRIES)), .grip = point(h.at("grip")),
				.support = h.at("support").isNil() ? std::nullopt : std::optional<v3f>(point(h.at("support"))),
				.sight = h.at("sight").isNil() ? std::nullopt : std::optional((float)h.at("sight").asNumber()) };
	}
	try {
		return voxels::Voxels::make(s, std::move(palette), std::move(cells), (voxels::Grain)(u8)std::clamp<s64>(grain, 0, 255), handles);
	} catch (const voxels::Error &e) {
		throw Error(item + ": its voxels: " + e.what());
	}
}

std::vector<worn::Piece> fittedOf(const std::string &item, const mp::Value &v)
{
	std::vector<worn::Piece> out;
	for (const mp::Value &p : v.asArray()) {
		const s64 bone = p.at("bone").asInt();
		if (bone < 0 || bone >= (s64)worn::BONES.size())
			throw Error(item + ": a piece on bone " + std::to_string(bone));
		const std::array<float, 3> at = three(item, p.at("at"));
		out.push_back({ .bone = (u8)bone, .at = v3f(at[0], at[1], at[2]), .voxels = voxelsOf(item, p.at("voxels")) });
		if (const mp::Value &under = p.at("under"); !under.isNil())
			out.back().under = (u32)under.asInt();
	}
	return out;
}

std::vector<moving::Piece> movingOf(const std::string &item, const mp::Value &v)
{
	std::vector<moving::Piece> out;
	for (const mp::Value &p : v.asArray()) {
		const s64 part = p.at("part").asInt();
		if (part < 0 || part >= (s64)arms::works::Part::Count)
			throw Error(item + ": a moving part " + std::to_string(part));
		const auto point = [&](const char *field) { const auto a = three(item, p.at(field)); return v3f(a[0], a[1], a[2]); };
		out.push_back({ .part = (arms::works::Part)part, .at = point("at"), .by = point("by"), .about = point("about"), .turn = point("turn"),
				.voxels = voxelsOf(item, p.at("voxels")) });
	}
	return out;
}

std::array<float, 3> three(const std::string &item, const mp::Value &v)
{
	const auto &a = v.asArray();
	if (a.size() != 3)
		throw Error(item + ": a point has x, y and z");
	return { (float)a[0].asNumber(), (float)a[1].asNumber(), (float)a[2].asNumber() };
}

std::optional<std::string> nameOr(const mp::Value &v)
{
	return v.isNil() ? std::nullopt : std::optional(v.asString());
}

std::string serialized(const voxels::Voxels &v)
{
	std::ostringstream os(std::ios::binary);
	v.serialize(os);
	return os.str();
}

} // namespace sidecar::content
