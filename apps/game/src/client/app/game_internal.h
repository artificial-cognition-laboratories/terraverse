// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#pragma once

#include "src/client/app/game.h"
#include "src/client/app/gamestart.h"

#include <AnimatedMeshSceneNode.h>
#include <optional>
#include <vector>
#include "src/client/views/game/camera.h"
#include "src/client/world/cut/chopping.h"
#include "src/client/world/cut/cutting.h"
#include "src/client/world/dig/digging.h"
#include "src/client/views/game/field/hands.h" // Terraverse
#include "src/client/world/keys/taken.h"
#include "src/client/world/arms/firing.h"
#include "src/client/world/magic/casting.h"
#include "src/client/world/session/client.h"
#include "src/client/app/clientevent.h"
#include "src/client/render/renderingengine.h"
#include "src/client/world/session/dynamic_info.h"
#include "src/client/views/game/sky/clouds.h"
#include "src/client/views/game/far/view.h"
#include "src/client/world/sim/water/liquids.h"
#include "src/client/views/planetarium/space/sky.h"
#include "src/client/world/player/hold.h"
#include "src/client/world/player/hand.h"
#include "src/client/world/player/gathering.h"
#include "src/engine/runtime/sim/sculpt/sculpt.h"
#include "irr_ptr.h"
class WorldView;
class Flight;
class Shots;
namespace boot { class Watch; class Frames; }
namespace film { class Film; }
class FigureInspect;
#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/platform/system/log_internal.h"
#include "src/client/views/game/sky/sky.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/platform/base/config.h"
#include "src/client/render/gputime/gputime.h"
#if USE_SHELL
#include "src/client/app/shell/host/session.h"
#include "src/server/platform/online/host.h"
#include "src/server/platform/online/listed.h"
#include "src/client/world/player/seat_keys.h"
#endif

/* DO NOT INCLUDE THIS FROM OUTSIDE GAME.CPP */

class Game;
class GameUI;
class Hearing;
class Server;
class NodeMetadata;
class EventManager;
class QuicktuneShortcutter;
struct GameErrorData;


const static u16 bbox_debug_flag = scene::EDS_BBOX_ALL;

/* The reason the following structs are not anonymous structs within the
 * class is that they are not used by the majority of member functions and
 * many functions that do require objects of thse types do not modify them
 * (so they can be passed as a const qualified parameter)
 */

struct GameRunData {
	u16 dig_index;
	u16 new_playeritem;
	PointedThing pointed_old;
	bool digging;
	bool punching;
	bool btn_down_for_dig;
	bool dig_instantly;
	bool digging_blocked;
	bool reset_jump_timer;
	float nodig_delay_timer;
	float dig_time;
	float dig_time_complete;
	float repeat_place_timer;
	ClientActiveObject *selected_object;

	float jump_timer_up;          // from key up until key down
	float jump_timer_down;        // since last key down
	float jump_timer_down_before; // from key down until key down again

	float damage_flash;
	float update_draw_list_timer;
	float touch_blocks_timer;

	f32 fog_range;

	v3f update_draw_list_last_cam_dir;

	float time_of_day_smooth;
};

struct ClientEventHandler
{
	void (Game::*handler)(ClientEvent *, CameraOrientation *);
};

// Animations are paused by setting their FPS to 0.
// We need to remember the original FPS for each track to allow resumption.
struct PausedNode {
	irr_ptr<scene::AnimatedMeshSceneNode> node;
	struct Track {
		u16 id;
		f32 fps;
	};
	std::vector<Track> tracks;
};

using PausedNodesList = std::vector<PausedNode>;

/* This is not intended to be a public class. If a public class becomes
 * desirable then it may be better to create another 'wrapper' class that
 * hides most of the stuff in this class (nothing in this class is required
 * by any other file) but exposes the public methods/data only.
 */
class Game {
public:
	explicit Game(const figure::Library &motion);
	~Game();

