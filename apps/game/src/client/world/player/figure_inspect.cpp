// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/figure_inspect.h"
#include "src/client/app/shell/host/inspectors.h"
#include "src/client/world/objects/content_cao.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/player/figure.h"
#include "src/client/world/session/client.h"
#include "library/universe/entities/figure/skeleton.h"
#include <cmath>

FigureInspect::FigureInspect(Opts o) :
	m_inspectors(o.inspectors), m_client(o.client)
{
	shell::Inspectors::Inspector inspector{ [this] { return describe(); },
		[](const std::string &control, const Json::Value &) -> std::optional<std::string> { return "no control " + control; } };
	inspector.tab = "body";
	m_inspectors.add("figure", std::move(inspector));
}

FigureInspect::~FigureInspect()
{
	m_inspectors.remove("figure");
}

Json::Value FigureInspect::describe() const
{
	Json::Value out;
	out["title"] = "Your figure";
	const LocalPlayer *player = m_client.getEnv().getLocalPlayer();
	const GenericCAO *cao = player ? player->getCAO() : nullptr;
	const Figure *shown = cao ? cao->figure() : nullptr;
	out["shown"] = shown != nullptr;
	if (!shown)
		return out;
	const figure::Posing &p = shown->posing();
	const figure::Strides &strides = p.strides();
	out["stance"] = figure::STANCE_NAMES[(int)p.stance()];
	out["pace"] = std::hypot(p.moving().X, p.moving().Z);
	out["airborne"] = p.airborne();
	out["strideShare"] = strides.share();
	out["phase"] = strides.phase();
	out["headShake"] = strides.share() > 0 ? strides.headShake() : 0.f;
	out["planted"] = Json::Value(Json::arrayValue);
	out["planted"].append(p.planted(0));
	out["planted"].append(p.planted(1));
	out["blend"] = Json::Value(Json::arrayValue);
	for (const figure::Strides::Blend &b : strides.mixing()) {
		Json::Value one;
		one["role"] = b.role;
		one["weight"] = b.weight;
		out["blend"].append(std::move(one));
	}
	const char *playing = p.moves().role();
	out["playing"] = playing ? Json::Value(playing) : Json::Value();
	out["moveShare"] = p.moves().share();
	return out;
}
