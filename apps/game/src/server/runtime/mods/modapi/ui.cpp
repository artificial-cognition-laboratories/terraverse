#include "src/server/runtime/mods/modapi/ui.h"

#include "src/server/server.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include <algorithm>
#include <array>
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include <json/json.h>
#include <sstream>

namespace modapi {

namespace {
// Where the game lets a piece sit: the page lays each out.
constexpr std::array<const char *, 9> ANCHORS = {
	"top-left", "top", "top-right", "left", "crosshair", "right", "bottom-left", "bottom", "bottom-right",
};
constexpr size_t PROPS_MOST = 16 * 1024; // bytes of a piece's props
constexpr size_t TOAST_MOST = 200;       // characters of a toast
Json::Value parsed(const std::string &json);
std::string written(const Json::Value &v);
}

Ui::Ui(Opts o) :
	m_server(o.server)
{}

void Ui::toast(const std::string &player, const std::string &text, double seconds)
{
	RemotePlayer *p = m_server.getEnv().getPlayer(player);
	if (!p)
		return;
	Json::Value v;
	v["n"] = ++m_toasts;
	v["text"] = text.substr(0, TOAST_MOST);
	v["seconds"] = std::clamp(seconds, 0.5, 30.0);
	m_server.setUi(p, "toast", written(v));
}

sidecar::Entries Ui::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [player, mod, id, at, as, props JSON]: shown, or changed where it is
		{ Call::UiHud, [this](const Args &a) {
			const std::string player = a.string(0), at = a.string(3);
			if (std::find_if(ANCHORS.begin(), ANCHORS.end(), [&](const char *x) { return at == x; }) == ANCHORS.end())
				throw Refusal("ARGUMENT_INVALID", "there's no anchor " + at);
			if (a.string(5).size() > PROPS_MOST)
				throw Refusal("ARGUMENT_INVALID", "a piece's props are at most 16 KB");
			parsed(a.string(5)); // (refused here, not when it's sent)
			Piece piece{ a.string(1), a.string(2), at, a.string(4), a.string(5) };
			std::vector<Piece> &shown = m_shown[player];
			auto it = std::find_if(shown.begin(), shown.end(), [&](const Piece &p) { return p.mod == piece.mod && p.id == piece.id; });
			if (it == shown.end())
				shown.push_back(std::move(piece));
			else
				*it = std::move(piece);
			sent(player);
			return answers::none();
		} },
		// [player, mod, id]: taken away
		{ Call::UiHudRemove, [this](const Args &a) {
			std::vector<Piece> &shown = m_shown[a.string(0)];
			std::erase_if(shown, [&](const Piece &p) { return p.mod == a.string(1) && p.id == a.string(2); });
			sent(a.string(0));
			return answers::none();
		} },
		// [player, text, seconds]
		{ Call::UiToast, [this](const Args &a) {
			toast(a.string(0), a.string(1), a.number(2));
			return answers::none();
		} },
		// [player, file, title]: the track their game plays in place of the playlist (a mod's, as media); "" none
		{ Call::UiMusic, [this](const Args &a) {
			RemotePlayer *p = m_server.getEnv().getPlayer(a.string(0));
			if (!p)
				return answers::none();
			Json::Value v;
			if (!a.string(1).empty()) {
				v["file"] = a.string(1);
				v["title"] = a.string(2).substr(0, TOAST_MOST);
			}
			m_server.setUi(p, "music", written(v));
			return answers::none();
		} },
		// [player, JSON { health?, breath?, hotbar?, crosshair? }]: the game's own HUD pieces shown (absent, shown)
		{ Call::UiStock, [this](const Args &a) {
			RemotePlayer *p = m_server.getEnv().getPlayer(a.string(0));
			if (!p)
				return answers::none();
			Json::Value in;
			std::istringstream text(a.string(1));
			if (!Json::parseFromStream(Json::CharReaderBuilder(), text, &in, nullptr) || !in.isObject())
				throw Refusal("ARGUMENT_INVALID", "the stock pieces shown are { health?, breath?, hotbar?, crosshair? }");
			Json::Value v(Json::objectValue);
			for (const char *piece : { "health", "breath", "hotbar", "crosshair" })
				if (in[piece].isBool())
					v[piece] = in[piece].asBool();
			m_server.setUi(p, "stock", written(v));
			return answers::none();
		} },
	};
}

void Ui::left(const std::string &player)
{
	m_shown.erase(player);
}

void Ui::reset()
{
	for (auto &[player, shown] : m_shown) {
		shown.clear();
		sent(player);
	}
}

void Ui::sent(const std::string &player)
{
	RemotePlayer *p = m_server.getEnv().getPlayer(player);
	if (!p)
		return;
	Json::Value list(Json::arrayValue);
	for (const Piece &piece : m_shown[player]) {
		Json::Value v;
		v["mod"] = piece.mod;
		v["id"] = piece.id;
		v["at"] = piece.at;
		v["as"] = piece.as;
		v["props"] = parsed(piece.props);
		list.append(v);
	}
	m_server.setUi(p, "mod_hud", written(list));
}

namespace {

Json::Value parsed(const std::string &json)
{
	Json::CharReaderBuilder b;
	Json::Value v;
	std::string errors;
	std::istringstream in(json);
	if (!Json::parseFromStream(b, in, &v, &errors))
		throw sidecar::mp::Error("a piece's props aren't JSON: " + errors);
	return v;
}

std::string written(const Json::Value &v)
{
	Json::StreamWriterBuilder b;
	b["indentation"] = "";
	return Json::writeString(b, v);
}

} // namespace

} // namespace modapi
