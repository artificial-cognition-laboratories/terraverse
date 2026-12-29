#include "src/server/runtime/mods/sidecar/content.h"
#include "src/server/runtime/mods/sidecar/content_blocks.h"
#include "src/server/runtime/mods/sidecar/content_recipes.h"

#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/runtime/mods/sidecar/ops.h"
#include "src/server/runtime/mods/sidecar/sidecar.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace sidecar::content {

namespace {
voxels::Voxels voxelsOf(const std::string &item, const mp::Value &v);
std::string serialized(const voxels::Voxels &v);
std::array<float, 3> three(const std::string &item, const mp::Value &v);
Content::Part partOf(const std::string &item, const mp::Value &v);
workshop::Design designOf(const std::string &item, const mp::Value &v);
arms::Gun gunOf(const mp::Value &v);
arms::Grenade grenadeOf(const mp::Value &v);
arms::Spout spoutOf(const mp::Value &v);
arms::Shot shotOf(const mp::Value &v);
magic::Spell spellOf(const std::string &item, const mp::Value &v);
std::optional<std::string> nameOr(const mp::Value &v);
std::string described(const Content::Item &i);
} // namespace

Content read(const mp::Value &p)
{
	Content content;
	try {
		if (p.at("protocol").asInt() != PROTOCOL)
			throw Error("it speaks protocol " + std::to_string(p.at("protocol").asInt()) +
					", this engine " + std::to_string(PROTOCOL) + ": the engine and terra are from different builds");
		for (const mp::Value &b : p.at("blocks").asArray()) {
			content.blocks.push_back(blockOf(b));
		}
		for (const mp::Value &i : p.at("items").asArray()) {
			Content::Item item{ i.at("name").asString(), i.at("description").asString(), i.at("icon").asString(), std::nullopt, i.at("tool").asBool() };
			if (!i.at("form").isNil())
				item.form = i.at("form").asString();
			item.of = nameOr(i.at("of"));
			if (!i.at("voxels").isNil())
				item.voxels = voxelsOf(item.name, i.at("voxels"));
			if (!i.at("part").isNil())
				item.part = partOf(item.name, i.at("part"));
			if (!i.at("design").isNil())
				item.design = designOf(item.name, i.at("design"));
			if (!i.at("gun").isNil())
				item.gun = gunOf(i.at("gun"));
			if (!i.at("grenade").isNil())
				item.grenade = grenadeOf(i.at("grenade"));
			if (!i.at("detonator").isNil())
				item.detonator = arms::Detonator{ (float)i.at("detonator").at("range").asNumber() };
			if (!i.at("spout").isNil())
				item.spout = spoutOf(i.at("spout"));
			if (!i.at("spell").isNil())
				item.spell = spellOf(item.name, i.at("spell"));
			item.aura = nameOr(i.at("aura"));
			item.wear = (int)i.at("wear").asInt();
			item.drink = i.at("drink").asBool();
			item.tags = tagsOf(i);
			if (!i.at("imbue").isNil()) {
				item.imbue_element = i.at("imbue").at("element").asString();
				item.imbue_harm = (float)i.at("imbue").at("harm").asNumber();
			}
			content.items.push_back(std::move(item));
		}
		for (const mp::Value &m : p.at("media").asArray())
			content.media.push_back({ m.at("name").asString(), m.at("path").asString() });
		for (const mp::Value &s : p.at("plants").asArray())
			content.plants.push_back({ s.at("name").asString(), s.at("json").asString() });
		for (const mp::Value &s : p.at("creatures").asArray())
			content.creatures.push_back({ s.at("name").asString(), s.at("json").asString() });
		for (const mp::Value &s : p.at("effects").asArray())
			content.effects.push_back({ s.at("name").asString(), s.at("json").asString() });
		recipesOf(p, content);
	} catch (const mp::Error &e) {
		throw Error(std::string("its content isn't what the engine reads: ") + e.what());
	}
	return content;
}

