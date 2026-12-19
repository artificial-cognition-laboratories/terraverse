// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/captures.h"
#include "library/platform/trace/trace.h"
#include "src/client/app/network/clientopcodes.h"
#include "src/server/platform/network/serveropcodes.h"
#include <algorithm>
#include <unordered_map>

namespace shell::captures {

namespace {
// The recorder counts in ns; the page in ms.
double ms(u64 ns)
{
	return ns / 1e6;
}
} // namespace

// Every thread's zones in [from, to], whole, for the page to look through on
// its own: names once, and each thread's spans as one flat list, four numbers
// a span (name, depth, start ms, end ms). Threads with none are listed too, so
// a rail never comes and goes.
Json::Value zones(u64 from, u64 to)
{
	Json::Value out;
	Json::Value &names = out["names"] = Json::Value(Json::arrayValue);
	Json::Value &tracks = out["tracks"] = Json::Value(Json::arrayValue);
	std::unordered_map<u32, u32> index; // the recorder's name id to the page's
	for (const trace::Track &track : trace::between(from, to)) {
		Json::Value t;
		t["thread"] = track.thread;
		t["since"] = ms(track.since);
		Json::Value &spans = t["spans"] = Json::Value(Json::arrayValue);
		for (const trace::Span &span : track.spans) {
			auto [it, fresh] = index.try_emplace(span.name, (u32)index.size());
			if (fresh)
				names.append(trace::nameOf(span.name));
			spans.append(it->second);
			spans.append(span.depth);
			spans.append(ms(span.start));
			spans.append(ms(span.end));
		}
		tracks.append(std::move(t));
	}
	return out;
}

// The message types' names, by number, each way ("" where a number is unused).
Json::Value messageNames()
{
	Json::Value out;
	Json::Value &in = out["in"] = Json::Value(Json::arrayValue);
	for (const ToClientCommandHandler &h : toClientCommandTable)
		in.append(h.name ? h.name : "");
	Json::Value &sent = out["out"] = Json::Value(Json::arrayValue);
	for (const ServerCommandFactory &f : serverCommandFactoryTable)
		sent.append(f.name ? f.name : "");
	return out;
}

// The client's messages in [from, to], for the page to look through: six
// numbers each (time ms, direction 0 in / 1 out, type, channel, reliable,
// bytes), and each incoming one's payload head as hex.
Json::Value messages(u64 from, u64 to)
{
	static const char HEX[] = "0123456789abcdef";
	Json::Value out;
	Json::Value &list = out["messages"] = Json::Value(Json::arrayValue);
	Json::Value &heads = out["heads"] = Json::Value(Json::arrayValue);
	for (const trace::net::Entry &e : trace::net::between(from, to)) {
		list.append(ms(e.time));
		list.append(e.dir == trace::net::Dir::In ? 0 : 1);
		list.append(e.command);
		list.append(e.channel);
		list.append(e.reliable ? 1 : 0);
		list.append(e.bytes);
		std::string hex;
		if (e.dir == trace::net::Dir::In) {
			const size_t kept = std::min<size_t>(e.bytes, trace::net::HEAD);
			for (size_t i = 0; i < kept; i++) {
				hex += HEX[e.head[i] >> 4];
				hex += HEX[e.head[i] & 15];
			}
		}
		heads.append(hex);
	}
	return out;
}

} // namespace shell::captures
