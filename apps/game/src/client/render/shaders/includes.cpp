// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/shaders/includes.h"
#include "src/engine/platform/base/exceptions.h"
#include <sstream>
#include <vector>

namespace shaders {

namespace {
std::string resolve(const std::string &source, const std::string &from,
		const std::function<std::string(const std::string &)> &read, std::vector<std::string> &open);
std::string includedName(const std::string &line, const std::string &from);
} // namespace

std::string resolveIncludes(const std::string &source, const std::string &shader,
		const std::function<std::string(const std::string &name)> &read)
{
	std::vector<std::string> open;
	return resolve(source, shader, read, open);
}

namespace {

// `open`: the files being included, outermost first (one met again is a loop)
std::string resolve(const std::string &source, const std::string &from,
		const std::function<std::string(const std::string &)> &read, std::vector<std::string> &open)
{
	std::istringstream in(source);
	std::ostringstream out;
	std::string line;
	int number = 0; // the line's own (the source starts at 0: the shader's header ends `#line 0`)
	while (std::getline(in, line)) {
		const std::string name = includedName(line, from);
		if (name.empty()) {
			out << line << '\n';
		} else {
			for (const std::string &o : open)
				if (o == name)
					throw ShaderException("shader " + from + ": \"" + name + "\" includes itself");
			open.push_back(name);
			out << "#line 0\n" << resolve(read(name), name, read, open) << "#line " << number + 1 << '\n';
			open.pop_back();
		}
		number++;
	}
	return out.str();
}

// The file a line includes; empty if it's not an include
std::string includedName(const std::string &line, const std::string &from)
{
	const size_t hash = line.find_first_not_of(" \t");
	if (hash == std::string::npos || line.compare(hash, 8, "#include") != 0)
		return "";
	const size_t open = line.find('"', hash + 8), close = open == std::string::npos ? open : line.find('"', open + 1);
	if (close == std::string::npos || close == open + 1)
		throw ShaderException("shader " + from + ": an include names no file in quotes: " + line);
	return line.substr(open + 1, close - open - 1);
}

} // namespace

} // namespace shaders
