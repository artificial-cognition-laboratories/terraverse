// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

namespace shell {

class Bridge;
class Account;
class Profiles;
class Social;

/*
	The page's verbs over who's playing: the ArcLabs account, the profiles
	remembered on this machine, and friends (ui: bridge/types.ts, account.*,
	profiles.*, social.*). Registered for the session; what each does is its
	owner's. The player's own social actions wait on the backend, so run on
	the bridge's worker.
*/
class People
{
public:
	struct Opts {
		Bridge &bridge; // where the verbs are registered
		Account &account;
		Profiles &profiles;
		Social &social;
	};
	explicit People(Opts opts);
};

} // namespace shell
