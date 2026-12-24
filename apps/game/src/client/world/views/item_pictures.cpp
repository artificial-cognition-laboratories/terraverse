// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/views/item_pictures.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/platform/util/text/string.h"

namespace views {

std::string itemDir()
{
	return porting::path_cache + DIR_DELIM "items";
}

ItemPictures::ItemPictures(Opts o) :
	m_opts(std::move(o))
{}

bool ItemPictures::keep(const std::string &name, const std::string &data)
{
	if (name == "bake--ui.json") {
		std::string errors;
		const std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
		if (!reader->parse(data.data(), data.data() + data.size(), &m_index, &errors) || !m_index.isObject())
			throw BaseException("items: the server's bake--ui.json can't be read: " + errors);
		m_received = true;
		return true;
	}
	if (!str_starts_with(name, "bake--ui-"))
		return false;
	// named by its bytes: one already kept is this one
	const std::string path = m_opts.dir + DIR_DELIM + name;
	if (fs::PathExists(path))
		return true;
	if (!fs::CreateAllDirs(m_opts.dir) || !fs::safeWriteToFile(path, data))
		throw BaseException("items: " + name + " can't be written into " + m_opts.dir);
	return true;
}

const Json::Value &ItemPictures::of(const std::string &item) const
{
	static const Json::Value NONE;
	return m_index.isMember(item) ? m_index[item] : NONE;
}

} // namespace views
