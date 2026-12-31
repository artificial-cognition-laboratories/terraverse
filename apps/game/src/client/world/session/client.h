// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#pragma once

#include "src/client/world/frame/clock.h"
#include "src/client/world/views/view_files.h"
#include "src/client/world/views/item_pictures.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/runtime/sim/machines/piece/machine.h"
#include "src/engine/runtime/sim/sculpt/sculpt.h"
#include "src/engine/runtime/sim/machines/workshop/motion.h" // Terraverse: Materials, Grip
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/platform/chat/chatmessage.h"
#include "src/engine/build/define/items/inventorymanager.h"
#include "library/platform/base/irrlichttypes.h"
#include "src/engine/runtime/state/map/light/lighting.h"
#include "src/engine/platform/network/address.h"
#include "src/engine/platform/network/networkprotocol.h" // multiple enums
#include "src/engine/platform/network/peerhandler.h"
#include "src/engine/platform/util/math/numeric.h"
#include "src/engine/platform/util/text/string.h" // StringMap
#include "src/engine/build/make/surface/terrain.h" // Terraverse: far::Horizon
#include "library/universe/worlds/gen/terra/planet/src/atlas.h" // Terraverse

#include <map>
#include <deque>
#include <memory>
#include <optional>
#include <ostream>
#include <set>
#include <unordered_set>
#include <vector>
#include "src/client/world/sim/water/liquids.h" // Terraverse: liquids::Stream
#include "src/engine/runtime/game/breaking/hit.h" // Terraverse: breaking::Hit
#include "src/engine/runtime/game/effects/wire.h" // Terraverse: effects_wire::Message
#include "src/engine/runtime/game/damage/dealt.h" // Terraverse: damage::Dealt
#include "src/engine/runtime/game/damage/suffered.h"
#include "src/client/world/sim/water/surface.h" // Terraverse: liquids::RiverSurface
#include "src/client/render/map/detail/remaking.h" // Terraverse: detail::Remaking
#include "src/client/world/frame/budget.h" // Terraverse: frame::Budget
#include "src/client/render/map/retired_meshes.h" // Terraverse
#include "src/client/render/map/mesh_uploads.h" // Terraverse
#include "src/client/world/blocks/decoder.h" // Terraverse
#include "src/client/world/blocks/holding.h" // Terraverse
#include "src/client/world/blocks/edit_latency.h" // Terraverse
#include "src/client/world/growth/growth.h" // Terraverse

#if !IS_CLIENT_BUILD
#error Do not include in server builds
#endif

#define CLIENT_CHAT_MESSAGE_LIMIT_PER_10S 10.0f

namespace figure { class Library; }
namespace land { class Lands; } // Terraverse
class UDPSocket;
class Body;
namespace pile { class Piles; }
class Camera;
class ClientMediaDownloader;
class ISoundManager;
class IWritableItemDefManager;
class IWritableShaderSource;
class IWritableTextureSource;

class MapDatabase;
class MeshUpdateManager;
class MtEventManager;
class NetworkPacket;
class NodeDefManager;
class ParticleManager;
class RenderingEngine;
class SingleMediaDownloader;
struct ChatMessage;
struct ClientDynamicInfo;
struct ClientEvent;
struct MapDrawControl;
struct MapNode;
struct PlayerControl;
struct PointedThing;
struct ItemVisualsManager;

namespace scene {
class IAnimatedMesh;
}

namespace con {
class IConnection;
}
using sound_handle_t = int;

enum LocalClientState {
	LC_Created,
	LC_Init,
	LC_Ready
};

/*
	Packet counter
*/

class PacketCounter
{
public:
	PacketCounter() = default;

	void add(u16 command)
	{
		auto n = m_packets.find(command);
		if (n == m_packets.end())
			m_packets[command] = 1;
		else
			n->second++;
	}

	void clear()
	{
		m_packets.clear();
	}

	u32 sum() const;
	void print(std::ostream &o) const;

private:
	// command, count
	std::map<u16, u32> m_packets;
};

class Client : public con::PeerHandler, public InventoryManager, public IGameDef
{
public:
	/*
		NOTE: Nothing is thread-safe here.
	*/

	Client(
			const char *playername,
			const std::string &password,
			MapDrawControl &control,
			IWritableTextureSource *tsrc,
			IWritableShaderSource *shsrc,
			IWritableItemDefManager *itemdef,
			NodeDefManager *nodedef,
			ISoundManager *sound,
			MtEventManager *event,
			RenderingEngine *rendering_engine,
			ItemVisualsManager *item_visuals,
			const figure::Library &motion // the moves its figures play
	);
	const figure::Library &motion() const { return m_motion; }

