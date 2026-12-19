#include "src/server/runtime/mods/modapi/catalogue.h"

#include "src/server/server.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemdef.h"
#include <set>

namespace modapi {

Catalogue::Catalogue(Opts o) :
	m_server(o.server)
{}

sidecar::Entries Catalogue::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	return {
		{ Call::ContentBlocks, [this](const Args &) {
			const NodeDefManager *ndef = m_server.getNodeDefManager();
			std::vector<std::string> names;
			for (u32 c = 0; c < ndef->size(); c++) {
				const std::string &name = ndef->get((content_t)c).name;
				// the engine's own placeholders aren't blocks anyone can name
				if (!name.empty() && name != "unknown" && name != "ignore")
					names.push_back(name);
			}
			return sidecar::answers::strings(std::move(names));
		} },
		{ Call::ContentItems, [this](const Args &) {
			std::set<std::string> all;
			m_server.getItemDefManager()->getAll(all);
			const NodeDefManager *ndef = m_server.getNodeDefManager();
			std::vector<std::string> names;
			content_t c;
			for (const std::string &name : all)
				if (!name.empty() && !ndef->getId(name, c))
					names.push_back(name);
			return sidecar::answers::strings(std::move(names));
		} },
	};
}

} // namespace modapi
