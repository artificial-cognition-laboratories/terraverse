// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/tools/modes.h"

#include "src/client/app/shell/host/ui.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"

namespace tools {

namespace {
// A cutting tool's modes (the UI value "cut"): whole blocks (null), then each form in each of its sizes.
std::vector<Json::Value> cuts(const Json::Value &cut);
} // namespace

bool Modes::step(s32 dir)
{
	const std::optional<List> l = list();
	if (!l)
		return false;
	if (dir == 0)
		return true;
	const size_t n = l->payloads.size();
	ask(*l, dir < 0 ? (l->chosen + 1) % n : (l->chosen + n - 1) % n);
	return true;
}

bool Modes::pick(size_t index)
{
	const std::optional<List> l = list();
	if (!l || index >= l->payloads.size())
		return false;
	ask(*l, index);
	return true;
}

std::optional<Modes::List> Modes::list() const
{
	LocalPlayer *player = m_opts.client->getEnv().getLocalPlayer();
	if (!player)
		return std::nullopt;
	ItemStack selected, hand;
	const std::string &held = player->getWieldedItem(&selected, &hand).name;
	// a cutting tool: the server lists every tool it cuts with by item
	const Json::Value &cut = m_opts.ui.get("cut");
	if (!cut.isObject() || !cut["tools"].isMember(held))
		return std::nullopt;
	List l{ "cut.choose", cuts(cut), 0 };
	for (size_t i = 0; i < l.payloads.size(); i++)
		if (l.payloads[i] == cut["chosen"])
			l.chosen = i;
	return l;
}

void Modes::ask(const List &list, size_t index)
{
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	m_opts.client->sendUiEvent(list.event, Json::writeString(writer, list.payloads[index]));
}

namespace {
std::vector<Json::Value> cuts(const Json::Value &cut)
{
	std::vector<Json::Value> out{ Json::Value() };
	for (const Json::Value &f : cut["forms"])
		for (const Json::Value &s : f["sizes"]) {
			Json::Value p;
			p["form"] = f["id"];
			p["size"] = s["id"];
			out.push_back(p);
		}
	return out;
}
} // namespace

} // namespace tools