	~Client();
	DISABLE_CLASS_COPY(Client);

	/*
	 request all threads managed by client to be stopped
	 */
	void Stop();


	bool isShutdown();

	void connect(const Address &address, const std::string &address_name);
	// Terraverse: connect from this socket — the one STUN mapped, whose
	// public address the host is punching toward (src/online/join.h).
	void connect(const Address &address, const std::string &address_name, UDPSocket &&socket);

	/*
		Stuff that references the environment is valid only as
		long as this is not called. (eg. Players)
		If this throws a PeerNotFoundException, the connection has
		timed out.
	*/
	void step(float dtime);

	/*
	 * Command Handlers
	 */

	void handleCommand(NetworkPacket* pkt);

	void handleCommand_Null(NetworkPacket* pkt) {};
	void handleCommand_Deprecated(NetworkPacket* pkt);
	void handleCommand_Hello(NetworkPacket* pkt);
	void handleCommand_AuthAccept(NetworkPacket* pkt);
	void handleCommand_AccessDenied(NetworkPacket* pkt);
	void handleCommand_RemoveNode(NetworkPacket* pkt);
	void handleCommand_AddNode(NetworkPacket* pkt);
	void handleCommand_NodemetaChanged(NetworkPacket *pkt);
	void handleCommand_BlockData(NetworkPacket* pkt);
	// Terraverse: blocks decoded off the main thread, put in the map (as handleCommand_BlockData once did itself)
	void adoptBlocks(std::vector<blocks::Decoded> decoded);
	void handleCommand_Inventory(NetworkPacket* pkt);
	void handleCommand_TimeOfDay(NetworkPacket* pkt);
	void handleCommand_ChatMessage(NetworkPacket *pkt);
	void handleCommand_ActiveObjectRemoveAdd(NetworkPacket* pkt);
	void handleCommand_ActiveObjectMessages(NetworkPacket* pkt);
	void handleCommand_Movement(NetworkPacket* pkt);
	void handleCommand_Fov(NetworkPacket *pkt);
	void handleCommand_HP(NetworkPacket* pkt);
	void handleCommand_Breath(NetworkPacket* pkt);
	void handleCommand_MovePlayer(NetworkPacket* pkt);
	void handleCommand_MovePlayerRel(NetworkPacket* pkt);
	void handleCommand_DeathScreenLegacy(NetworkPacket* pkt);
	void handleCommand_AnnounceMedia(NetworkPacket* pkt);
	void handleCommand_Media(NetworkPacket* pkt);
	void handleCommand_NodeDef(NetworkPacket* pkt);
	void handleCommand_ItemDef(NetworkPacket* pkt);
	void handleCommand_PlaySound(NetworkPacket* pkt);
	void handleCommand_StopSound(NetworkPacket* pkt);
	void handleCommand_FadeSound(NetworkPacket *pkt);
	void handleCommand_Privileges(NetworkPacket* pkt);
	void handleCommand_InventoryFormSpec(NetworkPacket* pkt);
	void handleCommand_DetachedInventory(NetworkPacket* pkt);
	void handleCommand_ShowFormSpec(NetworkPacket* pkt);
	void handleCommand_SpawnParticle(NetworkPacket* pkt);
	void handleCommand_SpawnParticleBatch(NetworkPacket *pkt);
	void handleCommand_Ui(NetworkPacket *pkt);
	void handleCommand_Horizon(NetworkPacket *pkt);
	void handleCommand_Atlas(NetworkPacket *pkt);
	void handleCommand_Generator(NetworkPacket *pkt); // Terraverse (sprint 145)
	void handleCommand_Natural(NetworkPacket *pkt);   // Terraverse (sprint 145)
	void handleCommand_Unmade(NetworkPacket *pkt);    // Terraverse (sprint 145)
	void handleCommand_Window(NetworkPacket *pkt);
	void handleCommand_Shape(NetworkPacket *pkt); // Terraverse
	void handleCommand_Fill(NetworkPacket *pkt); // Terraverse (sprint 81)
	void handleCommand_Stream(NetworkPacket *pkt); // Terraverse (sprint 82)
	void handleCommand_Rivers(NetworkPacket *pkt); // Terraverse (sprint 115)
	// Terraverse: map blocks whose liquid changed since the liquid layer last looked (sprint 81)
	std::unordered_set<v3s16> takeLiquidsChanged() { std::unordered_set<v3s16> out; out.swap(m_liquids_changed); return out; }
	std::vector<liquids::Stream> takeStreams() { std::vector<liquids::Stream> out; out.swap(m_streams); return out; }
	void handleCommand_Hit(NetworkPacket *pkt); // Terraverse (sprint 155)
	void handleCommand_Effect(NetworkPacket *pkt); // Terraverse (sprint 183)
	void handleCommand_Damage(NetworkPacket *pkt); // Terraverse (sprint 191)
	void handleCommand_Hurt(NetworkPacket *pkt); // Terraverse (sprint 210)
	void handleCommand_Plot(NetworkPacket *pkt); // Terraverse (sprint 171)
	void handleCommand_Placed(NetworkPacket *pkt); // Terraverse (sprint 202)
	growth::Growth &growth() { return m_growth; } // Terraverse (sprint 171)
	// Terraverse: a spot of the quarter grid worked (sprint 171: field::Field::Verb)
	void sendSpot(v3s16 ground, int spot, u8 verb, u8 cells);
	void sendPick(v3s16 foot, u16 fruit); // Terraverse (sprint 178)
	// Terraverse: what strikes took since the last frame, for the chips (sprint 155)
	std::vector<breaking::Hit> takeHits() { std::vector<breaking::Hit> out; out.swap(m_hits); return out; }
	// Terraverse: effects told since the last frame (sprint 183), in the order told
	std::vector<effects_wire::Message> takeEffects() { std::vector<effects_wire::Message> out; out.swap(m_effects); return out; }
	// Terraverse: what's hurt this player since it was last asked, for a mind to feel (sprint 210); only its body asks
	std::vector<damage::Suffered> takeHurts() { std::vector<damage::Suffered> out; out.swap(m_hurts); return out; }
	std::vector<damage::Dealt> takeDamage() { std::vector<damage::Dealt> out; out.swap(m_damage); return out; }
	const liquids::Rivers &rivers() const { return m_rivers; } // Terraverse (sprint 115)
	// Terraverse: held water as the server last said, rivers at their surface's field (sprint 134)
	liquids::RiverSurface *riverSurface() { return m_river_surface.get(); }
	liquids::HeldWater heldWater() const
	{
		return { &m_rivers, m_river_surface.get(), m_river_surface ? m_river_surface->rises() : nullptr };
	}
	// blocks whose ground changed under or beside their liquid (sprint 82: the sea's looked at again)
	std::unordered_set<v3s16> takeLiquidGround() { std::unordered_set<v3s16> out; out.swap(m_liquid_ground); return out; }
	void liquidsChanged(v3s16 blockpos) { m_liquids_changed.insert(blockpos); }
	void handleCommand_Blueprints(NetworkPacket *pkt); // Terraverse
	void handleCommand_Held(NetworkPacket *pkt); // Terraverse
	void handleCommand_Materials(NetworkPacket *pkt); // Terraverse
	void handleCommand_AddParticleSpawner(NetworkPacket* pkt);
	void handleCommand_DeleteParticleSpawner(NetworkPacket* pkt);
	void handleCommand_HudAdd(NetworkPacket* pkt);
	void handleCommand_HudRemove(NetworkPacket* pkt);
	void handleCommand_HudChange(NetworkPacket* pkt);
	void handleCommand_HudSetFlags(NetworkPacket* pkt);
	void handleCommand_HudSetParam(NetworkPacket* pkt);
	void handleCommand_HudSetSky(NetworkPacket* pkt);
	void handleCommand_HudSetSun(NetworkPacket* pkt);
	void handleCommand_HudSetMoon(NetworkPacket* pkt);
	void handleCommand_HudSetStars(NetworkPacket* pkt);
	void handleCommand_CloudParams(NetworkPacket* pkt);
	void handleCommand_OverrideDayNightRatio(NetworkPacket* pkt);
	void handleCommand_LocalPlayerAnimations(NetworkPacket* pkt);
	void handleCommand_EyeOffset(NetworkPacket* pkt);
	void handleCommand_UpdatePlayerList(NetworkPacket* pkt);
	void handleCommand_FormspecPrepend(NetworkPacket *pkt);
	void handleCommand_PlayerSpeed(NetworkPacket *pkt);
	void handleCommand_MediaPush(NetworkPacket *pkt);
	void handleCommand_SetLighting(NetworkPacket *pkt);
	void handleCommand_Camera(NetworkPacket* pkt);

