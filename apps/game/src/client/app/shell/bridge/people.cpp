// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/people.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/app/shell/bridge/account.h"
#include "src/client/app/shell/bridge/bridge.h"
#include "src/client/app/shell/bridge/profiles.h"
#include "src/client/app/shell/bridge/social.h"
#include <json/json.h>

namespace shell {

People::People(Opts opts)
{
	opts.bridge.on("account.get", [&account = opts.account](const Json::Value &) {
		return account.get();
	});
	opts.bridge.on("account.signIn", [&account = opts.account](const Json::Value &) {
		account.signIn();
		return Json::Value();
	});
	opts.bridge.on("account.cancel", [&account = opts.account](const Json::Value &) {
		account.cancel();
		return Json::Value();
	});
	opts.bridge.on("account.signOut", [&profiles = opts.profiles](const Json::Value &) {
		profiles.signOut();
		return Json::Value();
	});
	opts.bridge.on("account.leave", [&profiles = opts.profiles](const Json::Value &) {
		profiles.leave();
		return Json::Value();
	});
	opts.bridge.on("profiles.list", [&profiles = opts.profiles](const Json::Value &) {
		return profiles.list();
	});
	opts.bridge.on("profiles.use", [&profiles = opts.profiles](const Json::Value &intent) {
		profiles.use(intent["name"].isString() ? intent["name"].asString() : "");
		return Json::Value();
	});
	opts.bridge.on("profiles.playAs", [&profiles = opts.profiles](const Json::Value &intent) {
		profiles.playAs(intent["name"].isString() ? intent["name"].asString() : "");
		return Json::Value();
	});
	opts.bridge.on("profiles.forget", [&profiles = opts.profiles](const Json::Value &intent) {
		profiles.forget(intent["name"].isString() ? intent["name"].asString() : "");
		return Json::Value();
	});
	opts.bridge.on("account.retry", [&account = opts.account](const Json::Value &) {
		account.retry();
		return Json::Value();
	});
	opts.bridge.on("social.get", [&social = opts.social](const Json::Value &) {
		return social.get();
	});
	opts.bridge.on("social.open", [&social = opts.social](const Json::Value &intent) {
		if (!intent["open"].isBool())
			err::fail(shell::errors::BadIntent, { .detail = "social.open needs a boolean 'open'" });
		social.open(intent["open"].asBool());
		return Json::Value();
	});
	// The player's own actions wait on the backend: off the main thread.
	auto idOf = [](const Json::Value &intent) {
		if (!intent["id"].isString())
			err::fail(shell::errors::BadIntent, { .detail = "needs a string 'id'" });
		return intent["id"].asString();
	};
	opts.bridge.onAsync("social.request", [&social = opts.social](const Json::Value &intent) {
		if (!intent["username"].isString())
			err::fail(shell::errors::BadIntent, { .detail = "social.request needs a string 'username'" });
		social.request(intent["username"].asString());
		return Json::Value();
	});
	opts.bridge.onAsync("social.accept", [&social = opts.social, idOf](const Json::Value &intent) {
		social.accept(idOf(intent));
		return Json::Value();
	});
	opts.bridge.onAsync("social.remove", [&social = opts.social, idOf](const Json::Value &intent) {
		social.remove(idOf(intent));
		return Json::Value();
	});
	opts.bridge.onAsync("social.invite", [&social = opts.social, idOf](const Json::Value &intent) {
		social.invite(idOf(intent));
		return Json::Value();
	});
	opts.bridge.onAsync("social.dismiss", [&social = opts.social, idOf](const Json::Value &intent) {
		social.dismiss(idOf(intent));
		return Json::Value();
	});
}

} // namespace shell
