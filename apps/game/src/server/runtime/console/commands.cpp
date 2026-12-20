// Terraverse: the engine's own chat commands (sprint 119). See commands.h.
#include "src/server/runtime/console/commands.h"
#include "src/server/runtime/planet/travel.h"

#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/server/server.h"
#include "src/engine/runtime/state/terra.h"
#include "src/server/runtime/players/mode.h"
#include "src/engine/runtime/game/plant/plant.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/system/log.h"
#include <cmath>
#include <cstdio>
#include <sstream>
#include <stdexcept>

namespace {

// Where they stand; a console has nowhere to stand.
v3f standing(RemotePlayer *player)
{
	PlayerSAO *sao = player ? player->getPlayerSAO() : nullptr;
	if (!sao)
		throw std::invalid_argument("you're not in the world");
	return sao->getBasePosition() / BS;
}

std::vector<std::string> words(const std::string &args)
{
	std::istringstream in(args);
	std::vector<std::string> out;
	for (std::string w; in >> w;)
		out.push_back(w);
	return out;
}

// A number typed, or what it should have been.
double number(const std::string &word, const char *what)
{
	char *end = nullptr;
	const double v = std::strtod(word.c_str(), &end);
	if (word.empty() || *end != '\0' || !std::isfinite(v))
		throw std::invalid_argument(std::string(what) + " is a number, not " + word);
	return v;
}

// /travel: to another body, behind the travel screen. An admin's, as teleporting is: getting
// between bodies in play is flight's, not a command's.
std::string travelCommand(Server *server, RemotePlayer *player, const std::string &args)
{
	standing(player);
	const std::vector<std::string> bodies = terraBodyIds(server->world());
	if (bodies.size() < 2)
		throw std::invalid_argument("this world has no other bodies");
	const std::vector<std::string> w = words(args);
	if (w.empty() || w.size() == 2 || w.size() > 3) {
		std::string list;
		for (const std::string &b : bodies)
			list += (list.empty() ? "" : ", ") + b;
		throw std::invalid_argument("travel to one of: " + list);
	}
	std::optional<std::pair<double, double>> near;
	if (w.size() == 3) {
		const double lat = number(w[1], "a latitude"), lon = number(w[2], "a longitude");
		if (std::fabs(lat) > 90)
			throw std::invalid_argument("a latitude is from −90 to 90 degrees");
		near = std::pair{ lat, lon };
	}
	const std::string why = travel::to(*server, player, w[0], near);
	if (!why.empty())
		throw std::invalid_argument(why);
	return "travelling to " + w[0];
}

// /creative, /survival: their own mode (sprint 171). Anyone may play survival; creative, in a world that
// isn't, is a builder's or an admin's.
std::string modeCommand(Server *server, RemotePlayer *player, mode::Mode to)
{
	standing(player);
	PlayerSAO &sao = *player->getPlayerSAO();
	const char *name = to == mode::Mode::Creative ? "creative" : "survival";
	if (mode::of(sao) == to)
		return std::string("you're already in ") + name;
	if (to == mode::Mode::Creative && !mode::mayCreate(server, player->getName()))
		throw std::invalid_argument("this world is survival: only a builder or an admin may play creative");
	mode::set(server, sao, to);
	actionstream << player->getName() << " plays " << name << std::endl;
	return std::string("you're in ") + name;
}

// /plant: one of the world's species grown a few steps ahead, on the ground there (sprint 176: an admin's, to try one)
std::string plantCommand(Server *server, RemotePlayer *player, const std::string &args)
{
	const v3f at = standing(player);
	const std::vector<std::string> w = words(args);
	if (w.size() != 1)
		throw std::invalid_argument("plant one of the world's species: /plant flora:<name>");
	const float yaw = player->getPlayerSAO()->getRotation().Y * M_PI / 180;
	const v3s16 ahead(std::floor(at.X - 3 * std::sin(yaw) + 0.5f), std::floor(at.Y + 0.5f), std::floor(at.Z + 3 * std::cos(yaw) + 0.5f));
	const std::optional<v3s16> foot = plant::groundUnder(server->world(), ahead + v3s16(0, 6, 0), 18);
	if (!foot)
		throw std::invalid_argument("there's no ground a few steps ahead to plant on");
	return plant::grow(server->world(), *foot, w[0]);
}

} // namespace

const std::vector<EngineCommand> &engineCommands()
{
	static const std::vector<EngineCommand> commands = {
		{ "travel", "<body> [<latitude> <longitude>]",
			"Go to another body of the world (degrees; its equator when no place is given)",
			"core:server", travelCommand },
		{ "plant", "<species>", "Grow one of the world's plant species a few steps ahead (flora:<name>), as the land there grows it",
			"core:server", plantCommand },
		{ "creative", "", "Play creative: fly, take anything from the catalogue, dig at once, never hurt", nullptr,
			[](Server *s, RemotePlayer *p, const std::string &) { return modeCommand(s, p, mode::Mode::Creative); } },
		{ "survival", "", "Play survival: walk, gather, be hurt", nullptr,
			[](Server *s, RemotePlayer *p, const std::string &) { return modeCommand(s, p, mode::Mode::Survival); } },
	};
	return commands;
}
