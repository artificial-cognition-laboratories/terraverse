#include "src/server/runtime/mods/modapi/game.h"

#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/server.h"
#include "src/server/runtime/console/command_book.h"
#include "src/engine/platform/chat/chatmessage.h"
#include "src/engine/platform/util/text/string.h"

namespace modapi {

namespace {
// [[path, description, usage, permission, [[arg, type, optional, options, description, suggest], …]], …]
std::vector<CommandBook::ModCommand> commandsOf(const sidecar::mp::Value &set);
}

Game::Game(Opts o) :
	m_server(o.server)
{}

sidecar::Entries Game::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	namespace answers = sidecar::answers;
	return {
		{ Call::GameAnnounce, [this](const Args &a) {
			m_server.announce(a.string(0));
			return answers::none();
		} },
		// each line typed under one goes to the next window (CommandBook::run)
		{ Call::CommandsSet, [this](const Args &a) {
			m_server.commands().setMods(commandsOf(a.at(0)));
			return answers::none();
		} },
	};
}

namespace {

std::vector<CommandBook::ModCommand> commandsOf(const sidecar::mp::Value &set)
{
	using sidecar::mp::Error;
	using sidecar::mp::Value;
	std::vector<CommandBook::ModCommand> commands;
	for (const Value &c : set.asArray()) {
		const auto &parts = c.asArray();
		if (parts.size() != 5)
			throw Error("a command is [path, description, usage, permission, args]");
		CommandBook::ModCommand command{ parts[0].asString(), parts[1].asString(), parts[2].asString(),
				parts[3].asString(), {} };
		for (const Value &a : parts[4].asArray()) {
			const auto &fields = a.asArray();
			if (fields.size() != 6)
				throw Error("a command's argument is [name, type, optional, options, description, suggest]");
			CommandBook::ModCommand::Arg made{ fields[0].asString(), fields[1].asString(), fields[2].asBool(), {},
					fields[4].asString(), {} };
			for (const Value &o : fields[3].asArray())
				made.options.push_back(o.asString());
			for (const Value &o : fields[5].asArray()) {
				const auto &pair = o.asArray();
				if (pair.size() != 2)
					throw Error("a suggestion is [value, description]");
				made.suggest.emplace_back(pair[0].asString(), pair[1].asString());
			}
			command.args.push_back(std::move(made));
		}
		commands.push_back(std::move(command));
	}
	return commands;
}

} // namespace

} // namespace modapi