	void ProcessData(NetworkPacket *pkt);

	void Send(NetworkPacket* pkt);

	void interact(InteractAction action, const PointedThing &pointed);

	void sendNodemetaFields(v3s16 p, const std::string &formname,
		const StringMap &fields);
	void sendInventoryFields(const std::string &formname,
		const StringMap &fields);
	void sendInventoryAction(InventoryAction *a);
	// Terraverse: a stroke of the tools in hand (TOSERVER_SCULPT)
	// on the world (piece 0) or a piece (its object id), in its own grid
	// apart: what it adds made a part of its own, joined so
	void sendStroke(u16 piece, u64 part, const sculpt::Stroke &s, std::optional<piece::Joint> apart);
	// Terraverse: a new object, held up in front (TOSERVER_PIECE_NEW)
	void sendPieceNew();
	// Terraverse: an object held or let go (sprint 49)
	void sendHold(u16 object, workshop::Grip grip);
	// where a held object is (BS) and how it's turned (degrees, piece::frame)
	void sendPose(u16 object, v3f position, v3f rotation);
	void sendPush(u16 object, v3f impulse);
	// Terraverse: a point of an object grabbed (in its frame, BS) and pulled
	// toward `hand`, or let go (none)
	void sendGrab(u16 object, std::optional<std::pair<v3f, v3f>> grip);
	// Terraverse: driving from a machine's seat, or getting up (none)
	void sendDrive(u16 object, std::optional<physics::Drive> drive);
	// Terraverse: another of the last plugged in, into this socket (sprint 64)
	void sendPlugAgain(u16 object, u64 socket);
	// Terraverse: an object's design made a shell, `thickness` sixteenths
	// rounded (sprint 75): its edges rounded to `thickness`, not hollowed
	void sendHollow(u16 object, u64 part, int thickness, bool rounded);
	// Terraverse: machines (sprints 52–53): a joint between two parts set
	// (made at `at`, a face of a's, if there's none), two machines joined
	// face to face, a part taken off or deleted
	// joint none: the joint taken away
	// spring (sprint 75): a sprung joint's set too
	void sendLink(u16 object, u64 a, u64 b, std::optional<piece::Joint> joint,
			const std::optional<piece::Machine::Face> &at, std::optional<piece::Spring> spring = std::nullopt);
	void sendJoin(u16 a, const piece::Machine::Face &on_a, u16 b, const piece::Machine::Face &on_b, piece::Joint joint, u8 spin);
	void sendPart(u16 object, u64 part, bool remove);
	// Terraverse: sockets (sprint 56): one made on a face (and its
	// mirror's), one taken away, a machine carried onto one
	void sendSocket(u16 object, const piece::Machine::Face &face, piece::Joint joint,
			std::optional<sculpt::Stroke::Mirror> mirror);
	void sendUnsocket(u16 object, u64 socket);
	void sendPlug(u16 a, u64 socket, u16 b, const piece::Machine::Face &on_b, u8 spin);
	// Terraverse: the new object the server made for the player, to focus
	// when it's here; taken, it's gone
	// the object id, and how it's handed (carried: a paste, sprint 74; pulled off, 77)
	std::optional<std::pair<u16, workshop::Handed>> takeHeld() { return std::exchange(m_held, std::nullopt); }
	// Terraverse: undo the last stroke (TOSERVER_UNDO)
	void sendUndo();
	// Terraverse: the library (sprint 48): an object (its object id) kept
	// as a blueprint, one put down where `at` is
	void sendBlueprintSave(u16 piece, u64 part, const std::string &name);
	// Terraverse: copy a part, paste, take one from the library or forget
	// it (TOSERVER_CLIPBOARD, sprint 74)
	void sendCopy(u16 piece, u64 part);
	void sendPaste();
	void sendPull(u16 piece, u64 part); // sprint 77: off by hand
	void sendUpright(u16 piece); // sprint 79
	void sendTake(const std::string &name);
	void sendForget(const std::string &name);
	void sendBlueprintPlace(const std::string &name, v3s16 at);
	// Terraverse: the player's blueprints, as the server last said
	const std::vector<std::string> &getBlueprints() const { return m_blueprints; }
	// Terraverse: what blocks weigh, as the server says (sprint 58)
	const workshop::Materials &getMaterials() const { return m_materials; }
	// Terraverse: the player's body: this client's physics (sprint 58)
	Body &getBody();
	void sendChatMessage(const std::wstring &message);
	void clearOutChatQueue();
	void sendDamage(u16 damage);
	void sendRespawnLegacy();
	void sendReady();
	void sendHaveMedia(const std::vector<u32> &tokens);
	void sendUpdateClientInfo(const ClientDynamicInfo &info);

