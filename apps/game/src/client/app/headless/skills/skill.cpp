// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/skill.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace headless::skills {

Args::Args(const Json::Value &args) : m_args(args.isNull() ? Json::Value(Json::objectValue) : args)
{
	if (!m_args.isObject())
		throw Refusal{ "bad_args", "its args are an object, by name" };
}

std::optional<float> Args::number(const char *name, float low, float high)
{
	m_asked.emplace_back(name);
	if (!has(name))
		return std::nullopt;
	const Json::Value &v = m_args[name];
	if (!v.isNumeric() || !std::isfinite(v.asFloat()) || v.asFloat() < low || v.asFloat() > high) {
		char said[160];
		std::snprintf(said, sizeof(said), "%s is a number from %g to %g", name, low, high);
		throw Refusal{ "bad_args", said };
	}
	return v.asFloat();
}

std::optional<std::string> Args::text(const char *name)
{
	m_asked.emplace_back(name);
	if (!has(name))
		return std::nullopt;
	if (!m_args[name].isString() || m_args[name].asString().empty())
		throw Refusal{ "bad_args", std::string(name) + " is text" };
	return m_args[name].asString();
}

std::optional<bool> Args::flag(const char *name)
{
	m_asked.emplace_back(name);
	if (!has(name))
		return std::nullopt;
	if (!m_args[name].isBool())
		throw Refusal{ "bad_args", std::string(name) + " is true or false" };
	return m_args[name].asBool();
}

std::vector<std::string> Args::texts(const char *name)
{
	m_asked.emplace_back(name);
	std::vector<std::string> out;
	if (!has(name))
		return out;
	const Json::Value &v = m_args[name];
	if (!v.isArray() || !std::all_of(v.begin(), v.end(), [](const Json::Value &t) { return t.isString(); }))
		throw Refusal{ "bad_args", std::string(name) + " is a list of words" };
	for (const Json::Value &t : v)
		out.push_back(t.asString());
	return out;
}

std::optional<Args::At> Args::at(const char *name, bool flat)
{
	m_asked.emplace_back(name);
	if (!has(name))
		return std::nullopt;
	const Json::Value &v = m_args[name];
	bool is = v.isArray() && (v.size() == 3 || (flat && v.size() == 2));
	for (Json::ArrayIndex i = 0; is && i < v.size(); i++)
		is = v[i].isNumeric() && std::abs(v[i].asDouble()) < 32000;
	if (!is)
		throw Refusal{ "bad_args", std::string(name) + " is a place: [x, y, z] in metres, x east, y north, z up" + (flat ? " (or [x, y], at any height)" : "") };
	const bool high = v.size() == 3;
	return At{ place::heard(v3f(v[0].asFloat(), v[1].asFloat(), high ? v[2].asFloat() : 0)), high };
}

void Args::done() const
{
	for (const std::string &name : m_args.getMemberNames())
		if (std::find(m_asked.begin(), m_asked.end(), name) == m_asked.end()) {
			std::string takes;
			for (const std::string &a : m_asked)
				takes += (takes.empty() ? "" : ", ") + a;
			throw Refusal{ "bad_args", "it takes no " + name + (takes.empty() ? ", nor anything else" : ": it takes " + takes) };
		}
}

namespace {

class Answered : public Skill
{
public:
	explicit Answered(Json::Value answer) : m_answer(std::move(answer)) {}
	Stepped step(const Now &) override { return finished(std::move(m_answer)); }

private:
	Json::Value m_answer;
};

} // namespace

std::unique_ptr<Skill> answered(Json::Value answer) { return std::make_unique<Answered>(std::move(answer)); }

std::string wayTo(const v3f &from, const v3f &to)
{
	static const char *const WAYS[] = { "north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west" };
	const v3f d = to - from;
	const float flat = std::hypot(d.X, d.Z);
	std::string way;
	if (flat > 0.7f)
		way = WAYS[(int)std::lround(std::atan2(d.X, d.Z) / (std::numbers::pi_v<float> / 4) + 8) % 8];
	if (std::abs(d.Y) > 1.5f && std::abs(d.Y) > flat * 0.2f)
		way += std::string(way.empty() ? "" : ", ") + (d.Y > 0 ? "up" : "down");
	return way.empty() ? "here" : way;
}

} // namespace headless::skills
