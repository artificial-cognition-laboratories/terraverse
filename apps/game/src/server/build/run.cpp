// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The dedicated server's start and its loop (were main.cpp's run_dedicated_server and server.cpp's
// dedicated_server_loop), and the world database's tools it runs instead when asked (--migrate,
// --recompress). TEMP(2026-12-19): moved as they were; they become Server::boot and Server::run as
// the server's concerns leave the god class.
#include "src/engine/platform/system/debug.h"
#include "src/server/build/run.h"
#include "src/server/build/vacancy.h"

#include "src/server/server.h"
#include "src/server/platform/network/serverlist.h"
#include "src/server/runtime/console/terminal_chat_console.h"
#include "src/server/platform/online/local.h"
#include "src/server/runtime/mods/sidecar/ops.h"
#include "src/server/build/gameparams.h"
#include "src/engine/platform/base/serialization.h"
#include "src/engine/platform/base/version.h"
#include "src/engine/platform/chat/chat_interface.h"
#include "src/engine/runtime/state/objects/player.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/platform/network/networkexceptions.h"
#include "src/engine/platform/network/socket.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/gettext.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/platform/system/profiler.h"
#include "src/engine/platform/util/data/serialize.h"
#include "src/engine/platform/system/realtime.h"
#include "src/engine/build/keep/database/database.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/servermap.h"
#include <csignal>
#include <optional>