	// Terraverse: the page's UI channel. Values the server set for this
	// player's page (key, JSON), oldest first, taken once; and events back.
	std::vector<std::pair<std::string, std::string>> takeUiValues();
	// The wind where the player stands, m/s east and north, as the weather they're told says; none for none.
	std::optional<v2f> wind() const { return m_wind; }
	void sendUiEvent(const std::string &name, const std::string &payload_json);
	// Terraverse: set once the server says this is a terra world (the far view's input).
	const std::optional<far::Horizon> &getHorizon() const { return m_horizon; }
	// Terraverse: the planet the world is, if it is one
	const planet::Atlas *getAtlas() const { return m_atlas ? &*m_atlas : nullptr; }
	// Terraverse: the frame's time for work that can wait (sprint 133), begun by the game each frame
	frame::Budget &budget() { return m_budget; }
	// Terraverse: what time it is for what's drawn: the wall's, or a film's own (sprint 207)
	frame::Clock &clock() { return m_clock; }
	const frame::Clock &clock() const { return m_clock; }
	// Terraverse: what the server's said of the camera (keys of the UI channel's: "camera…"), oldest first, taken once
	std::vector<std::pair<std::string, std::string>> takeCamera();
	// Terraverse: what's arrived taken in now, outside a step (a film, once the server's stepped)
	void hear() { ReceiveAll(); }
	// Where the server says the player is over the planet, carried forward
	// to now; none while that's where they stand.

