// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/lab.h"
#include "src/client/app/shell/lab/terragen.h"
#include "src/client/app/shell/host/pages.h"
#include "src/client/app/shell/host/shell.h"
#include "src/client/views/scenes/kinds/planetarium.h"
#include "src/client/app/input/inputhandler.h"
#include "src/client/render/renderingengine.h"
#include "src/shared/map/light/light.h"
#include "src/shared/platform/settings/settings.h"
#include "src/shared/platform/system/filesys.h"
#include "src/shared/platform/system/porting.h"
#include "src/shared/util/text/string.h"
#include "library/trace/trace.h"
#include <ICursorControl.h>
#include <IVideoDriver.h>
#include <IrrlichtDevice.h>
#include <functional>
#include <memory>
#include <stdexcept>

namespace lab {

namespace {

// Each lab: its name (lab.html#<name>, --lab <name>), its library's
// tuning.json in the checkout, and what makes it
struct Kind
{
	const char *name;
	const char *file; // from apps/game
	std::function<std::unique_ptr<Lab>(shell::Shell &shell, const std::string &file)> make;
};
const Kind LABS[] = {
	{ "terragen", "library/world/terragen/tuning.json", [](shell::Shell &shell, const std::string &file) {
		return std::make_unique<Terragen>(Terragen::Opts{ /* shell */ shell, /* file */ file });
	} },
};

const Kind &kindOf(const std::string &name);
std::string checkout(const std::string &file);
void frames(const Opts &opts);

} // namespace

void run(const std::string &name, const Opts &opts)
{
	const std::unique_ptr<Lab> lab = kindOf(name).make(opts.shell, file(name));
	opts.engine->get_raw_device()->setWindowCaption(utf8_to_wide("Terraverse — " + name + " lab").c_str());
	frames(opts);
}

std::string file(const std::string &name)
{
	return checkout(kindOf(name).file);
}

std::string page(const std::string &url, const std::string &name)
{
	return shell::besides(url, "lab.html") + "#" + kindOf(name).name;
}

namespace {

const Kind &kindOf(const std::string &name)
{
	std::string known;
	for (const Kind &k : LABS) {
		if (name == k.name)
			return k;
		known += std::string(known.empty() ? "" : ", ") + k.name;
	}
	throw std::runtime_error("no lab called \"" + name + "\" (there's " + known + ")");
}

// A file of the checkout's (a lab saves into it): run in place, the share is the checkout's .output
std::string checkout(const std::string &file)
{
#if RUN_IN_PLACE && !TERRAVERSE_RELEASE
	const std::string path = fs::RemoveRelativePathComponents(
			porting::path_share + DIR_DELIM ".." DIR_DELIM "apps" DIR_DELIM "game" DIR_DELIM + file);
	if (!fs::PathExists(path))
		throw std::runtime_error("a lab tunes the checkout's " + file + ", and there's none at " + path);
	return path;
#else
	throw std::runtime_error("a lab runs from a checkout (a run-in-place build), where it can save " + file);
#endif
}

// Frames till the window closes: the planet, then the lab's page over it, paced as the menu is
void frames(const Opts &opts)
{
	auto *device = opts.engine->get_raw_device();
	auto *cursor = device->getCursorControl();
	cursor->setVisible(true);
	cursor->setRelativeMode(false);
	video::IVideoDriver *driver = opts.engine->get_video_driver();
	set_light_curve(g_settings->getFloat("display_gamma")); // lit as a game's planet is
	shell::Planetarium &planet = opts.shell.planetarium();
	opts.receiver.capture = [&planet](const SEvent &event) {
		return planet.shown() && event.EventType == EET_MOUSE_INPUT_EVENT && planet.handle(event);
	};
	// let go however the loop ends: a mouse event mustn't reach a lab that's gone
	struct Release { MyEventReceiver &receiver; ~Release() { receiver.capture = nullptr; } } release{ opts.receiver };
	volatile auto *kill = porting::signal_handler_killstatus();
	FpsControl fps;
	fps.reset();
	f32 dtime = 0;
	while (opts.engine->run() && !*kill) {
		driver->beginScene(true, true, video::SColor(255, 12, 14, 12));
		planet.pointer(cursor->getPosition());
		planet.tick(dtime); // a body made on the worker goes on screen here
		{
			TF_ZONE("Planetarium");
			planet.draw(driver);
		}
		opts.shell.frame();
		driver->endScene();
		fps.limit(device, &dtime);
	}
}

} // namespace

} // namespace lab