std::string fingerprint(const Content &content)
{
	std::string out;
	for (const auto &b : content.blocks) {
		out += b.name + '\n' + b.description + '\n' + b.matter + '\n' + std::to_string(b.share) + '\n' +
				(b.charge ? std::to_string(*b.charge) : "") + '\n' + std::to_string(b.light) + (b.solid ? " solid " : " ") + (b.grain ? "grain " : "") + b.icon.value_or("") + ' ' + b.aura.value_or("") + '\n';
		for (const auto &box : b.fixed)
			for (const double n : box)
				out += std::to_string(n) + ' ';
		if (b.mounted)
			for (const auto &box : *b.mounted)
				for (const double n : box)
					out += std::to_string(n) + ' ';
		out += b.mesh.value_or("") + ' ' + b.station.value_or("") + ' ' + b.toggles.value_or("") + ' ' + b.high.value_or("") + ' ' +
				b.twin_of.value_or("") + (b.away ? " away" : "") + ' ' + std::to_string(b.storage) + ' ' + b.mount.value_or("");
		for (const auto &p : b.pieces)
			out += ' ' + p.name + ':' + std::to_string(p.offset[0]) + ',' + std::to_string(p.offset[1]) + ',' + std::to_string(p.offset[2]);
		if (b.piece)
			out += " of " + b.piece->name;
		if (b.connects)
			out += " joins " + b.connects->to + ' ' + std::to_string(b.connects->ways.size());
		if (b.climbable)
			out += " climbable";
		out += " seat " + std::to_string(b.seat) + (b.bed ? " bed" : "");
		for (const std::string &t : b.tags)
			out += " tag " + t;
		out += '\n';
		for (const auto &t : b.tiles)
			out += t + '\n';
	}
	out += recipesPrinted(content);
	for (const auto &i : content.items)
		out += i.name + '\n' + i.description + '\n' + i.icon + '\n' + (i.voxels ? serialized(*i.voxels) : "") + '\n' + (i.tool ? "tool" : "") + '\n' + i.form.value_or("") + '\n' + described(i);
	for (const auto &m : content.media)
		out += m.name + '\n' + m.path + '\n';
	for (const auto &s : content.plants)
		out += s.name + '\n' + s.json + '\n';
	for (const auto &s : content.creatures)
		out += s.name + '\n' + s.json + '\n';
	for (const auto &s : content.effects)
		out += s.name + '\n' + s.json + '\n';
	return out;
}

