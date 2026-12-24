#include "src/server/runtime/mods/modapi/prompts.h"

#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/server.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/server/runtime/mods/modapi/blocks.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include <cmath>
#include <json/json.h>

namespace modapi {

namespace {
constexpr float REACH = 3.5f; // m from the eyes to what they look at
}

Prompts::Prompts(Opts o) :
	m_server(o.server),
	m_outbox(o.outbox),
	m_blocks(o.blocks)
{}

sidecar::Entries Prompts::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [id, world, x0, y0, z0, x1, y1, z1, text, cost, hold]: blocks, inclusive
		{ Call::PromptSet, [this](const Args &a) {
			const v3s16 lo = m_blocks.on(a.string(1), floatToInt(a.vec(2), 1));
			const v3s16 hi = m_blocks.on(a.string(1), floatToInt(a.vec(5), 1));
			Prompt p;
			p.box = aabb3f(intToFloat(lo, BS) - v3f(BS / 2), intToFloat(hi, BS) + v3f(BS / 2));
			p.box.repair();
			p.text = a.string(8);
			p.cost = a.string(9);
			p.hold = (float)std::clamp(a.number(10), 0.0, 30.0);
			if (p.text.empty())
				throw Refusal("ARGUMENT_INVALID", "a prompt says what it does");
			m_prompts.insert_or_assign(a.integer(0), std::move(p));
			return answers::none();
		} },
		{ Call::PromptRemove, [this](const Args &a) {
			m_prompts.erase(a.integer(0));
			return answers::none();
		} },
	};
}

void Prompts::step(float dt)
{
	for (RemotePlayer *player : m_server.getEnv().getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao)
			continue;
		Looking &l = m_looking[player->getName()];
		const std::optional<s64> at = lookedAt(*sao);
		if (at != l.at) {
			l.at = at;
			l.held = -1; // (looked away: let go)
		}
		if (l.held >= 0 && l.at) {
			l.held += dt;
			if (l.held >= m_prompts.at(*l.at).hold) {
				const s64 id = *l.at;
				const std::string name = player->getName();
				m_outbox.post(sidecar::Event::PromptUsed, 2, [&](sidecar::mp::Writer &w) {
					w.integer(id);
					w.string(name);
				});
				l.held = -1;
			}
		}
		show(*sao, l);
	}
}

bool Prompts::pressed(PlayerSAO &who)
{
	Looking &l = m_looking[who.getPlayer()->getName()];
	// what they look at now, not at the last step: F pressed as they turn to it, or in the step it was made
	const std::optional<s64> at = lookedAt(who);
	if (at != l.at) {
		l.at = at;
		l.held = -1;
	}
	if (l.at && l.held < 0)
		l.held = 0; // (a hold of 0 comes due at the next step)
	return l.at.has_value();
}

void Prompts::reset()
{
	m_prompts.clear();
	for (auto &[name, l] : m_looking)
		l = Looking{ .at = std::nullopt, .held = -1, .sent = l.sent };
}

std::optional<s64> Prompts::lookedAt(PlayerSAO &who) const
{
	if (m_prompts.empty())
		return std::nullopt;
	const v3f eye = who.getEyePosition();
	const core::line3d<f32> look(eye, eye + interact::lookDir(&who) * (REACH * BS));
	std::optional<s64> best;
	float nearest = 1e9f;
	for (const auto &[id, p] : m_prompts) {
		if (!p.box.intersectsWithLine(look))
			continue;
		const float d = p.box.getCenter().getDistanceFrom(eye);
		if (d < nearest) {
			nearest = d;
			best = id;
		}
	}
	return best;
}

void Prompts::show(PlayerSAO &who, Looking &l)
{
	// what's sent: the prompt and how far into its hold, in tenths, only when that changes
	const Prompt *p = l.at ? &m_prompts.at(*l.at) : nullptr;
	const float progress = !p ? -2 : l.held < 0 ? -1 : std::floor(10 * std::min(1.0f, p->hold > 0 ? l.held / p->hold : 1.0f));
	if (progress == l.sent)
		return;
	l.sent = progress;
	std::string json = "null";
	if (p) {
		Json::Value v;
		v["text"] = p->text;
		v["cost"] = p->cost;
		v["hold"] = p->hold;
		v["progress"] = progress < 0 ? 0 : progress / 10;
		Json::StreamWriterBuilder b;
		b["indentation"] = "";
		json = Json::writeString(b, v);
	}
	m_server.setUi(who.getPlayer(), "prompt", json);
}

} // namespace modapi
