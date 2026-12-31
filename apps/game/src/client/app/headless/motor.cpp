// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/motor.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace headless {

namespace {

// One component a control takes.
struct Output
{
	const char *name;
	const char *unit;
	const char *control; // the interface: "interface" is a macro in Windows headers
	float low, high;
};

struct Control
{
	const char *channel;
	const char *frame; // whose axes, or "" for none
	std::vector<Output> outputs;
	std::vector<const char *> joints; // the frame each component moves, or null: the view's yaw turns the whole body, no joint
	bool keeps = false;               // it lapses to nothing: the last said stays so (a target, not a push)
};

// The names /items' lists go by, in Things' order.
std::vector<std::string> listNames()
{
	std::vector<std::string> out;
	for (size_t i = 0; i < size_t(Things::List::COUNT); i++)
		out.push_back(Things::nameOf(Things::List(i)));
	return out;
}

constexpr float DEG = 57.29578f;
constexpr float LISTS = (float)Things::List::COUNT, SLOTS = 255;
// How far off its way a skill's body still walks as it turns, degrees.
constexpr float FACING = 52;

Output switched(const char *name) { return { name, "bool", "switch", 0, 1 }; }

// The table every decision reads: the manifest, accepting, and the doing.
const std::vector<Control> &controls()
{
	static const std::vector<Control> table = {
		{ "/legs", "base", { switched("forward"), switched("back"), switched("left"), switched("right"),
			switched("jump"), switched("crouch"), switched("sprint") }, {} },
		{ "/look", "", { { "yaw", "rad/s", "velocity", -Motor::TURN, Motor::TURN },
			{ "pitch", "rad/s", "velocity", -Motor::TURN, Motor::TURN } }, { nullptr, "head" } },
		{ "/hands", "", { switched("dig"), switched("place"), switched("use"), switched("reload") }, {} },
		{ "/hold", "", { { "slot", "count", "position", 0, 8 } }, {}, /* keeps */ true },
		// a slot of -1: wherever there's room; a count of 0: all of it
		{ "/items", "", { { "from", "category", "choice", 0, LISTS - 1 }, { "from.slot", "count", "position", 0, SLOTS }, { "to", "category", "choice", 0, LISTS - 1 },
			{ "to.slot", "count", "position", -1, SLOTS }, { "count", "count", "position", 0, 65535 } }, {}, /* keeps */ true },
	};
	return table;
}

const Control *find(const std::string &channel)
{
	for (const Control &c : controls())
		if (channel == c.channel)
			return &c;
	return nullptr;
}

float clamped(const Output &o, float v)
{
	if (!std::isfinite(v))
		return 0;
	if (std::string(o.control) == "switch")
		return v >= 0.5f ? 1 : 0;
	const bool whole = std::string(o.unit) == "count" || std::string(o.unit) == "category";
	return std::clamp(whole ? std::round(v) : v, o.low, o.high);
}

} // namespace

Json::Value Motor::declared(bool muscles)
{
	Json::Value list(Json::arrayValue);
	for (const Control &c : muscles ? controls() : std::vector<Control>{}) {
		Json::Value control;
		control["channel"] = c.channel;
		control["kind"] = "vector";
		if (*c.frame)
			control["frame"] = c.frame;
		control["lapse"]["kind"] = c.keeps ? "keep" : "release";
		if (!c.keeps)
			control["lapse"]["after"] = HOLD;
		control["rate"] = 20;
		for (size_t i = 0; i < c.outputs.size(); i++) {
			const Output &o = c.outputs[i];
			Json::Value item;
			item["name"] = o.name;
			item["unit"] = o.unit;
			item["interface"] = o.control;
			item["range"].append(o.low);
			item["range"].append(o.high);
			if (std::string(o.unit) == "category")
				for (const std::string &name : listNames())
					item["categories"].append(name);
			if (i < c.joints.size() && c.joints[i])
				item["joint"] = c.joints[i];
			control["components"].append(item);
		}
		list.append(control);
	}
	// a line said in the world's chat: taken whole, never held (Headless::heard sends it)
	Json::Value say;
	say["channel"] = "/say";
	say["kind"] = "text";
	list.append(say);
	return list;
}

