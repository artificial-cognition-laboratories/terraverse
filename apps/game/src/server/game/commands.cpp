// Terraverse: the engine's own chat commands (sprint 119). See commands.h.
#include "src/server/game/commands.h"

#include "src/server/players/player_sao.h"
#include "src/shared/game/objects/remoteplayer.h"
#include "src/server/app/server.h"
#include "src/server/world/terra.h"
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
	const std::vector<std::string> bodies = terraBodyIds(server);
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
	const std::string why = terraTravel(server, player, w[0], near);
	if (!why.empty())
		throw std::invalid_argument(why);
	return "travelling to " + w[0];
}

} // namespace

const std::vector<EngineCommand> &engineCommands()
{
	static const std::vector<EngineCommand> commands = {
		{ "travel", "<body> [<latitude> <longitude>]",
			"Go to another body of the world (degrees; its equator when no place is given)",
			"core:server", travelCommand },
	};
	return commands;
}
