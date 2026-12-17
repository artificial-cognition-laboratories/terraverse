// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <string>

namespace shell {

class Bridge;

/*
	The engine settings the page may read and change, and the range each is
	allowed. Anything not in the table is not the page's to touch. Its verbs
	(settings.*) are answered on every screen, menu or game.
*/
class Options
{
public:
	explicit Options(Bridge &bridge);

	Json::Value get() const;
	// Validates, applies, and saves to the user's config. Fails (shell/errors.json).
	void set(const std::string &key, const Json::Value &value) const;
	// Validate every value before applying a preset, then save once.
	void apply(const Json::Value &values) const;
	Json::Value bindings() const;
	void bind(const std::string &key, int scancode, bool replace) const;
	void resetBindings() const;
};

} // namespace shell