	ClientEnvironment& getEnv() { return m_env; }
	ITextureSource *tsrc() { return getTextureSource(); }
	ISoundManager *sound() { return getSoundManager(); }


	// Causes urgent mesh updates (unlike Map::add/removeNodeWithEvent)
	void removeNode(v3s16 p);
	// Terraverse: a node's ground shape changed here (predicted: client/world/dig), made again
	// with the frame's other ground
	void groundChanged(v3s16 p) { m_ground_nodes.insert(p); }


	void addNode(v3s16 p, MapNode n, bool remove_metadata = true);

	void setPlayerControl(PlayerControl &control);

	// Returns true if the inventory of the local player has been
	// updated from the server. If it is true, it is set to false.
	bool updateWieldedItem();

	bool consumeSkipNextWieldAnimation();

	/* InventoryManager interface */
	Inventory* getInventory(const InventoryLocation &loc) override;
	void inventoryAction(InventoryAction *a) override;

	// Send the item number 'item' as player item to the server
	void setPlayerItem(u16 item);

	const std::set<std::string> &getConnectedPlayerNames()
	{
		return m_env.getPlayerNames();
	}

	float getAnimationTime() const
	{
		return m_animation_time;
	}

	/// @return integer ∊ [0, crack_animation_length] or -1 for invalid
	int getCrackLevel();
	v3s16 getCrackPos();
	void setCrack(int level, v3s16 pos);

	u16 getHP();

	bool checkPrivilege(const std::string &priv) const
	{ return (m_privileges.count(priv) != 0); }

	const std::unordered_set<std::string> &getPrivilegeList() const
	{ return m_privileges; }

	// The next line the server sent, if there is one (the page shows it: shell/bridge/chat.h)
	std::optional<ChatMessage> takeChatMessage();
	void typeChatMessage(const std::wstring& message);

	u64 getMapSeed() const { return m_map_seed; }

	void addUpdateMeshTask(v3s16 blockpos, bool ack_to_server=false, bool urgent=false);
	// Including blocks at appropriate edges
	void addUpdateMeshTaskWithEdge(v3s16 blockpos, bool ack_to_server=false, bool urgent=false);
	void addUpdateMeshTaskForNode(v3s16 nodepos, bool ack_to_server=false, bool urgent=false);
	// Terraverse: and the meshes that read the block over an atlas's seam
	void updateMeshReaders(v3s16 blockpos, bool urgent);
	// Terraverse: the meshes across a planet face's edge from a node on it,
	// which show it in their border (QueuedMeshUpdate::halo)

	bool hasClientEvents() const { return !m_client_event_queue.empty(); }
	// Get event from queue. If queue is empty, it triggers an assertion failure.
	ClientEvent * getClientEvent();

	bool accessDenied() const { return m_access_denied; }

	bool reconnectRequested() const { return m_access_denied_reconnect; }

	void setFatalError(const std::string &reason)
	{
		m_access_denied = true;
		m_access_denied_reason = reason;
	}

	const std::string &accessDeniedReason() const { return m_access_denied_reason; }

