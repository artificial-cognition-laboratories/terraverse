// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/charges.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include <algorithm>
#include <fstream>
#include <json/json.h>
#include <sstream>

namespace arms {

Charges::Placed Charges::read(const std::string &file)
{
	Placed out;
	std::ifstream in(file);
	if (!in.good())
		return out;
	Json::Value root;
	std::string errors;
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &root, &errors) || !root.isArray())
		throw BaseException("arms: " + file + " isn't the charges written there: " + errors);
	for (const Json::Value &c : root) {
		if (!c.isArray() || c.size() != 4 || !c[0].isInt() || !c[1].isInt() || !c[2].isInt() || !c[3].isString())
			throw BaseException("arms: " + file + ": a charge is [x, y, z, who placed it]");
		out[v3s16(c[0].asInt(), c[1].asInt(), c[2].asInt())] = c[3].asString();
	}
	return out;
}

void Charges::placed(v3s16 p, const std::string &who)
{
	o.placed[p] = who;
	save();
}

void Charges::forget(v3s16 p)
{
	if (o.placed.erase(p))
		save();
}

std::vector<v3s16> Charges::of(const std::string &who, v3f near, float range) const
{
	std::vector<v3s16> out;
	for (const auto &[p, by] : o.placed)
		if (by == who && (v3f::from(p) - near).getLength() <= range)
			out.push_back(p);
	std::sort(out.begin(), out.end(), [&](v3s16 a, v3s16 b) { return (v3f::from(a) - near).getLengthSQ() < (v3f::from(b) - near).getLengthSQ(); });
	return out;
}

void Charges::save() const
{
	Json::Value root(Json::arrayValue);
	for (const auto &[p, by] : o.placed) {
		Json::Value c(Json::arrayValue);
		c.append(p.X);
		c.append(p.Y);
		c.append(p.Z);
		c.append(by);
		root.append(c);
	}
	Json::StreamWriterBuilder w;
	w["indentation"] = "";
	std::ostringstream os;
	os << Json::writeString(w, root);
	if (!fs::safeWriteToFile(o.file, os.str()))
		throw BaseException("arms: couldn't write " + o.file);
}

} // namespace arms