	bool startup(volatile std::sig_atomic_t *kill,
			InputHandler *input,
			RenderingEngine *rendering_engine,
			GameStartData &game_params,
			GameErrorData &errordata);

	void run();
	void shutdown();

	Client *getClient() { return client; }

	// Pre-calculated value
	int crack_animation_length;

protected:

	// Basic initialisation
	bool init(GameStartData &start_data);
	bool initSound();
	bool createServer(GameStartData &start_data);
	void copyServerClientCache();

	// Client creation
	bool createClient(const GameStartData &start_data);
	bool initGui();

	// Client connection
	bool connectToServer(const GameStartData &start_data,
			bool *connect_ok, bool *aborted);
	bool getServerContent(bool *aborted);

	// Main loop

	void updateInteractTimers(f32 dtime);
	bool checkConnection();
	void processQueues();
	void updateProfilers(const RunStats &stats, const FpsControl &draw_times, f32 dtime);
	void updateDebugState();
	void updateStats(RunStats *stats, const FpsControl &draw_times, f32 dtime);

	// Input related
	void processUserInput(f32 dtime);
	void processKeyInput();
	void processItemSelection(u16 *new_playeritem);

	void dropSelectedItem(bool single_item = false);
	void openPalette(const char *prefix);
	void toggleFreeMove();
	void toggleFreeMoveAlt();
	void togglePitchMove();
	void toggleFast();
	void toggleNoClip();
	void toggleCinematic();
	void toggleBlockBounds();
	void toggleAutoforward();

	// Terraverse: the Planetarium (the session's: shell/planetarium.h) over
	// the whole window, by its key; and whether it's shown, by the key or the page
	void openPlanetarium();
	void closePlanetarium();
	bool planetariumShown();
	void toggleFog();
	void toggleDebug();
	// Terraverse: the world controls' View page (settings view_*), applied as they change
	void applyView();
	struct { bool text = false, wireframe = false, boxes = false; std::string bounds = "off"; } m_view;
	void toggleUpdateCamera();

	void increaseViewRange();
	void decreaseViewRange();
	void toggleFullViewRange();
	void checkZoomEnabled();

	void updateCameraDirection(CameraOrientation *cam, float dtime);
	void updateCameraOrientation(CameraOrientation *cam, float dtime);
	bool getTogglableKeyState(GameKeyType key, bool toggling_enabled, bool prev_key_state);
	void updatePlayerControl(const CameraOrientation &cam);
	void updatePauseState();
	void step(f32 dtime);
	void processClientEvents(CameraOrientation *cam);
	void updateCameraMode(); // call after changing it
	bool bodyIsLoose(LocalPlayer &player) const; // Terraverse
	bool sneakNow(LocalPlayer &player);
	bool m_crouch = false, m_prone = false;
	bool m_crouch_key = false, m_prone_key = false, m_run_key = false, m_jump_key = false;
	u64 m_crouch_since = 0; // ms: when the key went down; 0 while it's up
	void updateCameraOffset();
	void updateCamera(f32 dtime);
	void updateSound(f32 dtime);
	void processPlayerInteraction(f32 dtime, bool show_hud);
	/*!
	 * Returns the object or node the player is pointing at.
	 * Also updates the selected thing in the Hud.
	 *
	 * @param[in]  shootline         the shootline, starting from
	 * the camera position. This also gives the maximal distance
	 * of the search.
	 * @param[in]  liquids_pointable if false, liquids are ignored
	 * @param[in]  pointabilities    item specific pointable overriding
	 * @param[in]  look_for_object   if false, objects are ignored
	 * @param[in]  camera_offset     offset of the camera
	 * @param[out] selected_object   the selected object or
	 * NULL if not found
	 */
	PointedThing updatePointedThing(
			const core::line3d<f32> &shootline, bool liquids_pointable,
			const std::optional<Pointabilities> &pointabilities,
			bool look_for_object, const v3s16 &camera_offset);
	void handlePointingAtNothing(const ItemStack &playerItem);
	void handlePointingAtNode(const PointedThing &pointed,
			const ItemStack &selected_item, const ItemStack &hand_item, f32 dtime);
	void handlePointingAtObject(const PointedThing &pointed, const ItemStack &playeritem,
			const ItemStack &hand_item, const v3f &player_position, bool show_debug);
	void handleDigging(const PointedThing &pointed, const v3s16 &nodepos,
			const ItemStack &selected_item, const ItemStack &hand_item, f32 dtime);
	void updateFrame(RunStats *stats, f32 dtime,
			const CameraOrientation &cam);
	void drawScene(RunStats *stats);

