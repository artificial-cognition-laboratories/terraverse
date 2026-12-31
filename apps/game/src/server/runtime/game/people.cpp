// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/game/people.h"

#include "src/engine/platform/network/networkpacket.h"
#include "src/engine/platform/util/text/string.h"
#include "src/engine/runtime/game/breaking/hit.h"
#include "src/engine/runtime/game/damage/dealt.h"
#include "src/engine/runtime/game/damage/suffered.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/server/runtime/mods/modapi/modapi.h"
#include "src/server/server.h"

namespace game {

namespace {

modapi::Blocks::Action action(engine::People::Act act);

} // namespace

engine::People people(Server &server)
{
	return {
		.notify = [&server](const std::string &name, const std::string &line) {
			server.notifyPlayer(name.c_str(), utf8_to_wide(line));
		},
		.ui = [&server](RemotePlayer *player, const std::string &key, const std::string &json) {
			server.setUi(player, key, json);
		},
		.inventory = [&server](RemotePlayer *player, bool keep) { server.SendInventory(player, keep); },
		.struck = [&server](RemotePlayer *player, const breaking::Hit &hit) {
			NetworkPacket pkt(TOCLIENT_HIT, 0, player->getPeerId());
			breaking::wire::write(pkt, hit);
			server.Send(&pkt);
		},
		.dealt = [&server](RemotePlayer *player, const damage::Dealt &d) {
			NetworkPacket pkt(TOCLIENT_DAMAGE, 0, player->getPeerId());
			damage::wire::write(pkt, d);
			server.Send(&pkt);
		},
		.push = [&server](session_t peer, v3f added) { server.SendPlayerSpeed(peer, added); },
		.send = [&server](NetworkPacket &pkt) { server.Send(&pkt); },
		.moved = [&server](PlayerSAO *sao) { server.SendMovePlayer(sao); },
		.movedBy = [&server](session_t peer, v3f added) { server.SendMovePlayerRel(peer, added); },
		.block = [&server](session_t peer, v3s16 block) { server.SendBlock(peer, block); },
		.hurt = [&server](PlayerSAO *sao, s32 was, const PlayerHPChangeReason &why) {
			// (before their health: what did it is known by the time they're told they've died of it)
			if (const std::optional<damage::Suffered> s = damage::suffered(*sao, was, why)) {
				NetworkPacket pkt(TOCLIENT_HURT, 0, sao->getPeerID());
				damage::wire::write(pkt, *s);
				server.Send(&pkt);
			}
			server.HandlePlayerHPChange(sao, was, why);
		},
		.health = [&server](PlayerSAO *sao) { server.SendPlayerHP(sao, true); },
		.wore = [&server](PlayerSAO *sao) {
			if (modapi::ModApi *mods = server.modapi())
				mods->worn.changed(*sao);
		},
		.breath = [&server](PlayerSAO *sao) { server.SendPlayerBreath(sao); },
		.detached = [&server](Inventory *inv, const std::string &name, session_t peer) { server.sendDetachedInventory(inv, name, peer); },
		.detachedChanged = [&server]() { server.sendDetachedInventories(); },
		.shape = [&server](v3s16 p) { server.sendShape(p); },
		.window = [&server](int slot, v3s16 low, v3s16 high) { server.forgetWindow(slot, low, high); },
		.particle = [&server](const ParticleParameters &p) { server.spawnParticle("", p); },
		.particles = [&server](const ParticleSpawnerParameters &p) { server.addParticleSpawner(p, nullptr, "", ""); },
		.sound = [&server](const engine::Sound &s) {
			ServerPlayingSound sound;
			sound.spec = SoundSpec(s.media, 1.0f);
			sound.type = SoundLocation::Position;
			sound.pos = s.at * BS;
			sound.max_hear_distance = s.hear * BS;
			server.playSound(sound, true);
		},
		.creative = [&server](PlayerSAO *sao) { return server.checkPriv(sao->getPlayer()->getName(), "core:creative"); },
		.refuses = [&server](engine::People::Act act, PlayerSAO *who, v3s16 p) -> std::optional<std::string> {
			modapi::ModApi *mods = server.modapi();
			return mods ? mods->blocks.refuses(action(act), who, p) : std::nullopt;
		},
		.done = [&server](engine::People::Act act, v3s16 p, const std::string &block, const std::string &who) {
			modapi::ModApi *mods = server.modapi();
			if (!mods)
				return;
			if (act == engine::People::Act::Break)
				mods->blocks.broken(p, block, who);
			else
				mods->blocks.placed(p, block, who);
		},
	};
}

namespace {

modapi::Blocks::Action action(engine::People::Act act)
{
	return act == engine::People::Act::Break ? modapi::Blocks::Action::Break : modapi::Blocks::Action::Place;
}

} // namespace

} // namespace game
