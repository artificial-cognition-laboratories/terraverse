// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/table.h"
#include "src/client/app/headless/skills/asking.h"
#include "src/client/app/headless/skills/fighting.h"
#include "src/client/app/headless/skills/having.h"
#include "src/client/app/headless/skills/moving.h"
#include "src/client/app/headless/skills/picking.h"
#include "src/client/app/headless/skills/placing.h"
#include "src/client/app/headless/skills/reflexes.h"
#include "src/client/app/headless/skills/roaming.h"
#include "src/client/app/headless/skills/working.h"

namespace headless::skills {

#define PLACE R"({"type":"array","items":{"type":"number"},"minItems":3,"maxItems":3,"description":"[x, y, z], metres: x east, y north, z up"})"
#define TO R"({"type":"array","items":{"type":"number"},"minItems":2,"maxItems":3,"description":"[x, y, z], metres: x east, y north, z up; or [x, y], at whatever height the ground is"})"
#define OBJECT(properties, required) R"({"type":"object","additionalProperties":false,"properties":{)" properties R"(},"required":[)" required "]}"
#define ANSWER(properties) R"({"type":"object","properties":{)" properties "}}"
#define WENT ANSWER(R"("outcome":{"type":"string","description":"arrived or followed; failing: no_way, stuck, gave_up, no_footing, target_lost, unknown_place, crossed, moved, died, timeout"},"at":)" PLACE \
	R"(,"nearest":)" PLACE R"(,"left":{"type":"number","description":"metres it had to go"},"took":{"type":"number","description":"seconds"})")

