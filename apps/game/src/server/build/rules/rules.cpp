#include "src/server/build/rules/rules.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"

#include <json/json.h>
#include <fstream>

namespace rules {

Rules read(const std::string &server_folder)
{
	const std::string path = server_folder + DIR_DELIM ".terra" DIR_DELIM "manifest.json";
	std::ifstream in(path);
	Json::Value root;
	std::string errors;
	if (!in || !Json::parseFromStream(Json::CharReaderBuilder(), in, &root, &errors))
		throw BaseException("rules: " + path + " can't be read: " + errors);
	const Json::Value &r = root["rules"];
	const auto rule = [&](const char *name) -> std::optional<bool> {
		return r.isMember(name) && r[name].isBool() ? std::optional<bool>(r[name].asBool()) : std::nullopt;
	};
	const std::optional<double> hour = r["hour"].isNumeric() ? std::optional<double>(r["hour"].asDouble()) : std::nullopt;
	if (hour && (*hour < 0 || *hour >= 24))
		throw BaseException("rules: hour is 0 to 24, not " + std::to_string(*hour));
	return { .damage = rule("damage"), .creative = rule("creative"), .hour = hour };
}

}
