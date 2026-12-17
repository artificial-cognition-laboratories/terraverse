// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/motion_preview.h"
#include "src/client/app/shell/bridge/scene_rect.h"
#include "src/client/app/shell/host/debugger.h"
#include "src/client/app/shell/host/inspectors.h"
#include "src/client/app/shell/host/underlays.h"
#include "library/universe/entities/figure/catalogue.h"
#include <IVideoDriver.h>

namespace shell {

MotionPreview::MotionPreview(Opts o) :
	m_inspectors(o.inspectors), m_debugger(o.debugger), m_view({ /* library */ o.library })
{
	Inspectors::Inspector inspector{ [this] { return describe(); },
		[this](const std::string &control, const Json::Value &value) { return act(control, value); } };
	inspector.tab = "body";
	m_inspectors.add("preview", std::move(inspector));
	m_underlay = m_debugger.underlays().add(
			[this](video::IVideoDriver *driver) {
				if (!m_rect)
					return;
				// (the page's box is its own: the panel's wherever it's docked)
				const core::recti panel = m_debugger.panel(driver->getScreenSize());
				m_view.place(*m_rect + panel.UpperLeftCorner);
				m_view.draw(driver);
			},
			[](const SEvent &) { return false; });
}

MotionPreview::~MotionPreview()
{
	m_debugger.underlays().remove(m_underlay);
	m_inspectors.remove("preview");
}

Json::Value MotionPreview::describe() const
{
	Json::Value out;
	out["title"] = "Preview";
	out["role"] = m_role;
	out["variant"] = m_variant;
	out["ghost"] = m_ghost ? Json::Value(*m_ghost) : Json::Value();
	out["pace"] = m_pace;
	out["speed"] = m_speed;
	out["held"] = m_held;
	out["orbit"]["yaw"] = m_orbit.yaw;
	out["orbit"]["pitch"] = m_orbit.pitch;
	out["orbit"]["zoom"] = m_orbit.zoom;
	out["body"] = m_body;
	out["skeleton"] = m_skeleton;
	return out;
}

std::optional<std::string> MotionPreview::act(const std::string &control, const Json::Value &value)
{
	try {
		if (control == "rect") {
			if (value.isNull()) {
				m_rect.reset();
				m_view.hide();
			} else {
				m_rect = sceneRect(value);
				m_view.show();
			}
		} else if (control == "play") {
			if (!value["role"].isString() || !value["variant"].isString())
				return "play wants { role, variant, ghost }";
			m_role = value["role"].asString();
			m_variant = value["variant"].asString();
			m_ghost = value["ghost"].isString() ? std::optional(value["ghost"].asString()) : std::nullopt;
			m_view.play(m_role, m_variant, m_ghost);
		} else if (control == "pace" && value.isNumeric()) {
			m_pace = value.asFloat();
			m_view.pace(m_pace);
		} else if (control == "speed" && value.isNumeric()) {
			m_speed = value.asFloat();
			m_view.speed(m_speed);
		} else if (control == "hold" && value.isBool()) {
			m_held = value.asBool();
			m_view.hold(m_held);
		} else if (control == "orbit" && value["yaw"].isNumeric() && value["pitch"].isNumeric() && value["zoom"].isNumeric()) {
			m_orbit = { value["yaw"].asFloat(), value["pitch"].asFloat(), value["zoom"].asFloat() };
			m_view.orbit(m_orbit);
		} else if (control == "shows" && value["body"].isBool() && value["skeleton"].isBool()) {
			if (!value["body"].asBool() && !value["skeleton"].asBool())
				return "it shows a body, a skeleton or both";
			m_body = value["body"].asBool();
			m_skeleton = value["skeleton"].asBool();
			m_view.shows(PreviewView::Shows((m_body ? 1 : 0) | (m_skeleton ? 2 : 0)));
		} else {
			return "no control " + control + " taking that";
		}
	} catch (const figure::CatalogueError &e) {
		return std::string(e.what());
	}
	return std::nullopt;
}

} // namespace shell
