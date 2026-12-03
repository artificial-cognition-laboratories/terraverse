// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/shared/platform/system/blackbox/blackbox.h"
#include "src/shared/platform/system/blackbox/tail.h"
#include "src/shared/platform/system/blackbox/writer.h"

namespace blackbox {

std::unique_ptr<BlackBox> BlackBox::boot(Opts o)
{
	auto tail = std::make_unique<Tail>(Tail::Opts{ /* .lines = */ 40, /* .width = */ 400 });
	auto writer = Writer::boot({ /* .path = */ o.path, /* .version = */ o.version, /* .tail = */ *tail });
	g_logger.addOutputMaxLevel(tail.get(), LL_ACTION);
	return std::unique_ptr<BlackBox>(new BlackBox(std::move(tail), std::move(writer)));
}

BlackBox::BlackBox(std::unique_ptr<Tail> tail, std::unique_ptr<Writer> writer) :
	m_tail(std::move(tail)),
	m_writer(std::move(writer))
{
}

BlackBox::~BlackBox()
{
	// the writer first: it reads the tail
	m_writer.reset();
	g_logger.removeOutput(m_tail.get());
}

} // namespace blackbox
