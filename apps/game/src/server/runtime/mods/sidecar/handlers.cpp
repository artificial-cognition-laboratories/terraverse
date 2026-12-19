#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/engine/platform/system/debug.h"

namespace sidecar {

Args::Args(Call call, const std::vector<mp::Value> &values) :
	m_call(call),
	m_values(values)
{}

const mp::Value &Args::at(size_t i) const
{
	if (i >= m_values.size())
		throw mp::Error("call " + std::to_string((int)m_call) + " needs argument " + std::to_string(i));
	return m_values[i];
}

size_t Args::size() const { return m_values.size(); }
std::string Args::string(size_t i) const { return at(i).asString(); }
double Args::number(size_t i) const { return at(i).asNumber(); }
s64 Args::integer(size_t i) const { return at(i).asInt(); }
bool Args::boolean(size_t i) const { return at(i).asBool(); }
bool Args::nil(size_t i) const { return at(i).isNil(); }

v3f Args::vec(size_t i) const
{
	return v3f((f32)number(i), (f32)number(i + 1), (f32)number(i + 2));
}

Handlers::Handlers(std::initializer_list<Entries> nouns)
{
	for (const Entries &entries : nouns)
		for (const auto &[call, handler] : entries) {
			const bool fresh = m_handlers.emplace((u16)call, handler).second;
			FATAL_ERROR_IF(!fresh, ("a mod call handled twice: " + std::to_string((int)call)).c_str());
		}
}

const Handler *Handlers::find(Call call) const
{
	const auto it = m_handlers.find((u16)call);
	return it == m_handlers.end() ? nullptr : &it->second;
}

namespace answers {

Answer none()
{
	return [](mp::Writer &w) { w.nil(); };
}

Answer boolean(bool b)
{
	return [b](mp::Writer &w) { w.boolean(b); };
}

Answer string(std::string s)
{
	return [s = std::move(s)](mp::Writer &w) { w.string(s); };
}

Answer number(double d)
{
	return [d](mp::Writer &w) { w.number(d); };
}

Answer vec(const std::optional<v3f> &at)
{
	return [at](mp::Writer &w) {
		if (!at)
			return w.nil();
		w.array(3);
		w.number(at->X);
		w.number(at->Y);
		w.number(at->Z);
	};
}

Answer strings(std::vector<std::string> list)
{
	return [list = std::move(list)](mp::Writer &w) {
		w.array((u32)list.size());
		for (const std::string &s : list)
			w.string(s);
	};
}

} // namespace answers

} // namespace sidecar