	bool itemdefReceived() const
	{ return m_itemdef_received; }
	bool nodedefReceived() const
	{ return m_nodedef_received; }
	// Terraverse (sprint 198): what the page shows each item as, baked by its server's prepare
	const views::ItemPictures &itemPictures() const { return m_item_pictures; }
	bool mediaReceived() const
	{ return !m_media_downloader; }
	bool activeObjectsReceived() const
	{ return m_activeobjects_received; }

	u16 getProtoVersion() const
	{ return m_proto_ver; }

	// Whether the server is in "simple singleplayer mode".
	// This implies "m_internal_server = true".
	bool m_simple_singleplayer_mode;

	// Whether the server is hosted by the same engine instance and singletons
	// like g_settings are shared between client and server.
	//
	// This is intentionally *not* true if we're just connecting to a localhost
	// server hosted by a different engine instance.
	bool m_internal_server;

	bool mediaReceiveProgress(s32 &received, s32 &total, size_t &received_size) const;

	void drawLoadScreen(const std::wstring &text, float dtime, int percent);
	void afterContentReceived();
	void showUpdateProgressTexture(void *args, float progress);

	float getRTT();
	float getCurRate();
	// has the server ever replied to us, used for connection retry/fallback
	bool hasServerReplied() const {
		return getProtoVersion() != 0; // (set in TOCLIENT_HELLO)
	}

	void setCamera(Camera* camera) { m_camera = camera; }

	Camera* getCamera () { return m_camera; }
	scene::ISceneManager *getSceneManager();

	// IGameDef interface
	bool isClient() override { return true; }
	IItemDefManager* getItemDefManager() override;
	const NodeDefManager* getNodeDefManager() override;
	ICraftDefManager* getCraftDefManager() override;
	ITextureSource* getTextureSource();
	virtual IWritableShaderSource* getShaderSource();
	u16 allocateUnknownNodeId(const std::string &name) override;
	virtual ISoundManager* getSoundManager();
	MtEventManager* getEventManager();
	virtual ParticleManager* getParticleManager();

	bool checkLocalPrivilege(const std::string &priv)
	{ return checkPrivilege(priv); }

	// Gets a pointer to a named mesh
	// If you want to modify it, you may need to clone it first (-> `is_shared`)
	// (the returned pointer must be dropped)
	scene::IAnimatedMesh *getMesh(const std::string &filename, bool *is_shared = nullptr);


	ItemVisualsManager *getItemVisualsManager() { return m_item_visuals_manager; }

	// Migrates away old files-based mod storage if necessary

	// The following set of functions is used by ClientMediaDownloader
	// Insert a media file appropriately into the appropriate manager
	bool loadMedia(const std::string &data, const std::string &filename,
		bool from_media_push = false);

	// Send a request for conventional media transfer
	void requestMedia(const std::vector<std::string> &file_requests);

	LocalClientState getState() const { return m_state; }

	// Request a screenshot to be taken at the end of the frame.
	void requestScreenshot() { m_take_screenshot = true; }

	// Must be called right before endScene() to take requested screenshots.
	void takeScreenshotIfRequested();

	inline void pushToChatQueue(ChatMessage *cec)
	{
		m_chat_queue.push(cec);
	}


	void pushToEventQueue(ClientEvent *event);

	// IP and port we're connected to
	const Address getServerAddress();

	// Hostname of the connected server (but can also be a numerical IP)
	const std::string &getAddressName() const
	{
		return m_address_name;
	}



	const std::string &getFormspecPrepend() const;

	inline MeshGrid getMeshGrid() const
	{
		return m_mesh_grid;
	}

	// Terraverse: how long a block broken or placed takes to be seen (edit_latency.h)
	EditLatency &editLatency() { return m_edit_latency; }
	// Terraverse: the meshes the frame's changed ground reaches asked for (each step, and after the player's own edits)
	void flushGround();

	inline const StaticLighting &getCommittedStaticLighting() const
	{
		return m_committed_static_light;
	}