namespace {

// An item's voxels as the sidecar sends them: { size, palette, cells, grain, hold }, checked into a grid
voxels::Voxels voxelsOf(const std::string &item, const mp::Value &v)
{
	const auto &size = v.at("size").asArray();
	if (size.size() != 3)
		throw Error(item + ": voxels have a size in x, y and z");
	std::array<u16, 3> s;
	for (size_t k = 0; k < 3; k++) {
		const s64 n = size[k].asInt();
		if (n < 1 || n > voxels::Voxels::MAX_SIDE)
			throw Error(item + ": a side of " + std::to_string(n) + " voxels");
		s[k] = (u16)n;
	}
	std::vector<u32> palette;
	for (const mp::Value &c : v.at("palette").asArray())
		palette.push_back((u32)(c.asInt() & 0xFFFFFF));
	std::vector<u8> cells;
	for (const mp::Value &c : v.at("cells").asArray()) {
		const s64 n = c.asInt();
		if (n < 0 || n > 255)
			throw Error(item + ": a voxel of colour " + std::to_string(n));
		cells.push_back((u8)n);
	}
	const s64 grain = v.at("grain").asInt();
	// where the hands go (sprint 191): { carry, grip, support }, in cells from the grid's corner
	std::optional<voxels::Handles> handles;
	if (const mp::Value &h = v.at("hold"); !h.isNil()) {
		static constexpr const char *CARRIES[] = { "hand", "pistol", "long" };
		const std::string carry = h.at("carry").asString();
		const auto found = std::find(std::begin(CARRIES), std::end(CARRIES), carry);
		if (found == std::end(CARRIES))
			throw Error(item + ": it's carried in the hand, as a pistol or long, not " + carry);
		const auto point = [&](const mp::Value &p) { const auto a = three(item, p); return v3f(a[0], a[1], a[2]); };
		handles = voxels::Handles{ .carry = (voxels::Carry)(found - std::begin(CARRIES)), .grip = point(h.at("grip")),
				.support = h.at("support").isNil() ? std::nullopt : std::optional<v3f>(point(h.at("support"))) };
	}
	try {
		return voxels::Voxels::make(s, std::move(palette), std::move(cells), (voxels::Grain)(u8)std::clamp<s64>(grain, 0, 255), handles);
	} catch (const voxels::Error &e) {
		throw Error(item + ": its voxels: " + e.what());
	}
}

std::array<float, 3> three(const std::string &item, const mp::Value &v)
{
	const auto &a = v.asArray();
	if (a.size() != 3)
		throw Error(item + ": a point has x, y and z");
	return { (float)a[0].asNumber(), (float)a[1].asNumber(), (float)a[2].asNumber() };
}

// (the mods' axes are a shape's: parts::turned)
v3f turned(const std::array<float, 3> &p) { return parts::turned(v3f(p[0], p[1], p[2])); }

Content::Part partOf(const std::string &item, const mp::Value &v)
{
	Content::Part p{ (float)v.at("mass").asNumber(), {}, std::nullopt, std::nullopt, false };
	for (const mp::Value &m : v.at("matter").asArray())
		p.matter.push_back(m.asString());
	if (!v.at("engine").isNil()) {
		const mp::Value &e = v.at("engine");
		p.engine = parts::Part::Engine{ (float)e.at("kW").asNumber() * 1000, (float)e.at("rpm").asNumber(), {}, (float)e.at("slip").asNumber() };
		for (const mp::Value &g : e.at("gears").asArray())
			p.engine->gears.push_back((float)g.asNumber() / 3.6f);
	}
	if (!v.at("seat").isNil())
		p.seat = turned(three(item, v.at("seat")));
	p.propeller = v.at("propeller").asBool();
	if (!v.at("jet").isNil())
		p.jet = (float)v.at("jet").at("kN").asNumber() * 1000;
	return p;
}

// The pilot's hands and feet a control joint can follow (physics::Stick's order).
struct StickId { const char *id; };
constexpr StickId STICKS[piece::STICKS] = { { "pitch" }, { "roll" }, { "yaw" } };

// One of a table's, by its id.
template <class T>
size_t idIn(const std::string &item, const T *table, size_t count, const std::string &id)
{
	for (size_t k = 0; k < count; k++)
		if (id == table[k].id)
			return k;
	throw Error(item + ": a machine's joints have no \"" + id + "\"");
}

workshop::Design designOf(const std::string &item, const mp::Value &v)
{
	workshop::Design d;
	for (const mp::Value &p : v.at("parts").asArray()) {
		const v3f c = turned(three(item, p.at("corner")));
		d.parts.push_back({ p.at("item").asString(), v3s32(std::lround(c.X), std::lround(c.Y), std::lround(c.Z)) });
	}
	for (const mp::Value &j : v.at("joints").asArray()) {
		const v3f axis = turned(three(item, j.at("axis")));
		workshop::Design::Joint out{ (size_t)j.at("from").asInt(), (size_t)j.at("to").asInt(),
			piece::Joint(idIn(item, piece::JOINTS, size_t(piece::Joint::Count), j.at("joint").asString())),
			turned(three(item, j.at("at"))), v3s16(std::lround(axis.X), std::lround(axis.Y), std::lround(axis.Z)), {}, {} };
		if (std::abs(out.axis.X) + std::abs(out.axis.Y) + std::abs(out.axis.Z) != 1)
			throw Error(item + ": a joint's axis is one of x, y and z");
		out.spring.travel = (u8)idIn(item, piece::TRAVELS, piece::SPRING_STEPS, j.at("travel").asString());
		out.spring.firmness = (u8)idIn(item, piece::FIRMNESSES, piece::SPRING_STEPS, j.at("firmness").asString());
		if (!j.at("control").isNil()) {
			const mp::Value &c = j.at("control");
			out.control.by = (u8)idIn(item, STICKS, piece::STICKS, c.at("by").asString());
			const double degrees = c.at("degrees").asNumber();
			if (!(std::abs(degrees) <= piece::MOST_DEGREES))
				throw Error(item + ": a control joint turns at most " + std::to_string(piece::MOST_DEGREES) + " degrees");
			out.control.degrees = (s8)std::lround(degrees);
		}
		d.joints.push_back(out);
	}
	return d;
}

// A shot as terra sends it: { speed (m/s), grams, mm }
arms::Shot shotOf(const mp::Value &v)
{
	return { (float)v.at("speed").asNumber(), (float)v.at("grams").asNumber() / 1000, (float)v.at("mm").asNumber() / 1000 };
}

arms::Spout spoutOf(const mp::Value &v)
{
	return { v.at("matter").asString(), (float)v.at("kelvin").asNumber(), (float)v.at("rate").asNumber(), (float)v.at("litres").asNumber(),
		(float)v.at("speed").asNumber(), (float)v.at("spread").asNumber(), (float)v.at("tank").asNumber(), nameOr(v.at("effect")) };
}

arms::Gun gunOf(const mp::Value &v)
{
	return { v.at("round").asString(), shotOf(v.at("shot")), (float)v.at("rate").asNumber(), v.at("auto").asBool(),
		(u16)v.at("pellets").asInt(), (float)v.at("spread").asNumber(), (u16)v.at("magazine").asInt(), (float)v.at("reload").asNumber(),
		nameOr(v.at("effects").at("muzzle")), nameOr(v.at("effects").at("impact")), nameOr(v.at("effects").at("tracer")),
		nameOr(v.at("sound")), nameOr(v.at("reloadSound")) };
}

std::optional<std::string> nameOr(const mp::Value &v)
{
	return v.isNil() ? std::nullopt : std::optional(v.asString());
}

// A spell as terra sends it (SpellRow), its kind by name
magic::Spell spellOf(const std::string &item, const mp::Value &v)
{
	constexpr std::pair<magic::Kind, const char *> KINDS[] = { { magic::Kind::Nova, "nova" }, { magic::Kind::Slam, "slam" },
		{ magic::Kind::Bolt, "bolt" }, { magic::Kind::Chain, "chain" }, { magic::Kind::Line, "line" },
		{ magic::Kind::Fall, "fall" }, { magic::Kind::Storm, "storm" } };
	const std::string kind = v.at("kind").asString();
	const auto *k = std::find_if(std::begin(KINDS), std::end(KINDS), [&](const auto &row) { return kind == row.second; });
	if (k == std::end(KINDS))
		throw Error(item + ": a spell of no kind \"" + kind + "\"");
	magic::Spell s;
	s.kind = k->first;
	s.effect = v.at("effect").asString();
	s.impact = nameOr(v.at("impact"));
	s.sound = nameOr(v.at("sound"));
	s.hit = nameOr(v.at("hitSound"));
	s.reach = (float)v.at("reach").asNumber();
	s.range = (float)v.at("range").asNumber();
	s.speed = (float)v.at("speed").asNumber();
	if (!v.at("temperature").isNil())
		s.temperature = (float)v.at("temperature").asNumber();
	s.harm = (float)v.at("harm").asNumber();
	s.element = v.at("element").asString();
	s.push = (float)v.at("push").asNumber();
	s.cooldown = (float)v.at("cooldown").asNumber();
	s.count = (int)v.at("count").asInt();
	s.every = (float)v.at("every").asNumber();
	s.spread = (float)v.at("spread").asNumber();
	s.height = (float)v.at("height").asNumber();
	s.fan = (float)v.at("fan").asNumber();
	s.homing = (float)v.at("homing").asNumber();
	s.pierce = (int)v.at("pierce").asInt();
	return s;
}

arms::Grenade grenadeOf(const mp::Value &v)
{
	return { (float)v.at("fuse").asNumber(), v.at("joules").asNumber(), (float)v.at("throw").asNumber(),
		(u16)v.at("fragments").asInt(), shotOf(v.at("fragment")), nameOr(v.at("sound")) };
}

// Its part and design, for the fingerprint.
std::string described(const Content::Item &i)
{
	std::ostringstream os;
	const auto put = [&](v3f p) { os << p.X << ',' << p.Y << ',' << p.Z << ' '; };
	if (i.part) {
		os << i.part->mass << ' ';
		for (const std::string &m : i.part->matter)
			os << m << ' ';
		if (i.part->engine) {
			os << i.part->engine->power << ' ' << i.part->engine->rpm << ' ' << i.part->engine->slip << ' ';
			for (const float g : i.part->engine->gears)
				os << g << ' ';
		}
		if (i.part->seat)
			put(*i.part->seat);
		os << i.part->propeller << ' ' << i.part->jet.value_or(0) << '\n';
	}
	const auto shot = [&](const arms::Shot &s) { os << s.speed << ' ' << s.mass << ' ' << s.diameter << ' '; };
	if (i.gun) {
		os << i.gun->round << ' ' << i.gun->rate << ' ' << i.gun->automatic << ' ' << i.gun->pellets << ' ' << i.gun->spread << ' '
		   << i.gun->magazine << ' ' << i.gun->reload << ' ';
		shot(i.gun->shot);
		os << '\n';
	}
	if (i.grenade) {
		os << i.grenade->fuse << ' ' << i.grenade->joules << ' ' << i.grenade->thrown << ' ' << i.grenade->fragments << ' ';
		shot(i.grenade->fragment);
		os << '\n';
	}
	if (i.detonator)
		os << i.detonator->range << '\n';
	if (i.spout)
		os << "spout " << i.spout->matter << ' ' << i.spout->kelvin << ' ' << i.spout->rate << ' ' << i.spout->litres << ' '
		   << i.spout->speed << ' ' << i.spout->spread << ' ' << i.spout->tank << ' ' << i.spout->effect.value_or("") << '\n';
	if (i.gun)
		os << i.gun->muzzle_effect.value_or("") << ' ' << i.gun->impact_effect.value_or("") << ' ' << i.gun->tracer_effect.value_or("") << ' ' << i.gun->sound.value_or("") << '\n';
	if (i.spell)
		os << int(i.spell->kind) << ' ' << i.spell->effect << ' ' << i.spell->impact.value_or("") << ' ' << i.spell->reach << ' '
		   << i.spell->range << ' ' << i.spell->speed << ' ' << i.spell->temperature.value_or(-1) << ' ' << i.spell->harm << ' '
		   << i.spell->push << ' ' << i.spell->cooldown << ' ' << i.spell->count << ' ' << i.spell->every << ' '
		   << i.spell->spread << ' ' << i.spell->height << ' ' << i.spell->element << ' ' << i.spell->fan << ' ' << i.spell->homing << ' ' << i.spell->pierce << '\n';
	if (i.aura)
		os << "aura " << *i.aura << '\n';
	if (i.wear)
		os << "wear " << i.wear << '\n';
	if (i.drink)
		os << "drink\n";
	for (const std::string &t : i.tags)
		os << "tag " << t << '\n';
	if (!i.imbue_element.empty())
		os << "imbue " << i.imbue_element << ' ' << i.imbue_harm << '\n';
	if (i.design) {
		for (const auto &p : i.design->parts) {
			os << p.item << ' ';
			put(v3f::from(p.corner));
		}
		for (const auto &j : i.design->joints) {
			os << j.from << ' ' << j.to << ' ' << int(j.joint) << ' ' << int(j.spring.travel) << ' ' << int(j.spring.firmness) << ' '
			   << int(j.control.by) << ' ' << int(j.control.degrees) << ' ';
			put(j.at);
			put(v3f::from(j.axis));
		}
		os << '\n';
	}
	return os.str();
}

std::string serialized(const voxels::Voxels &v)
{
	std::ostringstream os(std::ios::binary);
	v.serialize(os);
	return os.str();
}

} // namespace

} // namespace sidecar::content
