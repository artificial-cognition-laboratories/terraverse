#pragma once

#include <string>
#include <utility>
#include <vector>

class NodeDefManager;
class IWritableItemDefManager;

// A server's blocks and items as prepare drew them (sprint 198; client/render/bake): every texture
// written as a recipe put in by the plain file it was composed into, so no client composes one. What
// reads them never draws: a recipe the bake hasn't got is an error naming whose it is and what to run.
namespace assets {

// Where a server folder's bake is: its .terra/assets.
std::string dirOf(const std::string &server_folder);

struct Applied {
	// the bake's files, sent to players as media: name, path
	std::vector<std::pair<std::string, std::string>> media;
	size_t textures = 0; // how many recipes were put in by a file
};

// The bake in `dir` read and put into the definitions. Throws (BaseException) if it's missing, of
// another version, or hasn't a recipe the content writes.
Applied apply(const std::string &dir, NodeDefManager &nodes, IWritableItemDefManager &items);

}
