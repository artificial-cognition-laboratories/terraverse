// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <map>
#include <string>

class NodeDefManager;
class IItemDefManager;
class IWritableTextureSource;
struct GameParams;
struct ItemDefinition;
namespace video { class IVideoDriver; class IImage; }

namespace bake {

/*
	What a server's blocks and items are drawn as, made once when it's prepared (sprint 198), so the
	game only reads: every texture written as a recipe (`stone.png^[multiply:…`) composed into a plain
	file, and every item's pictures for the page (its icon, a cube's three faces) at the size the page
	shows them. Into `dir` (the server folder's .terra/assets):
	- bake--<hash>.png, a texture; bake--ui-<hash>.png, a picture for the page (named by their bytes);
	- assets.json, what the server reads: { version, textures: { recipe: file } };
	- bake--ui.json, sent to clients: { item: { icon, faces: { top, bottom, side } | null } }.
	Main thread; composing is the texture source's, as a client's would be.
*/
class Assets
{
public:
	struct Opts {
		video::IVideoDriver &driver;
		IWritableTextureSource &tsrc;
		const NodeDefManager &ndef;
		IItemDefManager &idef;
		std::string dir;
	};
	explicit Assets(Opts o);

	struct Written { size_t textures = 0; size_t pictures = 0; };
	// Everything drawn and written; throws (BaseException) naming the item and texture that can't be.
	Written write();

private:
	// A recipe's plain file, composed and written once.
	std::string texture(const std::string &recipe, const std::string &whose);
	// A picture for the page: `texture` as it's drawn, its first frame, no wider than the page shows.
	std::string picture(const std::string &texture, const std::string &whose);
	Json::Value ui(const ItemDefinition &def);
	// `image` written into dir as <prefix><hash>.png: its name. Drops it.
	std::string put(video::IImage *image, const std::string &prefix);

	Opts m_opts;
	std::map<std::string, std::string> m_textures; // recipe → file
	std::map<std::string, std::string> m_pictures; // texture → file
	size_t m_written_pictures = 0;
};

// `terraverse --bake --server-folder <folder>`: the server's content booted with no window (the NULL driver),
// as terra prepare runs it, and baked into its .terra/assets (the game's own server folder when none's given).
// Throws what stops it.
void run(const GameParams &params);

// The name a baked asset index is kept under, and the version it's written in.
constexpr const char *INDEX = "assets.json";
constexpr const char *UI_INDEX = "bake--ui.json";
constexpr int VERSION = 1;

} // namespace bake
