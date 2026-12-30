#include "src/server/runtime/mods/sidecar/outbox.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"

namespace sidecar {

namespace {
// what's sent whether anyone asked or not: the runtime itself keeps who's here and the commands
bool always(Event event);
}

bool Outbox::wants(Event event) const
{
	return always(event) || m_wanted.test((u8)event);
}

void Outbox::post(Event event, u32 n, const std::function<void(mp::Writer &)> &values)
{
	if (!wants(event))
		return;
	mp::Writer w;
	w.array(n + 1);
	w.integer((s64)event);
	values(w);
	m_queued.push_back(w.bytes());
}

void Outbox::joined(const std::string &player)
{
	post(Event::Join, 1, [&](mp::Writer &w) { w.string(player); });
}

void Outbox::left(const std::string &player)
{
	post(Event::Leave, 1, [&](mp::Writer &w) { w.string(player); });
}

void Outbox::command(const std::string &player, const std::string &name, const std::string &text)
{
	post(Event::Command, 3, [&](mp::Writer &w) {
		w.string(player);
		w.string(name);
		w.string(text);
	});
}

std::vector<std::string> Outbox::take()
{
	std::vector<std::string> out;
	out.swap(m_queued);
	return out;
}

void Outbox::reset()
{
	m_wanted.reset();
	m_queued.clear();
}

Entries Outbox::calls()
{
	return {
		{ Call::EventsWant, [this](const Args &a) {
			const s64 event = a.integer(0);
			if (event < 0 || event > 255)
				throw mp::Error("events.want names an event");
			m_wanted.set((size_t)event, a.boolean(1));
			return answers::none();
		} },
	};
}

namespace {

bool always(Event event)
{
	return event == Event::Join || event == Event::Leave || event == Event::Command ||
			event == Event::CameraRolling || event == Event::CameraDone; // (only ever of a shot a mod sent)
}

} // namespace

} // namespace sidecar
