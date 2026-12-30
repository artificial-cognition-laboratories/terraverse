// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/arms/numbers.h"

#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/util/math/numeric.h"
#include <ICameraSceneNode.h>
#include <IVideoDriver.h>
#include <ISceneManager.h>
#include <algorithm>
#include <cmath>
#include <string>

namespace arms {

namespace {
constexpr float LIFE = 0.4f;     // s a number's shown
constexpr float FADES = 0.15f;   // s at the end it fades over
constexpr float POPS = 0.08f;    // s it pops from big to its size
constexpr float TOGETHER = 1.5f; // nodes apart that blows landing in one frame are one number
// m tall in the world, so it's smaller the farther it is, as if it were there; never less than a pixel a block
constexpr float TALL = 0.32f, HEAD_TALL = 0.42f, KILL_TALL = 0.5f;

// The digits in the game's blocky hand (as Silkscreen draws them): 4 × 5 blocks each, a block's gap between
constexpr int WIDE = 4, HIGH = 5;
constexpr const char *DIGITS[10][HIGH] = {
	{ ".##.", "#..#", "#..#", "#..#", ".##." },
	{ ".#..", "##..", ".#..", ".#..", "###." },
	{ "###.", "...#", ".##.", "#...", "####" },
	{ "###.", "...#", ".##.", "...#", "###." },
	{ "#..#", "#..#", "####", "...#", "...#" },
	{ "####", "#...", "###.", "...#", "###." },
	{ ".##.", "#...", "###.", "#..#", ".##." },
	{ "####", "...#", "..#.", ".#..", ".#.." },
	{ ".##.", "#..#", ".##.", "#..#", ".##." },
	{ ".##.", "#..#", ".###", "...#", ".##." },
};

struct Look { video::SColor colour; float tall; };
Look lookOf(const damage::Dealt &d);
// `text`'s digits, centred on `at`, each block `block` px, in `colour`
void blocks(video::IVideoDriver *driver, const std::string &text, core::position2di at, s32 block, video::SColor colour);
}

Numbers::Numbers(Opts o) : scene::ISceneNode(o.smgr->getRootSceneNode(), o.smgr)
{
	setAutomaticCulling(scene::EAC_OFF);
}

void Numbers::update(std::vector<damage::Dealt> dealt, v3s16 offset, float dtime)
{
	m_offset = offset;
	for (Shown &s : m_shown)
		s.age += dtime;
	std::erase_if(m_shown, [](const Shown &s) { return s.age >= LIFE; });
	// blows landing together close by: one number
	std::vector<damage::Dealt> merged;
	for (const damage::Dealt &d : dealt) {
		const auto near = std::find_if(merged.begin(), merged.end(), [&](const damage::Dealt &m) { return m.at.getDistanceFrom(d.at) < TOGETHER; });
		if (near == merged.end()) {
			merged.push_back(d);
			continue;
		}
		near->amount = (u16)std::min<u32>(near->amount + d.amount, U16_MAX);
		near->head = near->head || d.head;
		near->killed = near->killed || d.killed;
		near->critical = near->critical || d.critical;
	}
	std::uniform_real_distribution<float> aside(-0.35f, 0.35f);
	for (const damage::Dealt &d : merged)
		m_shown.push_back({ .dealt = d, .drift = v3f(aside(m_random), 0.9f, aside(m_random)), .age = 0 });
}

void Numbers::OnRegisterSceneNode()
{
	if (IsVisible && !m_shown.empty())
		SceneManager->registerNodeForRendering(this, scene::ESNRP_GUI);
	ISceneNode::OnRegisterSceneNode();
}

void Numbers::render()
{
	scene::ICameraSceneNode *camera = SceneManager->getActiveCamera();
	if (!camera)
		return;
	// onto the screen, as nametags are (camera.cpp): through the view and the projection
	core::matrix4 project = camera->getProjectionMatrix();
	project *= camera->getViewMatrix();
	video::IVideoDriver *driver = SceneManager->getVideoDriver();
	const core::dimension2du screen = driver->getScreenSize();
	const v3f offset = intToFloat(m_offset, BS);
	const v3f eye = camera->getAbsolutePosition();
	const v3f ahead = (camera->getTarget() - eye).normalize();
	for (const Shown &s : m_shown) {
		const float t = s.age / LIFE;
		// eased out: quick off the hit, slowing as it rises
		const v3f at = (s.dealt.at + s.drift * (1 - (1 - t) * (1 - t))) * BS - offset;
		f32 h[4] = { at.X, at.Y, at.Z, 1 };
		project.multiplyWith1x4Matrix(h);
		if (h[3] <= 0 || (at - eye).dotProduct(ahead) <= 0)
			continue; // behind
		const core::position2di p((s32)(screen.Width * (0.5f + h[0] / h[3] * 0.5f)), (s32)(screen.Height * (0.5f - h[1] / h[3] * 0.5f)));
		const Look look = lookOf(s.dealt);
		// its size on screen as something that tall there would be: the top's projected too
		const v3f top = at + v3f(camera->getUpVector()).normalize() * (look.tall * BS);
		f32 ht[4] = { top.X, top.Y, top.Z, 1 };
		project.multiplyWith1x4Matrix(ht);
		const float tall = std::abs(h[1] / h[3] - ht[1] / ht[3]) * 0.5f * screen.Height;
		const float pop = s.age < POPS ? 1.5f - 0.5f * (s.age / POPS) : 1.f;
		const s32 block = std::max<s32>(1, (s32)std::lround(tall * pop / HIGH));
		const u32 alpha = (u32)(255 * std::clamp((LIFE - s.age) / FADES, 0.f, 1.f));
		const std::string text = std::to_string(s.dealt.amount);
		// a dark edge under it, so it reads over the sky and over snow
		blocks(driver, text, p + core::position2di(std::max(1, block / 3), std::max(1, block / 3)), block, video::SColor(alpha * 3 / 4, 0, 0, 0));
		video::SColor c = look.colour;
		c.setAlpha(alpha);
		blocks(driver, text, p, block, c);
	}
}

namespace {
Look lookOf(const damage::Dealt &d)
{
	if (d.critical)
		return { video::SColor(255, 255, 120, 48), d.killed ? KILL_TALL : HEAD_TALL };   // a critical blow: ember
	if (d.head)
		return { video::SColor(255, 255, 214, 64), d.killed ? KILL_TALL : HEAD_TALL };   // a headshot: gold
	return { video::SColor(255, 255, 255, 255), d.killed ? KILL_TALL : TALL };           // the body: white
}

void blocks(video::IVideoDriver *driver, const std::string &text, core::position2di at, s32 block, video::SColor colour)
{
	const s32 wide = (s32)text.size() * (WIDE + 1) - 1;
	const core::position2di corner = at - core::position2di(wide * block / 2, HIGH * block / 2);
	for (size_t k = 0; k < text.size(); k++) {
		const char *const *rows = DIGITS[text[k] - '0'];
		for (int y = 0; y < HIGH; y++)
			for (int x = 0; x < WIDE; x++)
				if (rows[y][x] == '#') {
					const core::position2di p = corner + core::position2di(((s32)k * (WIDE + 1) + x) * block, y * block);
					driver->draw2DRectangle(colour, core::rect<s32>(p, p + core::position2di(block, block)));
				}
	}
}

} // namespace

} // namespace arms
