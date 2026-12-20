// Terraverse: what the native entity kinds share. See kinds_state.h.
#include "src/engine/runtime/game/kinds/kinds_state.h"

#include "src/engine/platform/base/constants.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <sstream>

namespace kinds {

float gravity(ServerEnvironment &env)
{
	return env.world().settings.bodies.gravity * BS;
}

Json::Value parse(const std::string &state)
{
	Json::Value v;
	std::istringstream in(state);
	std::string errors;
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &v, &errors))
		return Json::Value();
	return v;
}

std::string write(const Json::Value &v)
{
	Json::StreamWriterBuilder w;
	w["indentation"] = "";
	return Json::writeString(w, v);
}

std::string luaField(const std::string &state, const std::string &key)
{
	const std::string tag = "[\"" + key + "\"] = \"";
	size_t i = state.find(tag);
	if (i == std::string::npos)
		return "";
	std::string out;
	for (i += tag.size(); i < state.size() && state[i] != '"'; i++) {
		if (state[i] == '\\' && i + 1 < state.size())
			i++;
		out += state[i];
	}
	return out;
}

} // namespace kinds