std::optional<std::string> Motor::accept(const std::string &channel, unsigned long long seq,
		const std::vector<float> &values, unsigned long long now)
{
	const Control *c = find(channel);
	if (!c)
		return "there's no control on " + channel;
	if (values.size() != c->outputs.size())
		return channel + " takes " + std::to_string(c->outputs.size()) + " values, not " + std::to_string(values.size());
	std::vector<float> applied(values.size());
	for (size_t i = 0; i < values.size(); i++)
		applied[i] = clamped(c->outputs[i], values[i]);
	m_held[channel] = Held{ applied, seq, now + HOLD, false };
	return std::nullopt;
}

Motor::Step Motor::step(float dtime, unsigned long long now, const Driven &driven)
{
	Step out;
	auto held = [&](const char *channel) -> const std::vector<float> * {
		auto it = m_held.find(channel);
		if (it == m_held.end())
			return nullptr;
		if (now > it->second.until) {
			m_held.erase(it); // lapsed: let go
			return nullptr;
		}
		if (!it->second.answered) {
			out.applied.push_back({ channel, it->second.seq, it->second.values });
			it->second.answered = true;
		}
		return &it->second.values;
	};

	// a command that's done once, as it comes: taken, not held
	auto once = [&](const char *channel) -> std::optional<Held> {
		auto it = m_held.find(channel);
		if (it == m_held.end())
			return std::nullopt;
		const Held taken = std::move(it->second);
		m_held.erase(it);
		out.applied.push_back({ channel, taken.seq, taken.values });
		return taken;
	};
	if (const std::optional<Held> hold = once("/hold")) {
		out.slot = (int)hold->values[0];
		out.slot_seq = hold->seq;
	}
	if (const std::optional<Held> items = once("/items")) {
		const std::vector<float> &v = items->values;
		out.move = Things::Move{ .from = Things::List((int)v[0]), .to = Things::List((int)v[2]), .from_slot = (int)v[1], .to_slot = (int)v[3], .count = (int)v[4] };
		out.move_seq = items->seq;
	}

	const std::vector<float> *legs = held("/legs"), *look = held("/look"), *hands = held("/hands");
	if (look) {
		// flu: a turn about z (up) + is to the left, about y (left) + tips the nose down; the
		// engine keeps yaw + left and pitch + down, so both carry straight over
		m_yaw += (*look)[0] * DEG * dtime;
		m_pitch = std::clamp(m_pitch + (*look)[1] * DEG * dtime, -90.0f, 90.0f);
	}
	auto on = [](const std::vector<float> *v, size_t i) { return v && (*v)[i] >= 0.5f; };
	out.hands = driven.hands ? *driven.hands : Hands::Pressed{ .dig = on(hands, 0), .place = on(hands, 1), .use = on(hands, 2), .reload = on(hands, 3) };
	if (driven.keys) {
		const navigate::Keys &keys = *driven.keys;
		const float most = TURN * DEG * dtime, off = std::remainder(keys.yaw * DEG - m_yaw, 360.0f);
		m_yaw += std::clamp(off, -most, most);
		m_pitch = std::clamp(m_pitch + std::clamp(keys.pitch * DEG - m_pitch, -most, most), -90.0f, 90.0f);
		const bool faces = std::abs(off) < FACING; // (turned well off its way, it turns before it goes)
		out.control = PlayerControl(faces && keys.ahead ? 1.0f : 0.0f, faces && keys.back ? 1.0f : 0.0f, 0.0f, 0.0f,
			/* jump */ keys.jump, /* aux1, sprinting */ faces && keys.ahead && keys.run, /* sneak */ keys.crouch, /* zoom */ false,
			out.hands.dig, out.hands.place, m_pitch, m_yaw);
		out.used = keys.use;
	} else {
		out.control = PlayerControl(
			on(legs, 0) ? 1.0f : 0.0f, on(legs, 1) ? 1.0f : 0.0f, on(legs, 2) ? 1.0f : 0.0f, on(legs, 3) ? 1.0f : 0.0f,
			/* jump */ on(legs, 4), /* aux1, sprinting */ on(legs, 6), /* sneak, crouched */ on(legs, 5),
			/* zoom */ false, out.hands.dig, out.hands.place, m_pitch, m_yaw);
	}
	out.control.setMovementFromKeys();
	out.jumps = out.control.jump && !m_jumping;
	out.crouches = out.control.sneak && !m_crouching;
	m_jumping = out.control.jump;
	m_crouching = out.control.sneak;
	return out;
}

void Motor::face(float yaw, float pitch)
{
	m_yaw = yaw;
	m_pitch = pitch;
}

} // namespace headless