const std::vector<Known> &known()
{
	static const std::vector<Known> table = {
		{ "self", false, 5, "How you are: your name here, where, which way you face, health, breath, what you hold and carry.",
			OBJECT("", ""), ANSWER(R"("name":{"type":"string"},"at":)" PLACE R"(,"facing":{"type":"string"},"is":{"type":"string"},"health":{"type":"number"},"breath":{"type":"number"},"holding":{"type":"string"},"has":{"type":"array","description":"each {item, count}"})"),
			skills::self },
		{ "look", false, 5, "What's round you that you've seen: what you stand on and look at, each kind of block and the nearest of it, and everyone and everything about.",
			OBJECT(R"("within":{"type":"number","minimum":2,"maximum":64,"description":"metres, 24 unless said"})", ""),
			ANSWER(R"("at":)" PLACE R"(,"facing":{"type":"string"},"is":{"type":"string"},"on":{"type":"string"},"looking_at":{"type":"object"},"around":{"type":"array"},"entities":{"type":"array","description":"each {entity: its id, kind, name, at, away, way, health}"})"),
			skills::look },
		{ "find", false, 5, "The nearest you know of something: a block's name (core:stone), words of one (oak log), tag:<tag>, or a creature or item by name. Empty lists: you've seen none yet.",
			OBJECT(R"("what":{"type":"string"},"within":{"type":"number","minimum":1,"maximum":256,"description":"metres, 128 unless said"},"count":{"type":"integer","minimum":1,"maximum":24,"description":"5 unless said"})", R"("what")"),
			ANSWER(R"("blocks":{"type":"array","description":"each {block, gives: what digging it gives if not itself, at, away, way}"},"entities":{"type":"array","description":"each {entity: its id, kind, name, at, away, way, health}"})"), skills::find },
		{ "entities", false, 5, "Every player, creature, dropped item and machine you know of, from the nearest: its id is what goTo, follow and lookAt take.",
			OBJECT(R"("within":{"type":"number","minimum":1,"maximum":64},"kind":{"enum":["player","creature","item","machine","block","thing"]},"name":{"type":"string"})", ""),
			ANSWER(R"("entities":{"type":"array","description":"each {entity: its id, kind, name, at, away, way, health}"},"count":{"type":"integer"})"), skills::entities },
		{ "goTo", true, 1800, "Go somewhere on foot: round, over, up, through doors and across water, finding the way as you see it; and, where you may, by digging and building one. One of at, entity, what or place.",
			OBJECT(R"("at":)" TO R"(,"entity":{"type":"integer"},"what":{"type":"string","description":"a block, as find takes it: the nearest known"},"place":{"type":"string","description":"a name you remember it by"},"within":{"type":"number","minimum":0.5,"maximum":64,"description":"how near is there, metres"},"may":{"type":"array","items":{"enum":["dig","build"]},"description":"what you may do to the ground to get there: dig through it, build with the blocks you have. Nothing unless said; only the land's own is dug, never what's been made"})", ""),
			WENT, skills::goTo },
		{ "follow", true, 3600, "Keep near someone or something that moves, till stopped, or for some seconds.",
			OBJECT(R"("entity":{"type":"integer"},"within":{"type":"number","minimum":1,"maximum":32,"description":"metres, 3 unless said"},"seconds":{"type":"number","minimum":1,"maximum":3600})", R"("entity")"),
			WENT, skills::follow },
		{ "lookAt", true, 5, "Turn your view to a place or an entity.",
			OBJECT(R"("at":)" PLACE R"(,"entity":{"type":"integer"})", ""),
			ANSWER(R"("facing":{"type":"string"},"away":{"type":"number"})"), skills::lookAt },
		{ "dig", true, 600, "Break blocks with the best tool you have, and pick up what they give: the one at a place, or the nearest of a kind, so many of them. A trunk's dug low: the rest of its tree comes down.",
			OBJECT(R"("at":)" PLACE R"(,"what":{"type":"string","description":"a block, as find takes it: the nearest known"},"count":{"type":"integer","minimum":1,"maximum":64,"description":"of what; 1 unless said"},"pick_up":{"type":"boolean","description":"true unless said"})", ""),
			ANSWER(R"("outcome":{"type":"string","description":"dug or dug_some; failing: too_hard, out_of_sight, unknown_place, no_way, wont_break"},"dug":{"type":"integer"},"blocks":{"type":"object"},"gained":{"type":"object","description":"item: count"},"at":)" PLACE), skills::dig },
		{ "place", true, 120, "Put a block you have in the world: at a place beside a block that's there, or on clear ground by you.",
			OBJECT(R"("item":{"type":"string"},"at":)" PLACE, R"("item")"),
			ANSWER(R"("outcome":{"type":"string","description":"placed; failing: has_none, taken, in_the_way, out_of_sight, refused"},"block":{"type":"string"},"at":)" PLACE R"(,"left":{"type":"integer"})"), skills::place },
		{ "use", true, 120, "Use something: open a door or a chest, sit, sleep in a bed.",
			OBJECT(R"("at":)" PLACE R"(,"what":{"type":"string"},"entity":{"type":"integer"})", ""),
			ANSWER(R"("outcome":{"type":"string"},"block":{"type":"string"},"open":{"type":"string","description":"what it opened: crafting, storage, kiln or furnace"})"), skills::use },
		{ "pickUp", true, 90, "Pick up what's lying about near you.",
			OBJECT(R"("what":{"type":"string","description":"only things of this name"},"within":{"type":"number","minimum":1,"maximum":32,"description":"metres, 8 unless said"})", ""),
			ANSWER(R"("outcome":{"type":"string"},"gained":{"type":"object"})"), skills::pickUp },
		{ "equip", true, 5, "Hold something you have.", OBJECT(R"("item":{"type":"string"},"slot":{"type":"integer","minimum":0})", ""),
			ANSWER(R"("outcome":{"type":"string"},"holding":{"type":"string"})"), skills::equip },
		{ "drop", true, 5, "Let something you have fall where you look: how you give it to someone.",
			OBJECT(R"("item":{"type":"string"},"count":{"type":"integer","minimum":1,"description":"all of it unless said"})", R"("item")"),
			ANSWER(R"("outcome":{"type":"string"},"item":{"type":"string"},"count":{"type":"integer"})"), skills::drop },
		{ "consume", true, 10, "Drink something you have.", OBJECT(R"("item":{"type":"string"})", R"("item")"), ANSWER(R"("outcome":{"type":"string"},"item":{"type":"string"})"), skills::consume },
		{ "take", true, 120, "Take things out of a chest, a kiln or a furnace, and see what's left in it. The nearest chest unless you say which.",
			OBJECT(R"("item":{"type":"string","description":"everything unless said"},"count":{"type":"integer","minimum":1},"at":)" PLACE R"(,"what":{"type":"string"})", ""),
			ANSWER(R"("outcome":{"type":"string"},"moved":{"type":"object"},"holds":{"type":"object","description":"what's in it now"})"), skills::take },
		{ "put", true, 120, "Put something you have in a chest, a kiln or a furnace; or, into worn, on yourself. The nearest chest unless you say which.",
			OBJECT(R"("item":{"type":"string"},"count":{"type":"integer","minimum":1,"description":"all of it unless said"},"at":)" PLACE R"(,"what":{"type":"string"},"into":{"enum":["store","fire_in","fuel","worn"],"description":"store unless said"})", R"("item")"),
			ANSWER(R"("outcome":{"type":"string"},"moved":{"type":"object"},"holds":{"type":"object"})"), skills::put },
		{ "recipes", false, 10, "How something's made, and whether you can now; with no item, all you can make this moment with what you have.",
			OBJECT(R"("item":{"type":"string"},"can":{"type":"boolean","description":"only those you can make now"})", ""),
			ANSWER(R"("recipes":{"type":"array","description":"each {makes: the item, count, takes: {thing: how many}, where, can, missing: {thing: how many}}"},"count":{"type":"integer"})"), skills::recipes },
		{ "craft", true, 180, "Make something from what you have, at the nearest workbench if it takes one.",
			OBJECT(R"("item":{"type":"string"},"count":{"type":"integer","minimum":1,"description":"how many of it, 1 unless said"})", R"("item")"),
			ANSWER(R"("outcome":{"type":"string","description":"made; failing: missing, needs_bench, needs_fire, unknown_recipe, refused"},"item":{"type":"string"},"made":{"type":"integer"},"missing":{"type":"object"})"), skills::craft },
		{ "smelt", true, 900, "Make something by fire in the nearest kiln or furnace: put in, fuelled, waited for and taken out.",
			OBJECT(R"("item":{"type":"string","description":"what's to come of it, or what's to go in"},"count":{"type":"integer","minimum":1},"fuel":{"type":"string"})", R"("item")"),
			ANSWER(R"("outcome":{"type":"string","description":"made; failing: missing, no_fuel, needs_station, unknown_recipe"},"item":{"type":"string"},"made":{"type":"integer"})"), skills::smelt },
		{ "attack", true, 180, "Fight something till it's dead, with the best weapon you have. The nearest threat unless you say what.",
			OBJECT(R"("entity":{"type":"integer"},"what":{"type":"string"},"stop_below":{"type":"number","minimum":0,"maximum":20,"description":"let it be when your health is less than this, of 20"})", ""),
			ANSWER(R"("outcome":{"type":"string","description":"killed; failing: hurt, target_lost, no_way, died"},"entity":{"type":"integer"},"name":{"type":"string"},"health":{"type":"integer","description":"its own"},"struck":{"type":"integer"})"), skills::attack },
		{ "flee", true, 90, "Run from whatever threatens you till nothing's near.",
			OBJECT(R"("entity":{"type":"integer"},"clear":{"type":"number","minimum":6,"maximum":48,"description":"metres, 24 unless said"})", ""),
			ANSWER(R"("outcome":{"type":"string"},"at":)" PLACE), skills::flee },
		{ "guard", true, 3600, "Stand watch over a place or someone, and fight what threatens it as it comes, till stopped or for some seconds.",
			OBJECT(R"("entity":{"type":"integer"},"at":)" PLACE R"(,"within":{"type":"number","minimum":3,"maximum":24,"description":"metres, 10 unless said"},"seconds":{"type":"number","minimum":1,"maximum":3600})", ""),
			ANSWER(R"("outcome":{"type":"string"},"killed":{"type":"integer"},"took":{"type":"number"})"), skills::guard },
		{ "explore", true, 1200, "Go and see what's there: a way you say, or wherever you haven't been; and stop as soon as you come across what you're after.",
			OBJECT(R"("for":{"type":"string","description":"a block, creature or item, as find takes it"},"way":{"enum":["north","north-east","east","south-east","south","south-west","west","north-west"]},"far":{"type":"number","minimum":8,"maximum":512,"description":"metres, 64 unless said"})", ""),
			ANSWER(R"("outcome":{"type":"string","description":"explored, found or not_found; failing as goTo does"},"found":{"type":"object"},"at":)" PLACE R"(,"went":{"type":"number"})"), skills::explore },
		{ "remember", false, 1, "Remember a place by a name: here, unless you say where. goTo takes it as place.", OBJECT(R"("name":{"type":"string"},"at":)" PLACE, R"("name")"),
			ANSWER(R"("name":{"type":"string"},"at":)" PLACE), skills::remember, Known::Needs::Memory },
		{ "places", false, 1, "Every place you remember, and what was in each chest when you last looked.", OBJECT("", ""), ANSWER(R"("places":{"type":"array","description":"each {name, at, away, way}"},"stores":{"type":"array","description":"each {block, holds: {item: count}, at, away, way}"})"), skills::places, Known::Needs::Memory },
		{ "forget", false, 1, "Forget a place you remembered.", OBJECT(R"("name":{"type":"string"})", R"("name")"), ANSWER(R"("forgot":{"type":"string"})"), skills::forget, Known::Needs::Memory },
		{ "reflexes", false, 1, "What you do without thinking, turned on and off: air (up for breath), fire (out of what burns), flee (from what threatens), fight (back). All off till you say. With nothing said, how they are.",
			OBJECT(R"("on":{"type":"array","items":{"enum":["air","fire","flee","fight"]}},"off":{"type":"array","items":{"enum":["air","fire","flee","fight"]}})", ""),
			ANSWER(R"("on":{"type":"array"},"off":{"type":"array"})"), skills::reflexes, Known::Needs::Reflexes },
		{ "stop", false, 1, "Stop: whatever you were doing with your legs is let go.", OBJECT("", ""), ANSWER(R"("stopped":{"type":"string","description":"what was let go, if anything was"})"), nullptr },
	};
	return table;
}

} // namespace headless::skills
