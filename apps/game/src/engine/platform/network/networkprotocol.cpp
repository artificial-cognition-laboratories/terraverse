// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/platform/network/networkprotocol.h"


/*
	PROTOCOL VERSION < 37:
		Until (and including) version 0.4.17.1
	PROTOCOL VERSION 37:
		Redo detached inventory sending
		Add TOCLIENT_NODEMETA_CHANGED
		New network float format
		ContentFeatures version 13
		Add full Euler rotations instead of just yaw
		Add TOCLIENT_PLAYER_SPEED
		[bump for 5.0.0]
	PROTOCOL VERSION 38:
		Incremental inventory sending mode
		Unknown inventory serialization fields no longer throw an error
		Mod-specific formspec version
		Player FOV override API
		"ephemeral" added to TOCLIENT_PLAY_SOUND
	PROTOCOL VERSION 39:
		Updated set_sky packet
		Adds new sun, moon and stars packets
		Minimap modes
	PROTOCOL VERSION 40:
		TOCLIENT_MEDIA_PUSH changed, TOSERVER_HAVE_MEDIA added
	PROTOCOL VERSION 41:
		Added new particlespawner parameters
		[scheduled bump for 5.6.0]
	PROTOCOL VERSION 42:
		TOSERVER_UPDATE_CLIENT_INFO added
		new fields for TOCLIENT_SET_LIGHTING and TOCLIENT_SET_SKY
		Send forgotten TweenedParameter properties
		[scheduled bump for 5.7.0]
	PROTOCOL VERSION 43:
		"start_time" added to TOCLIENT_PLAY_SOUND
		place_param2 type change u8 -> optional<u8>
		[scheduled bump for 5.8.0]
	PROTOCOL VERSION 44:
		AO_CMD_SET_BONE_POSITION extended
		Add TOCLIENT_MOVE_PLAYER_REL
		Move default minimap from client-side C++ to server-side builtin Lua
		[scheduled bump for 5.9.0]
	PROTOCOL VERSION 45:
		Minimap HUD element supports negative size values as percentages
		[bump for 5.9.1]
	PROTOCOL VERSION 46:
		Move default hotbar from client-side C++ to server-side builtin Lua
		Add shadow tint to Lighting packets
		Add shadow color to CloudParam packets
		Move death screen to server and make it a regular formspec
			The server no longer triggers the hardcoded client-side death
			formspec, but the client still supports it for compatibility with
			old servers.
		Rename TOCLIENT_DEATHSCREEN to TOCLIENT_DEATHSCREEN_LEGACY
		Rename TOSERVER_RESPAWN to TOSERVER_RESPAWN_LEGACY
		Support float animation frame numbers in TOCLIENT_LOCAL_PLAYER_ANIMATIONS
		[scheduled bump for 5.10.0]
	PROTOCOL VERSION 47
		Add particle blend mode "clip"
		[scheduled bump for 5.11.0]
	PROTOCOL VERSION 48
		Add compression to some existing packets
		[scheduled bump for 5.12.0]
	PROTOCOL VERSION 49
		Support of showing a player inventory using 'core.show_formspec'
		[scheduled bump for 5.13.0]
	PROTOCOL VERSION 50
		Support for TOCLIENT_SPAWN_PARTICLE_BATCH
		[scheduled bump for 5.14.0]
	PROTOCOL VERSION 51
		Only send first frame of animated item/wield images to older client
		[scheduled bump for 5.15.0]
	PROTOCOL VERSION 52
		Added "skip_wield_anim" to TOCLIENT_INVENTORY
		Type of TOCLIENT_HUDADD `size` changed from v2s32 to v2f
		[scheduled bump for 5.16.0]
	PROTOCOL VERSION 53
		Added optional "do_interpolate_rotation" u8 to AO_CMD_UPDATE_POSITION
		[scheduled bump for 5.17.0]
	PROTOCOL VERSION 54
		Send 'en' translation files to clients as a fallback
		[scheduled bump for 5.18.0]
	PROTOCOL VERSION 55 (Terraverse)
		TOCLIENT_UI, TOSERVER_UI: the page's UI channel
		TOCLIENT_SET_SKY: trailing solar { on, latitude, declination }
	PROTOCOL VERSION 56 (Terraverse)
		TOCLIENT_HORIZON: the world code and biome blocks, for the far view
	PROTOCOL VERSION 57 (Terraverse)
		TOCLIENT_ALOFT: where the player is over the planet, from space
	PROTOCOL VERSION 58 (Terraverse)
		AUTH_MECHANISM_TICKET, TOSERVER_TICKET: friends join with an ArcLabs
		ticket (src/online/gate.h), and must run the host's build
	PROTOCOL VERSION 59 (Terraverse)
		TOCLIENT_PLANET: the world is a planet, and its size
	PROTOCOL VERSION 60 (Terraverse)
		TOCLIENT_ALOFT gone (space bubbles: orbit is flight over the planet)
	PROTOCOL VERSION 61 (Terraverse)
		TOCLIENT_PLANET carries the world's sphere mapping version
	PROTOCOL VERSION 62 (Terraverse)
		TOCLIENT_PLANET gone (the cube-sphere net: every planet is an atlas)
	PROTOCOL VERSION 63 (Terraverse)
		TOCLIENT_WINDOW: the planet's tiles in the map (planet::Atlas::window)
	PROTOCOL VERSION 64 (Terraverse)
		TOCLIENT_ATLAS: every body's code; TOCLIENT_WINDOW: a tile's body
	PROTOCOL VERSION 65 (Terraverse)
		Map format 30: cut nodes' shapes; TOSERVER_SCULPT, TOSERVER_UNDO, TOCLIENT_SHAPE
	PROTOCOL VERSION 66 (Terraverse)
		Pieces: object property `piece`, visual "piece"; TOSERVER_SCULPT
		names a piece (object id) or the world (0); TOSERVER_PIECE_NEW
	PROTOCOL VERSION 67 (Terraverse)
		A piece's text is TFP2 (an id, ghost or real); TOSERVER_BLUEPRINT_SAVE,
		TOSERVER_BLUEPRINT_PLACE, TOSERVER_PIECE_REAL, TOCLIENT_BLUEPRINTS
	PROTOCOL VERSION 68 (Terraverse)
		Objects: the `piece` property is an object's text (TFO1: design and
		built); TOSERVER_PIECE_NEW has no position; TOSERVER_PIECE_REAL gone,
		TOSERVER_OBJECT_HOLD, TOSERVER_OBJECT_TURN, TOCLIENT_HELD
	PROTOCOL VERSION 69 (Terraverse)
		TOSERVER_OBJECT_TURN gone, TOSERVER_OBJECT_POSE: the holder poses it;
		TOSERVER_SCULPT's footprint dragged; TOSERVER_HOLLOW. Machines (TFM1):
		TOSERVER_SCULPT and TOSERVER_HOLLOW name a part, TOSERVER_SCULPT acts
		(cut, add, paint) and grows parts; TOSERVER_LINK, TOSERVER_JOIN,
		TOSERVER_PART; sockets (TFM3): TOSERVER_SOCKET, TOSERVER_PLUG
	PROTOCOL VERSION 70 (Terraverse)
		Machines move by physics (sprint 57): AO_CMD_SET_PARTS, where each of a
		machine's rigid groups is in its first's (a wheel's turn)
	PROTOCOL VERSION 71 (Terraverse)
		The player's body (sprint 58): TOCLIENT_MATERIALS; TOSERVER_OBJECT_HOLD's
		u8 is how it's held: 0 let go, 1 held still (the bench), 2 carried
	PROTOCOL VERSION 72 (Terraverse)
		Pushing (sprint 61): TOSERVER_OBJECT_PUSH, what a player's body gave
		an object it walked into (theirs is held where the server has it)
	PROTOCOL VERSION 73 (Terraverse)
		Joints (sprint 63): a joint's u8 is 0 fixed, 1 rotary (free: what
		was "hinge"), 2 hinge (between stops)
	PROTOCOL VERSION 74 (Terraverse)
		Fitting (sprint 64): TOSERVER_JOIN and TOSERVER_PLUG end in a u8
		spin, quarter turns about the joining axis; TOSERVER_PLUG_AGAIN
	PROTOCOL VERSION 75 (Terraverse)
		Parts (sprint 65): a round stroke's footprint is dragged from its
		middle out (sculpt::Stroke::cells)
	PROTOCOL VERSION 76 (Terraverse)
		Grabbing (sprint 68): TOSERVER_OBJECT_GRAB
	PROTOCOL VERSION 77 (Terraverse)
		Driving (sprint 69): TOCLIENT_MATERIALS gives each its role and
		torque; TOSERVER_DRIVE
	PROTOCOL VERSION 78 (Terraverse)
		Build mode (sprint 70): a machine's text is TFM4, ending in its
		front
	PROTOCOL VERSION 79 (Terraverse)
		Vehicles (sprint 73): joints that steer and are driven (new
		numbers where a joint's kind is sent); TOSERVER_DRIVE has no
		facing (the seat's front is ahead)
	PROTOCOL VERSION 80 (Terraverse)
		Copy and paste (sprint 74): TOSERVER_CLIPBOARD; TOSERVER_BLUEPRINT_SAVE
		names a part; TOCLIENT_HELD says whether it's to be carried
	PROTOCOL VERSION 81 (Terraverse)
		Suspension (sprint 75): a machine's text is TFM5 (each joint's
		spring), the sprung joint; TOSERVER_LINK ends in the spring;
		TOSERVER_HOLLOW ends in rounded; frame, truss and beam tools
	PROTOCOL VERSION 82 (Terraverse)
		Parts (sprint 76): a sprung joint's hub is a body of its own (the
		rigid groups changed); a machine's text may end in its plug
	PROTOCOL VERSION 83 (Terraverse)
		Assembly (sprint 77): a plug may end in the face it hung by;
		TOSERVER_CLIPBOARD pulls a part off; TOCLIENT_HELD says how it's handed
	PROTOCOL VERSION 84 (Terraverse)
		Engines (sprint 78): TOCLIENT_MATERIALS gives a motor's power and
		rpm, not its torque; TOSERVER_UPRIGHT
	PROTOCOL VERSION 85 (Terraverse)
		Flow (sprint 80): the player's keys carry pour (bit 10)
	PROTOCOL VERSION 86 (Terraverse)
		The liquid layer (sprint 81): map format 31 (fills); TOCLIENT_FILL
	PROTOCOL VERSION 87 (Terraverse)
		Fine water (sprint 82): TOCLIENT_STREAM, liquid poured
	PROTOCOL VERSION 88 (Terraverse)
		Ground (sprints 84-85): TOCLIENT_SHAPE's shape is kept as sent, a
		whole one too (frozen ground); its flag is the node uncut
	PROTOCOL VERSION 89 (Terraverse)
		The world on the sphere (sprint 86): TOCLIENT_HORIZON's blocks carry
		no ice (the polar wall is gone); its code is TF6
	PROTOCOL VERSION 90 (Terraverse)
		A body's clock (sprint 107): TOCLIENT_SET_SKY's solar carries turns and at
		Only 90 is accepted on either side.
	PROTOCOL VERSION 100 (Terraverse)
		The ground (sprint 111): TOCLIENT_HORIZON's blocks carry the soil
		kinds (by parent rock and stoniness). Only 100 is accepted on either side.
	PROTOCOL VERSION 101 (Terraverse)
		Small plants (sprint 113): map blocks carry sprigs (serialization 32).
		Only 101 is accepted on either side.
	PROTOCOL VERSION 102 (Terraverse)
		Rivers (sprint 115): TOCLIENT_RIVERS.
	PROTOCOL VERSION 103 (Terraverse)
		TOCLIENT_RIVERS carries the way each block's river runs. Only 103 is accepted on either side.
	PROTOCOL VERSION 104 (Terraverse)
		No client-side Lua (sprint 119): TOCLIENT_CSM_RESTRICTION_FLAGS (0x2A) is gone.
		Only 104 is accepted on either side.
	PROTOCOL VERSION 105 (Terraverse)
		No passwords (sprint 119): AUTH_MECHANISM_LOCAL for a world played alone, TICKET for
		one hosted for friends; the SRP and sudo-mode packets are gone, and TOCLIENT_AUTH_ACCEPT
		no longer carries sudo methods. Only 105 is accepted on either side.
	PROTOCOL VERSION 106 (Terraverse)
		No Lua (sprint 119): a player who dies is sent TOCLIENT_DEATHSCREEN_LEGACY (the
		client's own death screen) and respawns by TOSERVER_RESPAWN_LEGACY; blocks, items and
		entities are the engine's own. Only 106 is accepted on either side.
	PROTOCOL VERSION 107 (Terraverse)
		Map blocks are serialization version 33: they carry their ground's rises (sprint 128).
		Only 107 is accepted on either side.
	PROTOCOL VERSION 108 (Terraverse)
		TOCLIENT_HORIZON carries a plant's leaf block (far forests' canopies, sprint 130).
		Only 108 is accepted on either side.
	PROTOCOL VERSION 109 (Terraverse)
		TOCLIENT_HORIZON no longer carries the old tree species (plants are flora's, sprint 131).
		Only 109 is accepted on either side.
	PROTOCOL VERSION 110 (Terraverse)
		An item's definition ends with its voxels, when it has them: what it is at the world's
		finest grain, drawn in the hand (sprint 132). AO_CMD_SET_HELD: what a player holds, so
		their figure shows it. Only 110 is accepted on either side.
	PROTOCOL VERSION 111 (Terraverse)
		TOCLIENT_RIVERS ends with each grid cell's rise (sprint 134): a river's surface is a
		field the client reads from the world code, its weather blended down its run. Only
		111 is accepted on either side.
	PROTOCOL VERSION 112 (Terraverse)
		An item's definition ends with what it is as a machine's part, when it's one (sprint
		142); a machine's text can hold such parts (TFO2). A player's stance can be sat (10). Only 112 is accepted on either side.
	PROTOCOL VERSION 113 (Terraverse)
		Flying (sprint 143): TOSERVER_DRIVE ends with the rudder and the throttle; a part can be a
		propeller; a machine's text is TFM7, each joint with its control, and a catalogue part's
		in it TFO3, its item and box without its cells; each item definition's a long string (voxels pass 64 KB). Only 113 is accepted on either side.
	PROTOCOL VERSION 114 (Terraverse)
		A catalogue part can be a jet (sprint 144): its definition ends with its thrust, when it's
		one. Only 114 is accepted on either side.
	PROTOCOL VERSIONS 115, 116 (Terraverse): sprint 145's, not written up here.
	PROTOCOL VERSION 117 (Terraverse)
		A machine's text is TFM8 (sprint 152): after its front, the crowns it carries (a felled
		tree's: each one's sprig and its foot's node). Only 117 is accepted on either side.
	PROTOCOL VERSION 118 (Terraverse)
		TOCLIENT_HIT (sprint 155): what a strike took, thrown by the client as chips. Only 118 is
		accepted on either side.
	PROTOCOL VERSION 119 (Terraverse)
		A machine's text is TFM9 (sprint 156): after its crowns, the rods it collides as (a felled
		tree's wood and leaves: each one's ends, radius and density). Only 119 is accepted on either side.
	PROTOCOL VERSION 120 (Terraverse)
		A node's definition carries its sound facts (sprint 163: how its matter's held, its grain, density
		and hardness, derived by the server) in place of its three sound specs. Only 120 is accepted on either side.
	PROTOCOL VERSION 121 (Terraverse)
		Grass (sprint 170): map blocks carry swards (serialization 35), the grass each node of ground keeps.
		Only 121 is accepted on either side.
	PROTOCOL VERSION 122 (Terraverse)
		The quarter grid's plants (sprint 171): map blocks carry plots (serialization 36), TOCLIENT_PLOT,
		TOSERVER_SPOT. Only 122 is accepted on either side.
	PROTOCOL VERSION 123 (Terraverse)
		Plant species (sprint 176): TOCLIENT_HORIZON ends with the world's species table (a long string,
		species::text). Only 123 is accepted on either side.
	PROTOCOL VERSION 124 (Terraverse)
		Creatures (sprint 177): an object's properties end with `creature` (its body: creatures::specimen::line), for
		visual "creature". Only 124 is accepted on either side.
	PROTOCOL VERSION 125 (Terraverse)
		Fruit picked (sprint 178): TOSERVER_PICK. Only 125 is accepted on either side.
	PROTOCOL VERSION 126 (Terraverse)
		The old 2D minimap removed: TOCLIENT_MINIMAP_MODES (0x62) gone, and an object's properties lose
		show_on_minimap. Only 126 is accepted on either side.
	PROTOCOL VERSION 127 (Terraverse)
		Effects made of voxels (sprint 183): TOCLIENT_EFFECT. Only 127 is accepted on either side.
	PROTOCOL VERSION 128 (Terraverse)
		Held things drawn finer (sprint 191): an item's voxels (version 2) carry their grain, 16 or 32 cells a
		metre, and where the hands go on them; TOCLIENT_DAMAGE, a blow's damage shown to who struck it.
	PROTOCOL VERSION 129:
		Rocks are the matter's blends (sprint 192): the horizon's table of rock blocks has 27 now, not 13.
	PROTOCOL VERSION 130:
		Ground tilled (2026-12-22): TOSERVER_SPOT has a verb 2, till, and the cell worked's size after the verb; a
		block's plots carry their tilled spots. Only 130 is accepted on either side.
	PROTOCOL VERSION 131:
		Soils by their rock, and covers (sprint 194): the horizon's soils are a block for each of the 27 rocks,
		each biome says what grows on its soil and how its soil lies, and the soils under each cover follow.
		Only 131 is accepted on either side.
	PROTOCOL VERSION 132:
		Building by quarters (sprint 202): a shape (TOCLIENT_SHAPE, and a block's) is a form byte, then its
		quarters (8 bytes) when it's whole quarters, else every sixteenth (512); map format 37. TOCLIENT_ADDNODE
		carries the node's shape; TOCLIENT_PLACED, what a node holds placed by parts (was its metadata). Only 132
		is accepted on either side.
	PROTOCOL VERSION 133:
		A block's `level` is its rock's grade and a tool's `maxlevel` its own (sprint 204): one short digs slower where
		it couldn't dig at all, so both sides must work the time out alike. Only 133 is accepted on either side.
	PROTOCOL VERSION 134:
		Armour on the figure (sprint 205): an item's definition ends with its fitted pieces (worn::Piece), and
		AO_CMD_SET_WORN says what a player wears. An item's definition also says what it stops as armour
		(gear::Armour). Weapons (sprint 208): and its works (moving::Works); AO_CMD_GUN, AO_CMD_GUARD and AO_CMD_SWING
		say what a player's gun, guard and arm are doing, and TOCLIENT_DAMAGE's flags a critical blow. Voxels may be
		128 cells a metre and 240 a side. Only 134 is accepted on either side.
	PROTOCOL VERSION 135:
		TOCLIENT_HURT (sprint 210): a player hurt told what by, from where and on which part. A creature's object
		property says its temper, a node's definition what station it is and how many
		slots it stores, and what it gives dug. Only 135 is accepted on either side.
*/

const u16 LATEST_PROTOCOL_VERSION = 135;

// See also formspec [Version History] in doc/lua_api.md
const u16 FORMSPEC_API_VERSION = 12;
