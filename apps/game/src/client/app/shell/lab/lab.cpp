// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/draw_settings.h"
#include "src/client/app/shell/lab/lab.h"
#include "src/client/app/shell/lab/terragen.h"
#include "src/client/app/shell/lab/faunagen/faunagen.h"
#include "src/client/app/shell/lab/floragen/floragen.h"
#include "src/client/app/shell/lab/herbgen/herbgen_lab.h"
#include "src/client/app/shell/lab/effects/effects_lab.h"
#include "src/client/app/shell/lab/materials/materials_lab.h"
#if USE_SOUND
#include "src/client/app/shell/lab/sound/sound_lab.h"
#endif
#include "src/client/app/shell/host/pages.h"
#include "src/client/app/shell/host/shell.h"
#include "src/client/app/input/inputhandler.h"
#include "src/client/render/renderingengine.h"
#include "src/engine/runtime/state/map/light/light.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/platform/util/text/string.h"
#include "library/platform/trace/trace.h"
#include <ICursorControl.h>
#include <IVideoDriver.h>
#include <IrrlichtDevice.h>
#include <functional>
#include <memory>
#include <stdexcept>

namespace lab {

namespace {

// A file of the checkout's, from apps/game. Throws std::runtime_error if there's none, or no checkout
std::string checkout(const std::string &file);

// Each lab: its name (lab.html#<name>, --lab <name>), its library's
// tuning.json in the checkout, and what makes it
struct Kind
{
	const char *name;
	const char *file; // from apps/game
	std::function<std::unique_ptr<Lab>(shell::Shell &shell, const std::string &file)> make;
};
const Kind LABS[] = {
	{ "terragen", "library/universe/worlds/gen/terra/terragen/tuning.json", [](shell::Shell &shell, const std::string &file) {
		return std::make_unique<Terragen>(Terragen::Opts{ /* shell */ shell, /* file */ file });
	} },
	{ "floragen", "library/universe/worlds/gen/flora/floragen/lab/candidates.json", [](shell::Shell &shell, const std::string &file) {
		return std::make_unique<Floragen>(Floragen::Opts{ /* shell */ shell, /* file */ file,
				/* game */ checkout("../../registry/mods/flora/server/species.json") });
	} },
	{ "faunagen", "library/universe/entities/fauna/faunagen/lab/candidates.json", [](shell::Shell &shell, const std::string &file) {
		return std::make_unique<Faunagen>(Faunagen::Opts{ .shell = shell, .file = file,
				.game = checkout("../../registry/mods/fauna/server/creatures.json"),
#if USE_SOUND
				.sounds = { .store = checkout("assets/sound"), .hrtf = audio::hrtfOf(*g_settings) } });
#else
				.sounds = { .store = checkout("assets/sound") } });
#endif
	} },
	{ "herbgen", "assets/world/herbs.json", [](shell::Shell &shell, const std::string &file) {
		return std::make_unique<HerbgenLab>(HerbgenLab::Opts{ .shell = shell, .file = file, .crops = checkout("assets/world/crops.json"),
				.textures = checkout("../../registry/textures/base/pack") });
	} },
	{ "effects", "library/render/effects/lab/effects.json", [](shell::Shell &shell, const std::string &file) {
		return std::make_unique<EffectsLab>(EffectsLab::Opts{ .shell = shell, .file = file });
	} },
	{ "materials", "library/universe/matter/look/lab/candidates.json", [](shell::Shell &shell, const std::string &file) {
		return std::make_unique<MaterialsLab>(MaterialsLab::Opts{ .shell = shell, .file = file,
				.matter = checkout("assets/matter") });
	} },
#if USE_SOUND
	{ "sound", "assets/sound/sound.json", [](shell::Shell &shell, const std::string &file) {
		return std::make_unique<SoundLab>(SoundLab::Opts{ .shell = shell,
				.store = fs::RemoveLastPathComponent(file),
				.candidates = porting::path_share + DIR_DELIM "sound" DIR_DELIM "candidates",
				.library = porting::path_share + DIR_DELIM "sound" DIR_DELIM "library",
				.hrtf = audio::hrtfOf(*g_settings) });
	} },
#endif
};

const Kind &kindOf(const std::string &name);
void frames(Lab &lab, const Opts &opts);

} // namespace

void run(const std::string &name, const Opts &opts)
{
	const std::unique_ptr<Lab> lab = kindOf(name).make(opts.shell, file(name));
	opts.engine->get_raw_device()->setWindowCaption(utf8_to_wide("Terraverse — " + name + " lab").c_str());
	frames(*lab, opts);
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

// Frames till the window closes: what the lab shows, then its page over it, paced as the menu is
void frames(Lab &lab, const Opts &opts)
{
	auto *device = opts.engine->get_raw_device();
	auto *cursor = device->getCursorControl();
	cursor->setVisible(true);
	cursor->setRelativeMode(false);
	video::IVideoDriver *driver = opts.engine->get_video_driver();
	draw::lightCurve(); // lit as a game's planet is
	opts.receiver.capture = [&lab](const SEvent &event) {
		return event.EventType == EET_MOUSE_INPUT_EVENT && lab.mouse(event);
	};
	// let go however the loop ends: a mouse event mustn't reach a lab that's gone
	struct Release { MyEventReceiver &receiver; ~Release() { receiver.capture = nullptr; } } release{ opts.receiver };
	volatile auto *kill = porting::signal_handler_killstatus();
	FpsControl fps;
	fps.reset();
	f32 dtime = 0;
	while (opts.engine->run() && !*kill) {
		driver->beginScene(true, true, video::SColor(255, 12, 14, 12));
		{
			TF_ZONE("Lab");
			lab.draw({ /* driver */ driver, /* pointer */ cursor->getPosition(), /* dtime */ dtime });
		}
		opts.shell.frame();
		driver->endScene();
		fps.limit(device, &dtime);
	}
}

} // namespace

} // namespace lab
