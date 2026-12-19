// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/platform/network/natural_sends.h"
#include "src/engine/platform/base/serialization.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/natural/natural.h"
#include "src/engine/platform/base/exceptions.h"

NaturalSends::NaturalSends(Opts opts) : o(std::move(opts)) {}

NaturalSends::Share NaturalSends::shareOf(const std::string &setting)
{
	static const std::map<std::string, Share> WORDS = { { "remote", Share::Remote }, { "always", Share::Always },
			{ "never", Share::Never } };
	const auto it = WORDS.find(setting);
	if (it == WORDS.end())
		throw BaseException("world.mt: tf_client_generate is remote, always or never, not \"" + setting + "\"");
	return it->second;
}

std::optional<std::string> NaturalSends::join(session_t peer, Where where)
{
	const bool makes = !o.generator.empty() && o.share != Share::Never &&
			(where == Where::Remote || o.share == Share::Always);
	if (!makes)
		return std::nullopt;
	std::lock_guard<std::mutex> hold(m_lock);
	m_making.insert(peer);
	return o.generator;
}

std::optional<u64> NaturalSends::natural(MapBlock &block, u8 version, session_t peer)
{
	// (only as it was hashed: the generator's version of a block's bytes)
	const bool maybe = !o.generator.empty() && block.natural != 0 && version == SER_FMT_VER_HIGHEST_WRITE;
	const bool still = maybe && natural::hashOf(natural::bytesOf(block, version)) == block.natural;
	std::lock_guard<std::mutex> hold(m_lock);
	const auto missed = m_missed.find(peer);
	if (!still || !m_making.count(peer) || (missed != m_missed.end() && missed->second.count(block.getPos()))) {
		m_counts.whole++;
		return std::nullopt;
	}
	m_counts.natural++;
	return block.natural;
}

void NaturalSends::missed(session_t peer, v3s16 block)
{
	std::lock_guard<std::mutex> hold(m_lock);
	m_missed[peer].insert(block);
}

void NaturalSends::gone(session_t peer)
{
	std::lock_guard<std::mutex> hold(m_lock);
	m_missed.erase(peer);
	m_making.erase(peer);
}

bool NaturalSends::makes(session_t peer) const
{
	std::lock_guard<std::mutex> hold(m_lock);
	return m_making.count(peer) != 0;
}

void NaturalSends::found(v3s16 block, EmergeAction action, void *self)
{
	NaturalSends &me = *static_cast<NaturalSends *>(self);
	std::lock_guard<std::mutex> hold(me.m_lock);
	me.m_counts.looked++;
	if (action == EMERGE_UNMADE)
		me.m_unmade.insert(block);
}

void NaturalSends::announced()
{
	std::lock_guard<std::mutex> hold(m_lock);
	m_counts.unmade++;
}

bool NaturalSends::unmade(v3s16 block) const
{
	std::lock_guard<std::mutex> hold(m_lock);
	return m_unmade.count(block) != 0;
}

void NaturalSends::made(const std::vector<v3s16> &blocks)
{
	std::lock_guard<std::mutex> hold(m_lock);
	for (const v3s16 &b : blocks)
		m_unmade.erase(b);
}

NaturalSends::Counts NaturalSends::counts() const
{
	std::lock_guard<std::mutex> hold(m_lock);
	return m_counts;
}
