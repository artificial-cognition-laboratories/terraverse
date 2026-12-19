#include "src/server/runtime/mods/modapi/store.h"

#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/engine/platform/system/filesys.h"
#include <fstream>
#include <sstream>

namespace modapi {

namespace {
Json::Value parse(const std::string &text, const std::string &what);
std::string write(const Json::Value &v);
// "@you/kilns" → "@you__kilns": a file name, one for each mod
std::string fileName(const std::string &mod);
}

Store::Store(Opts o) :
	m_folder(o.world + DIR_DELIM "mods")
{}

sidecar::Entries Store::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	return {
		{ Call::StoreGet, [this](const Args &a) -> sidecar::Answer {
			const Json::Value &scope = of(a.string(0))[a.string(1)];
			if (!scope.isObject() || !scope.isMember(a.string(2)))
				return sidecar::answers::none();
			return sidecar::answers::string(write(scope[a.string(2)]));
		} },
		{ Call::StoreSet, [this](const Args &a) {
			const std::string mod = a.string(0);
			Json::Value &scope = of(mod)[a.string(1)];
			if (a.nil(3)) {
				if (scope.isObject())
					scope.removeMember(a.string(2));
			} else {
				scope[a.string(2)] = parse(a.string(3), "a value to keep");
			}
			save(mod);
			return sidecar::answers::none();
		} },
	};
}

Json::Value &Store::of(const std::string &mod)
{
	if (auto it = m_mods.find(mod); it != m_mods.end())
		return it->second;
	Json::Value kept(Json::objectValue);
	std::ifstream in(pathOf(mod), std::ios::binary);
	if (in) {
		std::stringstream text;
		text << in.rdbuf();
		kept = parse(text.str(), pathOf(mod));
	}
	return m_mods[mod] = std::move(kept);
}

void Store::save(const std::string &mod)
{
	fs::CreateAllDirs(m_folder);
	if (!fs::safeWriteToFile(pathOf(mod), write(m_mods[mod])))
		throw sidecar::Refusal("STORE_UNWRITABLE", pathOf(mod) + " can't be written");
}

std::string Store::pathOf(const std::string &mod) const
{
	return m_folder + DIR_DELIM + fileName(mod) + ".json";
}

namespace {

Json::Value parse(const std::string &text, const std::string &what)
{
	Json::CharReaderBuilder b;
	Json::Value v;
	std::string errors;
	std::istringstream in(text);
	if (!Json::parseFromStream(b, in, &v, &errors))
		throw sidecar::Refusal("STORE_UNREADABLE", what + " isn't JSON: " + errors);
	return v;
}

std::string write(const Json::Value &v)
{
	Json::StreamWriterBuilder b;
	b["indentation"] = "";
	return Json::writeString(b, v);
}

std::string fileName(const std::string &mod)
{
	if (mod.empty() || mod.find("..") != std::string::npos || mod.find('\\') != std::string::npos)
		throw sidecar::mp::Error("a store's mod is a package name, not " + mod);
	std::string out;
	for (char c : mod)
		out += c == '/' ? std::string("__") : std::string(1, c);
	return out;
}

} // namespace

} // namespace modapi