	bool inhibit_inventory_revert = false;

private:
	const figure::Library &m_motion; // Terraverse: what its figures play (first: built first)
	std::vector<std::pair<std::string, std::string>> m_ui_values;
	std::vector<std::pair<std::string, std::string>> m_camera_values;
	frame::Clock m_clock;
	std::optional<v2f> m_wind; // (the weather's, for the bed: client/world/player/wind.h)
	std::optional<far::Horizon> m_horizon;
	std::vector<std::string> m_blueprints; // Terraverse
	std::unordered_set<v3s16> m_liquids_changed; // Terraverse: blocks whose liquid changed (sprint 81)
	std::unordered_set<v3s16> m_liquid_ground; // Terraverse: blocks whose nodes changed (sprint 82)
	std::vector<liquids::Stream> m_streams; // Terraverse: liquid poured since the last frame (sprint 82)
	std::vector<breaking::Hit> m_hits;      // Terraverse: struck since the last frame (sprint 155)
	std::vector<effects_wire::Message> m_effects; // Terraverse: effects told since the last frame (sprint 183)
	std::vector<damage::Dealt> m_damage;          // Terraverse: what this player's blows took since the last frame (sprint 191)
	std::vector<damage::Suffered> m_hurts;       // Terraverse: the last few, till they're taken (sprint 210)
	liquids::Rivers m_rivers; // Terraverse: the rivers near, as the server last said (sprint 115)
	growth::Growth m_growth; // Terraverse: the quarter grid's plants growing (sprint 171)
	std::unique_ptr<liquids::RiverSurface> m_river_surface; // Terraverse: once the horizon and atlas are known (sprint 134)
	workshop::Materials m_materials; // Terraverse
	std::unique_ptr<Body> m_body; // Terraverse: made when it's first asked for
	// Terraverse (sprint 84): loose ground this client's own wheels and
	// feet press, predicted here as the server runs it; its word replaces
	// it as it arrives
	std::unique_ptr<pile::Piles> m_piles;
	void pressGround(float dtime);
	// Terraverse (sprint 85): meshes made again as the camera crosses their rings
	detail::Remaking m_remaking;
	float m_voxel_pixels; // the smallest a voxel's drawn, px (voxel_pixels)
	// Terraverse (sprint 85): nodes whose ground changed this frame (piles,
	// the server's shapes): each block they reach is made again once
	std::unordered_set<v3s16> m_ground_nodes;
	std::unordered_set<v3s16> m_ground_blocks; // ... and the blocks they relit
	std::unordered_set<v3s16> m_body_ground; // ... and the physics' ground, a few times a second
	float m_body_ground_wait = 0;
	void flushBodyGround(float dtime);
	std::optional<std::pair<u16, workshop::Handed>> m_held; // Terraverse
	std::optional<planet::Atlas> m_atlas; // Terraverse: or an atlas planet (never both)
	std::string m_generator;              // Terraverse: the world's generator (TOCLIENT_GENERATOR), for m_lands
	std::unique_ptr<land::Lands> m_lands; // Terraverse: the land it makes itself, once told the generator (sprint 145)

	struct PendingMediaDownload {
		// Tokens to ack to the server. multiple because server can send duplicate
		// requests
		std::vector<u32> tokens;
		std::string name; // Filename
		std::shared_ptr<SingleMediaDownloader> d;

		PendingMediaDownload(u32 token, const std::string &name,
				const std::shared_ptr<SingleMediaDownloader> &d) : name(name), d(d)
		{
			tokens.push_back(token);
		}
	};


	// Virtual methods from con::PeerHandler
	void peerAdded(con::IPeer *peer) override;
	void deletingPeer(con::IPeer *peer, bool timeout) override;

	void initLocalMapSaving(const Address &address, const std::string &hostname);

	void ReceiveAll();

	// helper method shared with clientpackethandler
	static AuthMechanism choseAuthMech(const u32 mechs);

	void sendInit(const std::string &playerName);
	void startAuth(AuthMechanism chosen_auth_mechanism);
	void sendDeletedBlocks(std::vector<v3s16> &blocks);
	void sendGotBlocks(const std::vector<v3s16> &blocks);
	void sendRemovedSounds(const std::vector<s32> &soundList);
	void sendPlayerPos();

	bool updateStaticLighting(const StaticLighting &future);

	bool canSendChatMessage() const;

	float m_packetcounter_timer = 0.0f;
	float m_connection_reinit_timer = 0.1f;
	float m_avg_rtt_timer = 0.0f;
	float m_playerpos_send_timer = 0.0f;
	int m_playerpos_repeat_count = 0;
	IntervalLimiter m_map_timer_and_unload_interval;

	IWritableTextureSource *m_tsrc;
	IWritableShaderSource *m_shsrc;
	IWritableItemDefManager *m_itemdef;
	NodeDefManager *m_nodedef;
	ISoundManager *m_sound;
	MtEventManager *m_event;
	RenderingEngine *m_rendering_engine;
	ItemVisualsManager *m_item_visuals_manager;

