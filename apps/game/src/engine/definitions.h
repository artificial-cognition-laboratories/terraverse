// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/platform/base/gamedef.h"

namespace engine {

struct World;

/*
	The world's definitions as the engine's older code asks for them (IGameDef): its items, blocks and recipes, a
	name never registered given a stand-in block, and what records changes, if anything does. Each a world's
	own, so nothing it builds needs the server.
*/
class Definitions : public IGameDef
{
public:
	struct Opts
	{
		World &world;
	};
	explicit Definitions(Opts o) : o(o) {}

	IItemDefManager *getItemDefManager() override;
	const NodeDefManager *getNodeDefManager() override;
	ICraftDefManager *getCraftDefManager() override;
	u16 allocateUnknownNodeId(const std::string &name) override;
	IRollbackManager *getRollbackManager() override { return recorder; }
	bool isClient() override { return false; }

	// What records who changed what (the server's rollback, when it's on): none, by default.
	IRollbackManager *recorder = nullptr;

private:
	Opts o;
};

} // namespace engine
