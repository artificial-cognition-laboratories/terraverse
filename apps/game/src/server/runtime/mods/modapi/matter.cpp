#include "src/server/runtime/mods/modapi/matter.h"

#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/server.h"
#include "src/server/runtime/mods/modapi/blocks.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/terra.h"
#include <algorithm>
#include <json/json.h>

namespace modapi {

namespace {
constexpr double HOTTEST = 4000;   // K a mod may heat a block to
constexpr double MOLES_MOST = 1e5; // added at once: about a block of water's worth, many times over
constexpr float HEARD_MOST = 128;  // m a sound carries at most
sandbox::Pos posOf(v3s16 p) { return { p.X, p.Y, p.Z }; }
}

Matter::Matter(Opts o) :
	m_server(o.server),
	m_blocks(o.blocks)
{}

sidecar::Entries Matter::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [world, x, y, z] → K
		{ Call::MatterTemperature, [this](const Args &a) {
			const v3s16 p = m_blocks.on(a.string(0), floatToInt(a.vec(1), 1));
			return answers::number(serverMatterStarted(m_server.world()).world->temperature(posOf(p)));
		} },
		// [world, x, y, z, K]: the block brought to a temperature (lit, if it burns there)
		{ Call::MatterHeat, [this](const Args &a) {
			const v3s16 p = m_blocks.on(a.string(0), floatToInt(a.vec(1), 1));
			const double k = a.number(4);
			if (!(k > 0 && k <= HOTTEST))
				throw Refusal("ARGUMENT_INVALID", "a temperature is 0 to 4000 K");
			serverMatterStarted(m_server.world()).world->heat(posOf(p), k);
			return answers::none();
		} },
		// [world, x, y, z, J]: heat put into it (negative takes it out)
		{ Call::MatterWarm, [this](const Args &a) {
			const v3s16 p = m_blocks.on(a.string(0), floatToInt(a.vec(1), 1));
			serverMatterStarted(m_server.world()).world->warm(posOf(p), a.number(4));
			return answers::none();
		} },
		// [world, x, y, z, substance, mol, K]
		{ Call::MatterAdd, [this](const Args &a) {
			const v3s16 p = m_blocks.on(a.string(0), floatToInt(a.vec(1), 1));
			ServerMatter &m = serverMatterStarted(m_server.world());
			const auto &all = m.table.substances();
			const auto it = std::find_if(all.begin(), all.end(), [&](const matter::Substance &s) { return s.id == a.string(4); });
			if (it == all.end())
				throw Refusal("SUBSTANCE_UNKNOWN", "there's no substance " + a.string(4));
			const double mol = a.number(5), k = a.number(6);
			if (!(mol > 0 && mol <= MOLES_MOST) || !(k > 0 && k <= HOTTEST))
				throw Refusal("ARGUMENT_INVALID", "an amount is up to 100 000 mol, at 0 to 4000 K");
			m.world->add(posOf(p), size_t(it - all.begin()), mol, k);
			return answers::none();
		} },
		// → JSON [{ id, name, formula, molarMass, boil, density }]
		{ Call::ContentSubstances, [this](const Args &) {
			Json::Value out(Json::arrayValue);
			for (const matter::Substance &s : serverMatterStarted(m_server.world()).table.substances()) {
				Json::Value v;
				v["id"] = s.id;
				v["name"] = s.name;
				v["formula"] = s.formula;
				v["molarMass"] = s.molar_mass;
				v["boil"] = s.boil ? Json::Value(*s.boil) : Json::Value();
				v["density"] = s.density_solid;
				v["heatCapacity"] = s.heat_capacity;
				out.append(v);
			}
			Json::StreamWriterBuilder b;
			b["indentation"] = "";
			return answers::string(Json::writeString(b, out));
		} },
		// [world, x, y, z] → [K, humidity, mm/h, snow, wind east, wind north, Pa], or nil where there's no weather
		{ Call::ClimateAt, [this](const Args &a) -> sidecar::Answer {
			const v3f at = a.vec(1);
			m_blocks.on(a.string(0), floatToInt(at, 1));
			const std::optional<TerraWeather> w = terraWeather(m_server.world(), at);
			if (!w)
				return answers::none();
			const fluid::Sample s = w->sample;
			return [s](sidecar::mp::Writer &out) {
				out.array(7);
				out.number(s.temperature);
				out.number(s.humidity);
				out.number(s.precipitation);
				out.boolean(s.snow);
				out.number(s.wind_u);
				out.number(s.wind_v);
				out.number(s.pressure);
			};
		} },
		// [media, world, x, y, z, gain, metres]
		{ Call::SoundPlay, [this](const Args &a) {
			const v3f at = a.vec(2);
			m_blocks.on(a.string(1), floatToInt(at, 1));
			ServerPlayingSound sound;
			sound.spec = SoundSpec(a.string(0), (float)std::clamp(a.number(5), 0.0, 4.0));
			sound.type = SoundLocation::Position;
			sound.pos = at * BS;
			sound.max_hear_distance = std::clamp((float)a.number(6), 1.0f, HEARD_MOST) * BS;
			m_server.playSound(sound, true);
			return answers::none();
		} },
	};
}

} // namespace modapi