	// Misc
	void showOverlayMessage(const char *msg, float dtime, int percent,
			float *indef_pos = nullptr);


	static void settingChangedCallback(const std::string &setting_name, void *data);
	void readSettings();

	inline float getAxisValue(GameKeyType k)
	{
		return input->getAxisValue(k);
	}
	inline bool isKeyDown(GameKeyType k)
	{
		return input->isKeyDown(k);
	}
	inline bool wasKeyDown(GameKeyType k)
	{
		return input->wasKeyDown(k);
	}
	inline bool wasKeyPressed(GameKeyType k)
	{
		return input->wasKeyPressed(k);
	}
	inline bool wasKeyReleased(GameKeyType k)
	{
		return input->wasKeyReleased(k);
	}

#ifdef __ANDROID__
	void handleAndroidChatInput();
#endif

private:
	struct Flags {
		bool disable_camera_update = false;
		/// 0 = no debug text active, see toggleDebug() for the rest
		int debug_state = 0;
	};

	void pauseAnimation();
	void resumeAnimation();

	// ClientEvent handlers
	void handleClientEvent_None(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_PlayerDamage(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_PlayerForceMove(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_DeathscreenLegacy(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_ShowFormSpec(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_HandleParticleEvent(ClientEvent *event,
		CameraOrientation *cam);
	void handleClientEvent_HudAdd(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_HudRemove(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_HudChange(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_SetSky(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_SetSun(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_SetMoon(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_SetStars(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_OverrideDayNightRatio(ClientEvent *event,
		CameraOrientation *cam);
	void handleClientEvent_CloudParams(ClientEvent *event, CameraOrientation *cam);
	void handleClientEvent_UpdateCamera(ClientEvent *event, CameraOrientation *cam);

	bool nodePlacement(const ItemDefinition &selected_def, const ItemStack &selected_item,
		const v3s16 &nodepos, const v3s16 &neighborpos, const PointedThing &pointed,
		const NodeMetadata *meta);
	static const ClientEventHandler clientEventHandler[CLIENTEVENT_MAX];

	f32 getSensitivityScaleFactor() const;

	InputHandler *input = nullptr;

	Client *client = nullptr;
	Server *server = nullptr;

	ClientDynamicInfo client_display_info{};
	float dynamic_info_send_timer = 0;

	IWritableTextureSource *texture_src = nullptr;
	IWritableShaderSource *shader_src = nullptr;

	// When created, these will be filled with data received from the server
	IWritableItemDefManager *itemdef_manager = nullptr;
	NodeDefManager *nodedef_manager = nullptr;
	std::unique_ptr<ItemVisualsManager> m_item_visuals_manager;

	std::unique_ptr<ISoundManager> sound_manager; // Luanti's, a dummy: the client's sound packets (sprint 163, step 7)
	std::unique_ptr<Hearing> m_hearing;           // Terraverse: what's heard (sprint 163); none with no sound device

	EventManager *eventmgr = nullptr;
	QuicktuneShortcutter *quicktune = nullptr;

	const figure::Library &m_motion; // Terraverse: the moves its figures play (the launcher's)
	std::unique_ptr<GameUI> m_game_ui;
#if USE_SHELL
	std::unique_ptr<shell::Session> m_shell_session;
	std::unique_ptr<dig::Digging> m_digging; // Terraverse: the shovel (sprint 124)
	std::unique_ptr<field::Hands> m_field; // Terraverse: the quarter grid's plants broken and sown (sprint 171)
	std::unique_ptr<arms::Firing> m_firing;  // Terraverse: guns, grenades, detonators (sprint 154)
	std::unique_ptr<magic::Casting> m_casting; // Terraverse: spells (sprint 184)
	std::unique_ptr<cut::Cutting> m_cutting; // Terraverse: blocks placed and carved by parts (sprint 192)
	std::unique_ptr<keys::Taken> m_taken;  // Terraverse: the game's keys a mod took (sprint 187)
	Gathering m_gathering;                 // Terraverse: F held picks up what lies round the feet
	std::unique_ptr<cut::Chopping> m_chopping; // Terraverse: an axe dug at a standing tree chops it (sprint 152)
	// Terraverse: this world hosted for friends (src/online/host.h); null otherwise.
	// Holds the server's socket handle, so it goes before the server does.
	std::unique_ptr<online::Host> m_online_host;
	std::unique_ptr<online::Listed> m_online_listed; // the hosted world, for this machine
	// Terraverse: joining a friend's world: how to say a failed connection
	online::Launch::Kind m_online_kind = online::Launch::Kind::Offline;
	std::string m_online_unreachable;
#endif
	MapDrawControl *draw_control = nullptr;
	Camera *camera = nullptr;
	std::unique_ptr<WorldView> m_world_view; // Terraverse: the world as it's seen (sprint 126)
	std::unique_ptr<Flight> m_flight; // Terraverse: a fixed flight for measuring, when the config asks (views/game/flight)
	std::unique_ptr<Shots> m_shots; // Terraverse: fixed pictures for judging the look, when the config asks (views/game/shots)
	std::unique_ptr<film::Film> m_film; // Terraverse: a shot, the camera a mod's or a film's (sprint 207: app/film)
	std::unique_ptr<boot::Frames> m_frames; // Terraverse: a fixed far-view frame scenario (perf_frames)
	std::unique_ptr<boot::Watch> m_boot; // Terraverse: how long the world took to be there, when the config asks (perf_boot)
	std::unique_ptr<FigureInspect> m_figure_inspect; // Terraverse: your figure in the debugger's Body tab (sprint 130)
	std::unique_ptr<gpu::Clock> gpu_clock; // Terraverse: the GPU's time by part of the frame (the debugger)
	// Terraverse: the planet viewer, while it's open (it takes the input)
	bool m_planetarium_alone = false;   // opened by its key (no screen over it): its key and Esc close it
	bool m_planetarium_closing = false; // asked from the input callback: closed next frame
	// Terraverse: the tools in hand (sprint 45): out (dig and place make
	// strokes, the wheel sizes them), which, and how big (sixteenths)
	Hand m_hand;
	// the focus view, while it's open (sprint 46)
	std::optional<Hold> m_hold;
	// Terraverse: when the held object's pose was last sent, and what
	f32 m_pose_age = 0;
	std::optional<Hold::Pose> m_pose_sent;
	// Terraverse: a new object of ours, to focus when it arrives (or, a
	// paste, to carry: sprint 74; pulled off the workpiece, 77)
	std::optional<std::pair<u16, workshop::Handed>> m_awaited;
	// Terraverse: where a part was pressed to pull it off (sprint 77):
	// it's carried from there, by that point, when it arrives
	std::optional<v3f> m_pulled_at;
	// Terraverse: a part to be saved (Ctrl+S: its object and part), while
	// the page asks its name
	std::optional<std::pair<u16, u64>> m_naming;
	// Terraverse: the other button stopped a stroke (sprint 75): not a
	// turn or a menu till it's let go
	bool m_place_spent = false;
	// What the tools are pointed at (sprint 47): the world (piece 0, frame
	// the world's) or a piece in its own grid; the node, point (BS) and
	// face in that frame.
	struct Aim
	{
		u16 piece; // the machine's object id; 0: the world
		u64 part;  // which of its parts
		core::matrix4 frame; // the frame's coordinates (BS) to the world's
		v3s16 node;
		v3f point;
		v3s16 normal;
	};
	std::optional<Aim> aimAt(const PointedThing &pointed) const;
	// the ray in each of machine `id`'s parts' grids: the nearest hit
	std::optional<Aim> aimAtPiece(u16 id) const;
	// the stroke a click would make there, or a drag to `to`
	std::optional<sculpt::Stroke> strokeAt(const Aim &aim, sculpt::Act act,
			std::optional<shape::Sixteenth> to = std::nullopt) const;
	// a shape drawn (sprints 50, 55): pressed on a face, its footprint
	// dragged out on it (none: still a click); let go, it's pulled out of
	// the face (or into it) as the cursor goes, and a click puts it there.
	// A face pulled: its flat stretch, pulled as it's held.
	struct Draw
	{
		Aim start;
		std::optional<shape::Sixteenth> to;
		bool pulling = false;
		s32 deep = 1; // sixteenths, out of the face (in, < 0)
		std::optional<shape::Sixteenth> pull_from; // a face pulled: its stretch's first corner
		bool clicked = false; // let go before it was dragged: the footprint's ended by a click
		u64 pressed_at = 0;   // ms: a press let go quickly is a click, however the mouse moved
		bool pull = false;    // Shift held as it began: a flat face pulled (sprint 65)
		std::optional<u64> socket; // begun on the workpiece's socket: the part grown out of it
	};
	// the brush as it acts now: Shift pulls with Add or Cut (sprint 65)
	const Hand::BrushKind &brushNow() const;
	// what a stroke would begin on: a socket of the workpiece, creating
	// (m_aimed_socket), else aimAt
	std::optional<Aim> aimFor(const PointedThing &pointed);
	std::optional<u64> m_aimed_socket;
	const piece::Machine::Socket *socketOf(u16 object, u64 id) const;
	// the socket across a stroke's mirror from `k` (made with it), if there's one
	const piece::Machine::Socket *mirrorSocket(u16 object, const piece::Machine::Socket &k,
			const sculpt::Stroke::Mirror &mirror) const;
	// the stroke it's come to, pulled as far as it's been
	std::optional<sculpt::Stroke> drawn(const Draw &draw) const;
	// how far along the start's normal the cursor's ray comes nearest
	// (sixteenths, signed)
	s32 pullDepth(const Draw &draw) const;
	// the flat stretch of face a press on `aim` is on: its corners (none:
	// it's not a face of anything)
	std::optional<std::pair<shape::Sixteenth, shape::Sixteenth>> flatFace(const Aim &aim) const;
	std::optional<Draw> m_draw;
	// where this frame's ray meets the drawn shape's face, as a sixteenth;
	// none where it's the one it started on, or doesn't meet the face
	std::optional<shape::Sixteenth> dragTo(const Draw &draw) const;
	void handleTools(const PointedThing &pointed);
	// one of the page's rail's asks (Hand::Ask), or a key's
	void handleAsk(const Hand::Ask &ask, const PointedThing &pointed);
	// Terraverse: a box seen through, where something would go (sprint 123: a member held)
	void showSolid(v3s16 node, const aabb3f &box, video::SColor colour, v3s16 camera_offset);
	// Terraverse: a box about a node's centre (BS) as its corners in the scene, as the node's drawn (none: not placed)
	std::optional<std::array<v3f, 8>> sceneCorners(v3s16 node, const aabb3f &box, v3s16 camera_offset);
	// Terraverse: what's being dug where it isn't a whole block's faces, cracked over (hud/cracks.h): its node, its
	// boxes about its centre (BS), the crack's frame. None: the map's crack, or none
	struct Crack
	{
		v3s16 node;
		aabb3f dug;                // what's dug, about its node's centre (BS)
		std::vector<aabb3f> solid; // what's solid in it, the same
		int frame;
	};
	// What's solid within `dug` (about `node`'s centre, BS): the boxes of the blocks it's in and of the ground rising
	// into it from under, cut to it
	std::vector<aabb3f> solidIn(v3s16 node, const aabb3f &dug);
	std::optional<Crack> m_crack;
	// Terraverse: the node last broken at once (2026-12-22): holding dig, the next such breaks as soon as it's
	// looked at, as Minecraft's do; only that node again waits out the delay
	std::optional<v3s16> m_instant_dug;
	void showGhost(const Aim &aim, const sculpt::Stroke &stroke, v3s16 camera_offset);
	core::line3d<f32> m_pointed_from; // this frame's shootline
	// a button held off a held object: dragged, it turns it (on the
	// handle's disc or ring, about theirs; elsewhere about the up, moved
	// across, or the right)
	struct Drag
	{
		bool held = false;
		v2s32 start;
		std::optional<Hold::Grip> grip;
		bool across = false; // off the handle: the first move was across
		bool turned = false; // it's turned something: not a click
		bool place = false;  // the other button's (a click of it: the part's menu)
	} m_drag;
	// an object's menu (sprint 71), opened by right-clicking it: buttons
	// standing in the world at the face, picked by looking and clicking.
	// On the workpiece, its joints first (one looked at is shown where
	// it'd be); then what's done with it; then its part's.
	struct Menu
	{
		// Travel, Firmness: a sprung joint's spring, a step of its table (sprint 75)
		enum class Do : u8 { Socket, Relink, Unjoint, Sit, Focus, Carry, Upright, Edit, Detach, Bare, Delete, Travel, Firmness };
		struct Button
		{
			const char *label;
			Do does;
			piece::Joint joint; // a socket's, or the joint set
			int row;
			bool on; // what it is now (a joint's kind, the part being edited)
			u8 step = 0; // a spring's
		};
		u16 object;
		u64 part; // the part right-clicked
		piece::Machine::Face face;
		std::optional<piece::Machine::Link> link; // a joint by where it was clicked
		std::optional<u64> socket; // a socket by where it was clicked
		std::vector<Button> buttons;
		v3f at, normal;  // BS, the world's: where it was clicked, out of the face
		v3f u, w, facing; // its plane: across (level), up; toward the player
		int lit = -1;     // the button looked at
		bool armed = false; // delete clicked once: again deletes
	};
	std::optional<Menu> m_menu;
	// what's let go and drawn rolling where the client has it (Body::coasting)
	std::set<u16> m_coasting;
	void openMenu(const Aim &aim);
	// drawn, the one looked at lit; a click picks it, or off them closes it
	void menuStep(f32 dtime);
	// a joint's sign at `at` about `axis` (BS, the world's), `scale` its size
	// where the workpiece is heavy and lifted (sprint 103), asked a few times a second
	void showBalance(GenericCAO &obj, v3s16 camera_offset);
	struct
	{
		u16 object = 0;
		u64 asked_ms = 0;
		std::optional<physics::Balance> balance;
	} m_balance;
	void jointSign(v3f at, v3f axis, piece::Joint joint, video::SColor colour, f32 scale = 1);
	void faceMenu(Menu &m) const;
	// a sprung joint's spring, its travel and firmness, on rows `row` and the next
	static void springRows(Menu &m, int row);
	// Terraverse: a seat or engine held, its place on what's looked at
	// outlined, right-click fits it (sprint 73); true while it's shown
	bool fitStep(u16 lit);
	// Terraverse: building, the floor's block grid round the player (sprint 73)
	void gridStep();
	bool m_fit_shown = false;
	static const std::pair<piece::Joint, int> JOINT_ROWS[size_t(piece::Joint::Count)];
	// a joint or socket of the workpiece, where it is (BS, the world's)
	struct JointAt
	{
		std::optional<piece::Machine::Link> link; // a joint between two parts; else a socket
		u64 socket;
		v3f at, axis;
		piece::Joint joint;
		bool operator==(const JointAt &o) const
		{
			return link.has_value() == o.link.has_value() && socket == o.socket
					&& (!link || (link->a == o.link->a && link->b == o.link->b && link->joint == o.link->joint));
		}
		bool operator!=(const JointAt &o) const { return !(*this == o); }
	};
	// the one looked at (the tools away, on the bench), and the last said
	std::optional<JointAt> m_hover_joint, m_hover_said;
	void hoverJoints(GenericCAO &obj);
	void openJointMenu(const JointAt &j);
	std::optional<Aim> socketAim(u16 object, u64 socket) const;
	// a part clicked to select
	void selectPart(const Aim &aim);
	void closeMenu();
	// the cursor free (Tab): the view stays, clicks go where it points
	bool m_cursor = false;
	// the workbench's frame: its handle turned, its pose said
	void benchStep(f32 dtime);
	// a machine's sockets, drawn
	void showSockets(GenericCAO &obj, bool lit) const;
	// a part's words over it: its material, its joints
	void labelPart(GenericCAO &obj, u64 id);
	// the socket looked at (of anything in reach): its object and id
	std::optional<std::pair<u16, u64>> socketAt() const;
	// the held object's turning handle, drawn
	void showHandle(v3s16 camera_offset);
	// an object grabbed (the tools away) and carried as the button's held,
	// as far along the look as it was grabbed (sprint 54); pointed at
	// another's face, where it'd go on it: let go, it's joined there
	struct Carry
	{
		u16 object;
		f32 distance; // from the eye to where it was grabbed (BS)
		v3f offset;   // its origin from where it was grabbed (BS), in the view's right, up and forward
		v3f rotation; // as it was grabbed
		f32 yaw;      // the player's, as it was grabbed: it turns as they do
		f32 age;      // since its pose was last sent
		bool sticky = false; // let go on a click, not as the button's let go (a paste)
		struct Snap
		{
			u16 object;              // what it'd go on
			piece::Machine::Face on; // their face (none of it, onto a socket)
			piece::Machine::Face mine;
			std::optional<u64> socket; // their socket it'd go on
			v3f aim = {}; // where on their face it's aimed (their sixteenths)
		};
		std::optional<Snap> snap = std::nullopt;
		// asked since it was last moved (sprint 77): quarters about the
		// up (E) and tipped toward the player (Q)
		int turn_asked = 0, tilt_asked = 0;
		// fitted to something: the quarters it's spun about the joint
		u8 spin = 0;
		// where it's drawn, fitted (BS position, rotation in degrees)
		std::optional<std::pair<v3f, v3f>> fitted = std::nullopt;
	};
	std::optional<Carry> m_carry;
	// the view's own ways (BS-free unit vectors)
	struct View
	{
		v3f right, up, forward;
	};
	static View view(v3f look);
	// the object pointed at in the world, lit
	u16 m_lit = 0;
	std::optional<u64> m_lit_part; // the part of it looked at
	void handleCarry(const PointedThing &pointed, f32 dtime);
	// a carry begun, of `object` held at `hit` (BS); `sticky`: carried
	// till the next click (a paste), not while the button's down
	void startCarry(u16 object, v3f hit, bool sticky);
	// Terraverse: grabbing (sprint 68): a point of an object pressed on,
	// pulled toward the hand (as far off as it was, nearer or further by
	// the wheel) as hard as a person, here at once and on the server
	struct Grab
	{
		u16 object;
		v3f point;    // BS, in its frame
		f32 distance; // BS, from the eye
		f32 age;      // s since the grip was last sent
	};
	std::optional<Grab> m_grab;
	void handleGrab(const PointedThing &pointed, f32 dtime);
	// Terraverse: driving (sprint 69): sat in a machine's seat
	// (right-click it), W/S forward and back, A/D steer, Space brakes,
	// Shift gets up
	struct Driving
	{
		u16 object;
		f32 age; // s since the controls were last sent
		SeatKeys keys;
	};
	std::optional<Driving> m_driving;
	u16 m_get_in = 0; // F pressed on this machine, to sit in it
	void handleDrive(const PointedThing &pointed, f32 dtime);
	void showTool();
	// an object's middle in its own grid (node coordinates); nothing if
	// it's not an object (or gone)
	std::optional<v3f> pieceMiddle(u16 id) const;
	// how far its design reaches from `middle` (nodes)
	f32 pieceRadius(u16 id, v3f middle) const;
	// where a part of a machine sits in it
	const piece::Pose &partPose(u16 id, u64 part) const;
	// holding a machine, the part picked to work on alone; none: all of it
	std::optional<u64> m_part;
	void pickPart(std::optional<u64> part);
	piece::Machine::Face faceOf(const Aim &aim) const;
	// what a socket's mirrored across: the workbench machine's middle, if mirrored
	std::optional<sculpt::Stroke::Mirror> machineMirror() const;
	// Terraverse: the axis mirroring mirrors across, chosen once when it's
	// turned on and kept (sprint 68: it was the screen's right at each
	// stroke, so it flipped as the player walked round); in the machine's
	// grid while one's held, else the world's. Alt+= steps it on.
	struct MirrorPlane
	{
		u16 object; // what it's in (0: the world)
		int axis;
	};
	mutable std::optional<MirrorPlane> m_mirror_plane; // chosen at the first stroke, which only looks
	int mirrorAxis(u16 object, int now) const;
	// a machine's axis left to right of its front: what it's mirrored across
	int sideAxis(u16 object) const;
	void stepMirror();
	// a click in a mode that isn't drawing, on what's aimed at
	// opens the focus view on what's pointed at, or closes it
	// the focus on an object: held while it's open, let go when it closes
	void focusOn(u16 id);
	void closeFocus();
	void toggleFocus();
	// the ghost's outline (world sixteenths), and the stroke it's of
	std::optional<sculpt::Stroke> m_ghost_of;
	bool m_ghost_shown = false; // a stroke's ghost drawn this frame: seen through the ground
	std::vector<std::pair<v3s32, v3s32>> m_ghost;
	Hud *hud = nullptr;

	// Map server hud ids to client hud ids
	std::unordered_map<u32, u32> m_hud_server_to_client;

	GameRunData runData;
	Flags m_flags;

	/* 'cache'
	   This class does take ownership/responsibily for cleaning up etc of any of
	   these items (e.g. device)
	*/
	IrrlichtDevice             *device;
	RenderingEngine            *m_rendering_engine;
	video::IVideoDriver        *driver;
	scene::ISceneManager       *smgr;
	volatile std::sig_atomic_t *kill;
	GameErrorData              *errordata;
	PausedNodesList             paused_animated_nodes;

	bool simple_singleplayer_mode;
	/* End 'cache' */

	IntervalLimiter profiler_interval;

	/*
	 * TODO: Local caching of settings is not optimal and should at some stage
	 *       be updated to use a global settings object for getting thse values
	 *       (as opposed to the this local caching). This can be addressed in
	 *       a later release.
	 */
	bool m_cache_doubletap_jump;
	bool m_cache_toggle_sneak_key;
	bool m_cache_toggle_aux1_key;
	bool m_cache_enable_noclip;
	bool m_cache_enable_free_move;
	f32  m_cache_mouse_sensitivity;
	f32  m_repeat_place_time;
	f32  m_repeat_dig_time;
	f32  m_cache_cam_smoothing;

	bool m_invert_mouse;
	bool m_enable_hotbar_mouse_wheel;
	bool m_invert_hotbar_mouse_wheel;

	bool m_first_loop_after_window_activation = false;
	bool m_camera_offset_changed = false;
	bool m_game_focused = false;

	bool m_does_lost_focus_pause_game = false;

	// if true, (almost) the whole game is paused
	// this happens in pause menu in singleplayer
	bool m_is_paused = false;

#ifdef __ANDROID__
	bool m_android_chat_open = false;
#endif

	float m_shutdown_progress = 0.0f;
};