namespace server {

namespace {
void loop(Server &server, volatile std::sig_atomic_t &kill, std::optional<Vacancy> vacancy);
bool migrate_map_database(const GameParams &game_params, const Settings &cmd_args);
bool recompress_map_database(const GameParams &game_params, const Settings &cmd_args);
} // namespace

int runDedicated(const GameParams &game_params, const Settings &cmd_args)
{
	int exit = 0; // sidecar::EXIT_RESTART when its mods changed, for whoever started it to start it again
	verbosestream << _("Using world path") << " ["
	              << game_params.world_path << "]" << std::endl;
	verbosestream << _("Using gameid") << " ["
	              << game_params.game_spec.id << "]" << std::endl;

	// Database migration/compression
	if (cmd_args.exists("migrate"))
		return migrate_map_database(game_params, cmd_args) ? 0 : 1;

	if (cmd_args.exists("migrate-players"))
		return ServerEnvironment::migratePlayersDatabase(game_params.world_path, cmd_args, g_settings->getU16("sqlite_synchronous")) ? 0 : 1;

	if (cmd_args.getFlag("recompress"))
		return recompress_map_database(game_params, cmd_args) ? 0 : 1;

	// Terraverse: a server terra started for this machine admits by its run's secret
	const std::optional<online::LocalRun> local = online::LocalRun::fromEnvironment();
	if (local && !local->owner.empty())
		g_settings->set("name", local->owner); // its owner, its admin (server.cpp: m_access)

	const std::optional<Vacancy> vacancy = cmd_args.exists("close-when-empty")
			? std::optional(Vacancy({ .limit = cmd_args.getFloat("close-when-empty", 1, 1e7f) })) : std::nullopt;

	// Bind address
	std::string bind_str = g_settings->get("bind_address");
	Address bind_addr(0, 0, 0, 0, game_params.socket_port);

	if (g_settings->getBool("ipv6_server"))
		bind_addr.setAddress(static_cast<IPv6AddressBytes*>(nullptr));
	try {
		bind_addr.Resolve(bind_str.c_str());
	} catch (const ResolveError &e) {
		warningstream << "Resolving bind address \"" << bind_str
			<< "\" failed: " << e.what()
			<< " -- Listening on all addresses." << std::endl;
	}
	if (bind_addr.isIPv6() && !g_settings->getBool("enable_ipv6")) {
		errorstream << "Unable to listen on "
		            << bind_addr.serializeString()
		            << " because IPv6 is disabled" << std::endl;
		return 1;
	}

	if (cmd_args.exists("terminal")) {
#if USE_CURSES
		std::string admin_nick = g_settings->get("name");

		if (!is_valid_player_name(admin_nick)) {
			if (admin_nick.empty()) {
				errorstream << "No name given for admin. "
					<< "Please check your configuration that it "
					<< "contains a 'name = ...' for your main admin account."
					<< std::endl;
			} else {
				errorstream << "Name for admin '"
					<< admin_nick << "' is not valid. "
					<< "Please check that it only contains allowed characters "
					<< "and that it is at most 20 characters long. "
					<< "Valid characters are: " << PLAYERNAME_ALLOWED_CHARS_USER_EXPL
					<< std::endl;
			}
			return 1;
		}
		ChatInterface iface;
		volatile auto &kill = *porting::signal_handler_killstatus();

		try {
			Server server(game_params.world_path, game_params.game_spec,
					false, UDPSocket::Create(bind_addr), true, &iface);
			server.setServerFolder(game_params.server_folder);
			if (local)
				server.setGate(local->gate(g_version_hash));

			g_term_console.setup(&iface, &kill, admin_nick);

			g_term_console.start();
			// (a failed assertion gives the terminal back before it aborts)
			set_before_abort([] { g_term_console.stopAndWaitforThread(); });

			server.start();
			// Run server
			loop(server, kill, vacancy);
			// Terraverse: its mods' content changed; whoever started it starts it again
			if (server.restartForMods())
				exit = sidecar::EXIT_RESTART;
		} catch (const ModError &e) {
			g_term_console.stopAndWaitforThread();
			errorstream << "ModError: " << e.what() << std::endl;
			return 1;
		} catch (const ServerError &e) {
			g_term_console.stopAndWaitforThread();
			errorstream << "ServerError: " << e.what() << std::endl;
			return 1;
		} catch (const SocketException &e) {
			g_term_console.stopAndWaitforThread();
			errorstream << "SocketException: " << e.what() << std::endl;
			return 1;
		}

		// Tell the console to stop, and wait for it to finish,
		// only then leave context and free iface
		g_term_console.stop();
		g_term_console.wait();

		g_term_console.clearKillStatus();
	} else {
#else
		errorstream << "Cmd arg --terminal passed, but "
			<< "compiled without ncurses. Ignoring." << std::endl;
	} {
#endif
		try {
			// Create server
			Server server(game_params.world_path, game_params.game_spec, false,
					UDPSocket::Create(bind_addr), true);
			server.setServerFolder(game_params.server_folder);
			if (local)
				server.setGate(local->gate(g_version_hash));
			server.start();

			// Run server
			volatile auto &kill = *porting::signal_handler_killstatus();
			loop(server, kill, vacancy);
			// Terraverse: its mods' content changed; whoever started it starts it again
			if (server.restartForMods())
				exit = sidecar::EXIT_RESTART;

		} catch (const ModError &e) {
			errorstream << "ModError: " << e.what() << std::endl;
			return 1;
		} catch (const ServerError &e) {
			errorstream << "ServerError: " << e.what() << std::endl;
			return 1;
		} catch (SocketException &e) {
			errorstream << "SocketException: " << e.what() << std::endl;
			return 1;
		}
	}

	return exit;
}

namespace {

void loop(Server &server, volatile std::sig_atomic_t &kill, std::optional<Vacancy> vacancy)
{
	verbosestream<<"dedicated_server_loop()"<<std::endl;

	IntervalLimiter m_profiler_interval;

	constexpr float steplen = 0.05f; // always 50 ms
	const float profiler_print_interval = g_settings->getFloat("profiler_print_interval");

	server.setStepSettings(Server::StepSettings{
			g_settings->getFloat("dedicated_server_step"),
			false
		});

	/*
	 * The dedicated server loop only provides a way to main.cpp to kill the
	 * server externally (bool &kill).
	 */

	for(;;) {
		// This is kind of a hack but can be done like this
		// because server.step() is very light
		sleep_ms((int)(steplen*1000.0f));
		server.step();

		if (server.isShutdownRequested() || kill)
			break;
		if (vacancy && vacancy->step(steplen, server.getEnv().getPlayerCount())) {
			actionstream << "Nobody has been here for a while: closing the world" << std::endl;
			break;
		}

		/*
			Profiler
		*/
		if (profiler_print_interval > 0) {
			if (m_profiler_interval.step(steplen, profiler_print_interval)) {
				infostream << "Profiler:" << std::endl;
				g_profiler->print(infostream);
				g_profiler->clear();
			}
		}
	}

	infostream << "Dedicated server quitting" << std::endl;
#if USE_CURL
	if (g_settings->getBool("server_announce"))
		ServerList::sendAnnounce(ServerList::AA_DELETE,
			server.m_bind_addr.getPort());
#endif

	if (profiler_print_interval > 0) {
		infostream << "Profiler:" << std::endl;
		g_profiler->print(infostream);
		g_profiler->clear();
	}
}

std::string percent(size_t n, size_t total)
{
	if (!total)
		return "0%";
	float v = 100.0f * n / total;
	char buf[10];
	porting::mt_snprintf(buf, sizeof(buf), "%.2f%%", v);
	return buf;
}

bool migrate_map_database(const GameParams &game_params, const Settings &cmd_args)
{
	const std::string migrate_to = cmd_args.get("migrate");
	Settings world_mt;
	std::string world_mt_path = game_params.world_path + DIR_DELIM + "world.mt";
	if (!world_mt.readConfigFile(world_mt_path.c_str())) {
		errorstream << "Cannot read world.mt!" << std::endl;
		return false;
	}

	if (!world_mt.exists("backend")) {
		errorstream << "Please specify the map 'backend' setting in world.mt"
			" (usually this will be sqlite3)." << std::endl;
		return false;
	}

	const std::string backend = world_mt.get("backend");
	if (backend == migrate_to) {
		errorstream << "Cannot migrate: new backend is same"
			<< " as the old one" << std::endl;
		return false;
	}

	actionstream << "Migrating from \"" << backend << "\" to \"" << migrate_to
		<< "\"" << std::endl;

	MapDatabase *old_db = ServerMap::createDatabase(backend, game_params.world_path, world_mt, g_settings->getU16("sqlite_synchronous")),
		*new_db = ServerMap::createDatabase(migrate_to, game_params.world_path, world_mt, g_settings->getU16("sqlite_synchronous"));

	volatile auto &kill = *porting::signal_handler_killstatus();

	std::vector<v3s16> blocks;
	old_db->listAllLoadableBlocks(blocks);

	actionstream << "Will migrate " << blocks.size() << " blocks" << std::endl;

	new_db->beginSave();
	size_t count = 0, sum = 0;
	u64 last_update_time = 0;
	std::string data;
	for (const v3s16 bpos : blocks) {
		if (kill)
			return false;

		data.clear();
		old_db->loadBlock(bpos, &data);
		if (!data.empty()) {
			new_db->saveBlock(bpos, data);
			count++;
			sum += data.size();
		} else {
			errorstream << "Failed to load block " << bpos << ", skipping it." << std::endl;
		}

		if (porting::getTimeS() - last_update_time >= 2) {
			std::cerr << "\rMigrated " << count << " blocks, "
				<< percent(count, blocks.size()) << " completed..." << std::flush;
			new_db->endSave();
			new_db->beginSave();
			last_update_time = porting::getTimeS();
		}
	}
	std::cerr << std::endl;
	new_db->endSave();
	delete old_db;
	delete new_db;

	actionstream << "Successfully migrated " << count << " blocks ("
		<< (sum / 1024 / 1024) << " MiB)" << std::endl;
	world_mt.set("backend", migrate_to);
	if (!world_mt.updateConfigFile(world_mt_path.c_str()))
		errorstream << "Failed to update world.mt!" << std::endl;
	else
		actionstream << "world.mt updated" << std::endl;

	return true;
}

bool recompress_map_database(const GameParams &game_params, const Settings &cmd_args)
{
	Settings world_mt;
	const std::string world_mt_path = game_params.world_path + DIR_DELIM + "world.mt";

	if (!world_mt.readConfigFile(world_mt_path.c_str())) {
		errorstream << "Cannot read world.mt at " << world_mt_path << std::endl;
		return false;
	}
	const std::string &backend = world_mt.get("backend");
	Server server(game_params.world_path, game_params.game_spec, false,
			UDPSocket::CreateEphemeral(false), false);
	MapDatabase *db = ServerMap::createDatabase(backend, game_params.world_path, world_mt, g_settings->getU16("sqlite_synchronous"));

	volatile auto &kill = *porting::signal_handler_killstatus();
	const u8 serialize_as_ver = SER_FMT_VER_HIGHEST_WRITE;
	const s16 map_compression_level = rangelim(g_settings->getS16("map_compression_level_disk"), -1, 9);

	// Direct DB manipulation is ok because the server doesn't actually run
	std::vector<v3s16> blocks;
	db->listAllLoadableBlocks(blocks);

	actionstream << "Recompressing " << blocks.size() << " blocks with compression level " <<
		map_compression_level << " (= map_compression_level_disk)" << std::endl;

	size_t count = 0, bytes_before = 0, bytes_after = 0;
	u64 last_update_time = 0;
	std::istringstream iss(std::ios_base::binary);
	std::ostringstream oss(std::ios_base::binary);
	std::string data;
	db->beginSave();
	for (const v3s16 bpos : blocks) {
		if (kill)
			return false;

		data.clear();
		db->loadBlock(bpos, &data);
		if (data.empty()) {
			errorstream << "Failed to load block " << bpos << std::endl;
			return false;
		}

		bytes_before += data.size();
		iss.str(data);
		iss.clear();

		{
			MapBlock mb(bpos, &server);
			u8 version = readU8(iss);
			if (iss.fail())
				throw SerializationError("Failed to read MapBlock version");
			mb.deSerialize(iss, version, true);

			oss.str("");
			oss.clear();
			writeU8(oss, serialize_as_ver);
			mb.serialize(oss, serialize_as_ver, true, map_compression_level);
		}

		{
			std::string data_new = oss.str();
			db->saveBlock(bpos, data_new);
			bytes_after += data_new.size();
		}
		count++;

		if (porting::getTimeS() - last_update_time >= 2) {
			std::cerr << "\rRecompressed " << count << " blocks, "
				<< percent(count, blocks.size()) << " completed..." << std::flush;
			db->endSave();
			db->beginSave();
			last_update_time = porting::getTimeS();
		}
	}
	std::cerr << std::endl;
	db->endSave();

	actionstream << "Done!"
		<< "\n  blocks recompressed: " << count
		<< "\n  input size:  " << (bytes_before / 1024 / 1024) << " MiB"
		<< "\n  output size: " << (bytes_after / 1024 / 1024) << " MiB ("
		<< percent(bytes_after, bytes_before) << ")"
		<< std::endl;
	return true;
}

} // namespace

} // namespace server