	// Terraverse: 60 fps aimed for; between 1 and 4 ms a frame for what can wait
	frame::Budget m_budget{ frame::Budget::Opts{ /*frame_us*/ 16'667, /*margin_us*/ 2'000, /*least_us*/ 1'000, /*most_us*/ 10'000 } };
	std::unique_ptr<MeshUpdateManager> m_mesh_update_manager;
	RetiredMeshes m_retired_meshes; // Terraverse: old meshes freed a few a frame
	MeshUploads m_mesh_uploads{ MeshUploads::Opts{ /*retired*/ m_retired_meshes } }; // Terraverse: new meshes sent to the card a buffer at a time
	ClientEnvironment m_env;
	// Terraverse: the blocks the server sends, decoded on their own thread and taken into m_env's map (sprint 133)
	blocks::Decoder m_decoder{ blocks::Decoder::Opts{ /*gamedef*/ this } };
	// Terraverse: packets that read the map, held till what they read is in (sprint 145, 152)
	blocks::Holding m_holding{ blocks::Holding::Opts{ /*decoder*/ m_decoder } };
	EditLatency m_edit_latency; // Terraverse
	std::unique_ptr<ParticleManager> m_particle_manager;
	std::unique_ptr<con::IConnection> m_con;
	std::string m_address_name;
	Camera *m_camera = nullptr;

	// Server serialization version
	u8 m_server_ser_ver;

	// Used version of the protocol with server
	// If 0, server init hasn't been received yet.
	u16 m_proto_ver = 0;

	bool m_update_wielded_item = false;
	bool m_skip_next_wield_animation = false;
	std::unique_ptr<Inventory> m_inventory_from_server;
	float m_inventory_from_server_age = 0.0f;
	s32 m_mapblock_limit_logged = 0;
	PacketCounter m_packetcounter;
	// Block mesh animation parameters
	float m_animation_time = 0.0f;
	int m_crack_level = -1;
	v3s16 m_crack_pos;
	std::queue<std::wstring> m_out_chat_queue;
	u32 m_last_chat_message_sent;
	float m_chat_message_allowance = 5.0f;
	std::queue<ChatMessage *> m_chat_queue;


	// The seed returned by the server in TOCLIENT_AUTH_ACCEPT is stored here
	u64 m_map_seed = 0;

	// The number of blocks the client will combine for mesh generation.
	MeshGrid m_mesh_grid;

	// The static lighting currently in use
	StaticLighting m_committed_static_light;

	// Auth data
	std::string m_playername;
	std::string m_password; // a hosted world's ticket
	AuthMechanism m_chosen_auth_mech;

	bool m_access_denied = false;
	bool m_access_denied_reconnect = false;
	std::string m_access_denied_reason = "";
	std::queue<ClientEvent *> m_client_event_queue;
	bool m_itemdef_received = false;
	bool m_nodedef_received = false;
	bool m_activeobjects_received = false;

	std::vector<std::string> m_remote_media_servers;
	// Media downloader, only exists during init
	std::unique_ptr<ClientMediaDownloader> m_media_downloader;
	views::ViewFiles m_view_files{ {} }; // Terraverse: mods' view bundles, for the page (sprint 187)
	views::ItemPictures m_item_pictures{ {} }; // Terraverse: items' pictures for the page, as prepare drew them (sprint 198)
	// Pending downloads of dynamic media
	std::vector<PendingMediaDownload> m_pending_media_downloads;

	// An interval for generally sending object positions and stuff
	float m_recommended_send_interval = 0.1f;

	// Sounds
	float m_removed_sounds_check_timer = 0.0f;
	// Mapping from server sound ids to our sound ids
	std::unordered_map<s32, sound_handle_t> m_sounds_server_to_client;
	// And the other way!
	// This takes ownership for the sound handles.
	std::unordered_map<sound_handle_t, s32> m_sounds_client_to_server;
	// Relation of client id to object id
	std::unordered_map<sound_handle_t, u16> m_sounds_to_objects;

	// Privileges
	std::unordered_set<std::string> m_privileges;

	// Detached inventories
	// key = name
	std::unordered_map<std::string, Inventory*> m_detached_inventories;

	// Storage for mesh data for creating multiple instances of the same mesh
	StringMap m_mesh_data;

	// own state
	LocalClientState m_state;

	// Used for saving server map to disk client-side
	std::unique_ptr<MapDatabase> m_localdb;
	IntervalLimiter m_localdb_save_interval;
	u16 m_cache_save_interval;

	// Client modding

	bool m_shutdown = false;
	bool m_take_screenshot = false;


};
