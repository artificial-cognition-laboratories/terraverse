// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/options.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/app/shell/bridge/bridge.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/settings/settings.h"
#include <cmath>
#include <vector>

namespace shell {

enum class Kind { Number, Flag, Choice };

struct Option
{
	const char *key;
	Kind kind;
	float min;
	float max;
	const char *choices = nullptr;
};

// Labels and grouping are the page's (ui/src/settings/options.ts); ranges are ours.
static const Option OPTIONS[] = {
	{ "viewing_range", Kind::Number, 20, 1000 },
	{ "fov", Kind::Number, 45, 160 },
	{ "fps_max", Kind::Number, 30, 360 },
	{ "ui_scale", Kind::Number, 0.5, 2 }, // (host/ui_scale.h: MIN_CHOSEN, MAX_CHOSEN)
	{ "fps_max_unfocused", Kind::Number, 5, 60 },
	{ "undersampling", Kind::Number, 1, 4 },
	{ "display_gamma", Kind::Number, 0.33f, 3.0f },
	{ "fog_start", Kind::Number, 0, 0.99f },
	{ "mouse_sensitivity", Kind::Number, 0.05f, 1.0f },
	{ "sound_volume", Kind::Number, 0, 1 },
	{ "music_volume", Kind::Number, 0, 1 },
	{ "effects_volume", Kind::Number, 0, 1 },
	{ "sound_volume_unfocused", Kind::Number, 0, 1 },
	{ "chat_font_size", Kind::Number, 0, 36 },
	{ "recent_chat_messages", Kind::Number, 2, 20 },
	{ "camera_smoothing", Kind::Number, 0, 1 },
	{ "repeat_place_time", Kind::Number, 0.16f, 2.0f },
	{ "joystick_frustum_sensitivity", Kind::Number, 1, 720 },
	{ "joystick_inner_deadzone", Kind::Number, 0, 1 },
	{ "joystick_outer_deadzone", Kind::Number, 0, 1 },
	{ "shadow_map_max_distance", Kind::Number, 10, 1000 },
	{ "shadow_soft_radius", Kind::Number, 1, 15 },
	{ "shadow_strength_gamma", Kind::Number, 0.1f, 10 },
	{ "exposure_compensation", Kind::Number, -1, 1 },
	{ "screenshot_quality", Kind::Number, 0, 100 },
	{ "fullscreen", Kind::Flag, 0, 0 },
	{ "vsync", Kind::Flag, 0, 0 },
	{ "pause_on_lost_focus", Kind::Flag, 0, 0 },
	{ "enable_dynamic_shadows", Kind::Flag, 0, 0 },
	{ "shadow_map_texture_32bit", Kind::Flag, 0, 0 },
	{ "shadow_map_color", Kind::Flag, 0, 0 },
	{ "enable_bloom", Kind::Flag, 0, 0 },
	{ "enable_fog", Kind::Flag, 0, 0 },
	{ "smooth_lighting", Kind::Flag, 0, 0 },
	{ "mip_map", Kind::Flag, 0, 0 },
	{ "bilinear_filter", Kind::Flag, 0, 0 },
	{ "trilinear_filter", Kind::Flag, 0, 0 },
	{ "anisotropic_filter", Kind::Flag, 0, 0 },
	{ "fxaa", Kind::Flag, 0, 0 },
	{ "connected_glass", Kind::Flag, 0, 0 },
	{ "performance_tradeoffs", Kind::Flag, 0, 0 },
	{ "enable_raytraced_culling", Kind::Flag, 0, 0 },
	{ "enable_dig_particles", Kind::Flag, 0, 0 },
	{ "enable_waving_leaves", Kind::Flag, 0, 0 },
	{ "enable_waving_plants", Kind::Flag, 0, 0 },
	{ "enable_post_processing", Kind::Flag, 0, 0 },
	{ "tone_mapping", Kind::Flag, 0, 0 },
	{ "enable_auto_exposure", Kind::Flag, 0, 0 },
	{ "debanding", Kind::Flag, 0, 0 },
	{ "enable_volumetric_lighting", Kind::Flag, 0, 0 },
	{ "enable_translucent_foliage", Kind::Flag, 0, 0 },
	{ "invert_mouse", Kind::Flag, 0, 0 },
	{ "doubletap_jump", Kind::Flag, 0, 0 },
	{ "toggle_sneak_key", Kind::Flag, 0, 0 },
	{ "toggle_aux1_key", Kind::Flag, 0, 0 },
	{ "enable_hotbar_mouse_wheel", Kind::Flag, 0, 0 },
	{ "invert_hotbar_mouse_wheel", Kind::Flag, 0, 0 },
	{ "safe_dig_and_place", Kind::Flag, 0, 0 },
	{ "mute_sound", Kind::Flag, 0, 0 },
	{ "hurt_flash_enabled", Kind::Flag, 0, 0 },
	{ "arm_inertia", Kind::Flag, 0, 0 },
	{ "show_nametag_backgrounds", Kind::Flag, 0, 0 },
	{ "far_view", Kind::Flag, 0, 0 },
	{ "water_fine", Kind::Flag, 0, 0 },
	{ "water_fine_reach", Kind::Number, 4, 24 },
	{ "voxel_pixels", Kind::Number, 2, 16 },
	{ "ground_steps", Kind::Number, 0, 100 },
	{ "ground_voxel_tint", Kind::Number, 0, 10 },
	{ "far_view_max", Kind::Number, 2000, 64000 },
	{ "far_voxel_pixels", Kind::Number, 1, 16 },
	{ "far_detail_hold", Kind::Number, 0, 100 },
	{ "far_smooth", Kind::Flag, 0, 0 },
	{ "far_view_debug_levels", Kind::Flag, 0, 0 },
	{ "widget_map", Kind::Flag, 0, 0 },
	{ "widget_map_corner", Kind::Number, 0, 3 },
	{ "widget_map_scale", Kind::Number, 1, 3 },
	{ "widget_map_shape", Kind::Number, 0, 1 },
	{ "widget_map_rotate", Kind::Flag, 0, 0 },
	{ "widget_map_zoom", Kind::Number, 1, 5 },
	{ "antialiasing", Kind::Choice, 0, 0, "none,fsaa,ssaa" },
	{ "fsaa", Kind::Choice, 0, 0, "2,4,8,16" },
	{ "leaves_style", Kind::Choice, 0, 0, "fancy,simple,opaque" },
	{ "sound_hrtf", Kind::Choice, 0, 0, "auto,on,off" },
	{ "shadow_filters", Kind::Choice, 0, 0, "0,1,2" },
	{ "shadow_map_texture_size", Kind::Choice, 0, 0, "1024,2048,4096,8192" },
	{ "occlusion_culler", Kind::Choice, 0, 0, "bfs,loops" },
	{ "node_highlighting", Kind::Choice, 0, 0, "box,halo,none" },
	{ "screenshot_format", Kind::Choice, 0, 0, "png,jpg" },
};

static bool isChoice(const Option &option, const std::string &value)
{
	const std::string choices = option.choices;
	size_t start = 0;
	while (start <= choices.size()) {
		size_t end = choices.find(',', start);
		if (choices.substr(start, end - start) == value)
			return true;
		if (end == std::string::npos)
			break;
		start = end + 1;
	}
	return false;
}

static const Option &find(const std::string &key)
{
	for (const Option &option : OPTIONS) {
		if (key == option.key)
			return option;
	}
	err::fail(shell::errors::BadIntent, { .detail = "\"" + key + "\" is not a setting the menu can change" });
}

static std::vector<std::string> bindingNames()
{
	std::vector<std::string> names;
	for (const std::string &key : Settings::getLayer(SL_DEFAULTS)->getNames()) {
		if (key.rfind("keymap_", 0) == 0)
			names.push_back(key);
	}
	return names;
}

static void checkBinding(const std::string &key)
{
	for (const std::string &name : bindingNames()) {
		if (name == key)
			return;
	}
	err::fail(shell::errors::BadIntent, { .detail = "unknown key binding " + key });
}

static std::string keyboardToken(const std::string &value)
{
	size_t start = 0;
	while (start <= value.size()) {
		size_t end = value.find('|', start);
		std::string token = value.substr(start, end == std::string::npos ? end : end - start);
		if (token.rfind("SYSTEM_SCANCODE_", 0) == 0)
			return token;
		if (end == std::string::npos)
			break;
		start = end + 1;
	}
	return "";
}

static std::string withKeyboard(const std::string &value, const std::string &keyboard)
{
	std::string result = keyboard;
	size_t start = 0;
	while (start < value.size()) {
		size_t end = value.find('|', start);
		std::string token = value.substr(start, end == std::string::npos ? end : end - start);
		if (!token.empty() && token.rfind("SYSTEM_SCANCODE_", 0) != 0) {
			if (!result.empty())
				result += '|';
			result += token;
		}
		if (end == std::string::npos)
			break;
		start = end + 1;
	}
	return result;
}

static void save()
{
	if (!g_settings_path.empty() && !g_settings->updateConfigFile(g_settings_path.c_str()))
		throw BaseException("shell: could not save settings to " + g_settings_path);
}

Options::Options(Bridge &bridge)
{
	bridge.on("settings.get", [this](const Json::Value &) {
		return get();
	});
	bridge.on("settings.set", [this](const Json::Value &intent) {
		if (!intent["key"].isString())
			err::fail(shell::errors::BadIntent, { .detail = "settings.set needs a string 'key'" });
		set(intent["key"].asString(), intent["value"]);
		return Json::Value();
	});
	bridge.on("settings.apply", [this](const Json::Value &intent) {
		apply(intent["values"]);
		return Json::Value();
	});
	bridge.on("settings.bindings.get", [this](const Json::Value &) {
		return bindings();
	});
	bridge.on("settings.bindings.set", [this](const Json::Value &intent) {
		if (!intent["key"].isString() || !intent["scancode"].isInt() || !intent["replace"].isBool())
			err::fail(shell::errors::BadIntent, { .detail = "settings.bindings.set needs key, scancode, and replace" });
		bind(intent["key"].asString(), intent["scancode"].asInt(), intent["replace"].asBool());
		return Json::Value();
	});
	bridge.on("settings.bindings.reset", [this](const Json::Value &) {
		resetBindings();
		return Json::Value();
	});
}

Json::Value Options::get() const
{
	Json::Value out(Json::objectValue);
	for (const Option &option : OPTIONS) {
		if (option.kind == Kind::Flag)
			out[option.key] = g_settings->getBool(option.key);
		else if (option.kind == Kind::Number)
			out[option.key] = g_settings->getFloat(option.key);
		else
			out[option.key] = g_settings->get(option.key);
	}
	return out;
}

void Options::set(const std::string &key, const Json::Value &value) const
{
	Json::Value values(Json::objectValue);
	values[key] = value;
	apply(values);
}

void Options::apply(const Json::Value &values) const
{
	if (!values.isObject() || values.empty())
		err::fail(shell::errors::BadIntent, { .detail = "settings.apply needs a non-empty object" });
	const auto keys = values.getMemberNames();
	for (const std::string &key : keys) {
		const Option &option = find(key);
		const Json::Value &value = values[key];
		if (option.kind == Kind::Flag) {
			if (!value.isBool())
				err::fail(shell::errors::BadIntent, { .detail = key + " takes true or false" });
		} else if (option.kind == Kind::Number) {
			if (!value.isNumeric() || !std::isfinite(value.asDouble()))
				err::fail(shell::errors::BadIntent, { .detail = key + " takes a finite number" });
			double v = value.asDouble();
			if (v < option.min || v > option.max)
				err::fail(shell::errors::BadIntent, { .detail = key + " must be between " + std::to_string(option.min) +
						" and " + std::to_string(option.max) });
		} else {
			if (!value.isString() || !isChoice(option, value.asString()))
				err::fail(shell::errors::BadIntent, { .detail = key + " is not a supported choice" });
		}
	}
	for (const std::string &key : keys) {
		const Option &option = find(key);
		if (option.kind == Kind::Flag)
			g_settings->setBool(key, values[key].asBool());
		else if (option.kind == Kind::Number)
			g_settings->setFloat(key, values[key].asFloat());
		else
			g_settings->set(key, values[key].asString());
	}
	save();
	infostream << "shell: set " << keys.size() << " setting(s)" << std::endl;
}

Json::Value Options::bindings() const
{
	Json::Value out(Json::objectValue);
	for (const std::string &key : bindingNames())
		out[key] = g_settings->get(key);
	return out;
}

void Options::bind(const std::string &key, int scancode, bool replace) const
{
	checkBinding(key);
	// SDL scancodes used by KeyPress. Escape remains the modal's close key.
	if (scancode < 4 || scancode > 231 || scancode == 41)
		err::fail(shell::errors::KeyUnassignable);
	const std::string token = "SYSTEM_SCANCODE_" + std::to_string(scancode);
	std::vector<std::string> conflicts;
	for (const std::string &name : bindingNames()) {
		if (name != key && keyboardToken(g_settings->get(name)) == token)
			conflicts.push_back(name);
	}
	if (!conflicts.empty() && !replace)
		err::fail(shell::errors::KeyTaken, { .detail = conflicts.front() });
	for (const std::string &name : conflicts)
		g_settings->set(name, withKeyboard(g_settings->get(name), ""));
	g_settings->set(key, withKeyboard(g_settings->get(key), token));
	save();
}

void Options::resetBindings() const
{
	for (const std::string &key : bindingNames())
		g_settings->remove(key);
	save();
}

} // namespace shell
