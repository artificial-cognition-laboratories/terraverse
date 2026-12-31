// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/game/worn.h"

#include "library/vendors/doctest/doctest.h"
#include "src/engine/engine.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/platform/base/version.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/server/platform/online/local.h"
#include "src/server/server.h"
#include <cstdlib>
#include <fstream>
#include <utility>
#ifdef _WIN32 // (the CRT names them with an underscore)
#define popen _popen
#define pclose _pclose
#endif

#ifdef __linux__
#include <unistd.h>
#endif
#include <fstream>

namespace game_test {

namespace {
constexpr float JOINS = 60; // s
PlayerSAO *saoOf(engine::World &w, const std::string &name)
{
	RemotePlayer *p = w.env->getPlayer(name.c_str());
	return p ? p->getPlayerSAO() : nullptr;
}
}

Worn::Worn(Opts opts) : o(std::move(opts)), m_said(o.folder + "/" + o.name + "-said.jsonl")
{
	o.game.server().setGate(online::LocalRun::fromEnvironment()->gate(g_version_hash));
	std::remove(m_said.c_str()); // (a run before's hello isn't this one's)
	const char *bin = std::getenv("TERRAVERSE_BIN");
	const std::string fit = o.fit.empty() ? "" : " --fit '" + o.fit + "'";
	m_body = popen(("echo $$ > " + o.folder + "/" + o.name + "-pid.txt; exec " + std::string(bin ? bin : ".output/bin/terraverse") + " --body --address 127.0.0.1 --port " + std::to_string(o.game.port()) +
			" --name " + o.name + fit + " > " + m_said + " 2> " + o.folder + "/" + o.name + "-log.txt").c_str(), "w");
	REQUIRE(m_body);
	float waited = 0;
	o.game.serve([&](float dt) {
		hear();
		return m_hello.isNull() && (waited += dt) < JOINS;
	});
	REQUIRE_MESSAGE(!m_hello.isNull(), "the body didn't join in ", JOINS, " s");
}

Worn::~Worn()
{
	if (m_body)
		leave();
}

int Worn::leave()
{
	Json::Value leave;
	leave["t"] = "leave";
	send(leave);
	return pclose(std::exchange(m_body, nullptr));
}

double Worn::cpu() const
{
#ifdef __linux__
	int pid = 0;
	std::ifstream(o.folder + "/" + o.name + "-pid.txt") >> pid;
	std::ifstream stat("/proc/" + std::to_string(pid) + "/stat");
	std::string field;
	double ticks = 0;
	for (int i = 1; i <= 15 && stat >> field; i++)
		ticks += i >= 14 ? std::stod(field) : 0;
	return ticks / sysconf(_SC_CLK_TCK);
#else
	return 0;
#endif
}

Json::Value Worn::ask(const std::string &name, const std::string &args, float seconds, const std::function<void(float)> &each)
{
	return wait(begin(name, args), seconds, each);
}

std::string Worn::begin(const std::string &name, const std::string &args)
{
	const std::string id = "t" + std::to_string(++m_asked);
	Json::Value m;
	m["t"] = "skill";
	m["id"] = id;
	m["name"] = name;
	std::istringstream(args.empty() ? "{}" : args) >> m["args"];
	send(m);
	return id;
}

Json::Value Worn::wait(const std::string &id, float seconds, const std::function<void(float)> &each)
{
	float waited = 0;
	o.game.serve([&](float dt) {
		waited += dt;
		if (each)
			each(waited);
		hear();
		return !m_ends.count(id) && waited < seconds;
	});
	return m_ends.count(id) ? m_ends.at(id) : Json::Value();
}

void Worn::cancel(const std::string &id)
{
	Json::Value m;
	m["t"] = "cancel";
	m["id"] = id;
	send(m);
}

void Worn::send(const Json::Value &message)
{
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	std::fputs((Json::writeString(writer, message) + "\n").c_str(), m_body);
	std::fflush(m_body);
}

void Worn::command(const std::string &channel, const std::string &values)
{
	Json::Value m;
	m["t"] = "cmd";
	m["ch"] = channel;
	m["seq"] = ++m_said_commands;
	std::istringstream(values) >> m["v"];
	send(m);
}

void Worn::hold(const std::string &channel, const std::string &values, float seconds)
{
	float waited = 0, since = 1;
	o.game.serve([&](float dt) {
		hear();
		if ((since += dt) > 0.1f) {
			since = 0;
			command(channel, values);
		}
		return (waited += dt) < seconds;
	});
}

PlayerSAO *Worn::sao() const
{
	PlayerSAO *sao = saoOf(o.game.world(), o.name);
	REQUIRE(sao);
	return sao;
}

void Worn::give(const std::string &item, u16 count)
{
	REQUIRE_MESSAGE(o.game.server().getItemDefManager()->isKnown(item), "there's no such thing as ", item);
	ItemStack stack(item, count, 0, o.game.server().getItemDefManager());
	const ItemStack left = sao()->getPlayer()->inventory.getList("main")->addItem(stack);
	REQUIRE_MESSAGE(left.empty(), "no room for ", item);
	sao()->getPlayer()->inventory.setModified(true);
	run(0.6f); // sent, and known of
}

int Worn::has(const std::string &item) const
{
	int n = 0;
	const InventoryList *main = sao()->getPlayer()->inventory.getList("main");
	for (u32 i = 0; i < main->getSize(); i++)
		n += main->getItem(i).name == item ? main->getItem(i).count : 0;
	return n;
}

void Worn::run(float seconds)
{
	float waited = 0;
	o.game.serve([&](float dt) {
		hear();
		return (waited += dt) < seconds;
	});
}

v3f Worn::foot() const
{
	PlayerSAO *sao = saoOf(o.game.world(), o.name);
	REQUIRE(sao);
	return sao->getBasePosition() / BS;
}

void Worn::put(v3f foot)
{
	PlayerSAO *sao = saoOf(o.game.world(), o.name);
	REQUIRE(sao);
	sao->setPos(foot * BS);
	run(1.5f); // told, moved, and its ground come
}

void Worn::hear()
{
	std::ifstream in(m_said, std::ios::binary);
	in.seekg(m_heard);
	std::string line;
	while (std::getline(in, line) && !in.eof()) { // (a line still being written waits)
		m_heard = in.tellg();
		Json::Value v;
		std::istringstream(line) >> v;
		const std::string t = v["t"].asString();
		if (t == "hello")
			m_hello = v;
		else if (t == "read")
			m_reads[v["ch"].asString()]++, m_readings[v["ch"].asString()].push_back(v);
		else if (t == "refused")
			m_refused.push_back(v);
		else if (t == "truth")
			m_truth = v;
		else if (t == "skill" && v["state"] == "running")
			m_progress[v["id"].asString()]++;
		else if (t == "skill") {
			CHECK_MESSAGE(!m_ends.count(v["id"].asString()), "answered twice: ", line);
			m_ends[v["id"].asString()] = v;
		}
	}
}

} // namespace game_test
