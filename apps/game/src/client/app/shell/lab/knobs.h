// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/tune/tune.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include <json/json.h>
#include <cstdio>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace lab {

/*
	One library's knobs being tuned (planning/sprint-172-terragen-lab.md):
	each knob's text as edited and as its tuning.json says (saved), and the
	tuning the lab's world is made with now, the edited or the saved (A/B).
	The same for every lab: `Table` names a library's generated tuning
	(tuning.gen.h: Tuning, Tier, KNOBS, GROUPS, TIER_NAMES). Its verbs are the
	lab.* intents' (bridge/types.ts); a person's text is checked here, the seam.
*/
template <class Table>
class Knobs
{
public:
	using Tuning = typename Table::Tuning;
	static constexpr size_t COUNT = sizeof(Table::KNOBS) / sizeof(Table::KNOBS[0]);

	struct Opts
	{
		std::string file; // the library's tuning.json, in the checkout: saved over
	};

	// Its knobs as the file says. Throws std::runtime_error naming the file
	// for one that can't be read or doesn't name every knob.
	static std::unique_ptr<Knobs> boot(Opts opts)
	{
		Json::Value json = read(opts.file);
		std::vector<std::string> saved(COUNT);
		for (size_t i = 0; i < COUNT; i++) {
			const Json::Value *v = valueIn(json, Table::KNOBS[i].name);
			if (!v || !v->isString())
				throw std::runtime_error(opts.file + " has no " + Table::KNOBS[i].name + ": run `bun gen:tuning` and rebuild");
			saved[i] = v->asString();
			try {
				tune::parse(saved[i], Table::KNOBS[i].kind);
			} catch (const std::invalid_argument &e) {
				throw std::runtime_error(opts.file + ": " + e.what());
			}
		}
		return std::unique_ptr<Knobs>(new Knobs(std::move(opts), std::move(saved)));
	}

	// What the lab's world is made with now. A new one each change: what's
	// being made with the last keeps it.
	std::shared_ptr<const Tuning> shown() const { return m_shown; }

	// Every knob, grouped, as lab.knobs answers: its text edited, saved and
	// shipped (built in), its range, and the same as numbers for a slider.
	Json::Value describe() const
	{
		Json::Value out;
		out["revision"] = m_revision;
		out["showing"] = m_showingSaved ? "saved" : "edited";
		out["groups"] = Json::Value(Json::arrayValue);
		for (const auto &g : Table::GROUPS) {
			Json::Value group;
			group["name"] = g.name;
			group["why"] = g.why;
			group["knobs"] = Json::Value(Json::arrayValue);
			const std::string prefix = std::string(g.name) + ".";
			for (size_t i = 0; i < COUNT; i++) {
				const auto &k = Table::KNOBS[i];
				if (std::string(k.name).rfind(prefix, 0) != 0)
					continue;
				Json::Value knob;
				knob["name"] = k.name;
				knob["kind"] = k.kind == tune::Kind::Fix ? "fix" : "int";
				knob["tier"] = Table::TIER_NAMES[(size_t)k.tier];
				knob["value"] = m_edited[i];
				knob["saved"] = m_saved[i];
				knob["shipped"] = k.value;
				knob["min"] = k.min;
				knob["max"] = k.max;
				knob["unit"] = k.unit;
				knob["why"] = k.why;
				Json::Value numbers;
				numbers["value"] = number(m_edited[i], k.kind);
				numbers["min"] = number(k.min, k.kind);
				numbers["max"] = number(k.max, k.kind);
				knob["numbers"] = numbers;
				group["knobs"].append(knob);
			}
			out["groups"].append(group);
		}
		return out;
	}

	// A knob set from its text (`1/160`, `0.8`, `3`): the tier its change
	// makes again. Showing the saved tuning, it's edited unseen till flipped back.
	// Fails (shell/errors.json) for no such knob, text that isn't a value, or one out of its range.
	const char *set(const std::string &name, const std::string &text)
	{
		const size_t i = indexOf(name);
		const auto &k = Table::KNOBS[i];
		int32_t v = 0;
		try {
			v = tune::parse(text, k.kind);
		} catch (const std::invalid_argument &e) {
			err::fail(shell::errors::KnobNotAValue, { .detail = e.what(), .cause = std::current_exception() });
		}
		if (v < tune::parse(k.min, k.kind) || v > tune::parse(k.max, k.kind))
			err::fail(shell::errors::KnobOutOfRange, { .detail = name + " goes from " + k.min + " to " + k.max });
		m_edited[i] = text;
		remake();
		return Table::TIER_NAMES[(size_t)k.tier];
	}

	// One knob, or all, back to what's saved
	void reset(const std::optional<std::string> &name)
	{
		if (name)
			m_edited[indexOf(*name)] = m_saved[indexOf(*name)];
		else
			m_edited = m_saved;
		remake();
	}

	// The world made with the saved tuning, or the edited (A/B)
	void flip(bool saved)
	{
		m_showingSaved = saved;
		remake();
	}

	// The edited knobs written into the file (the generator puts it back in
	// its one form and makes the header: `bun dev:terragen` runs it as it
	// changes). The names of those that changed. Throws std::runtime_error
	// naming the file, leaving it as it was.
	Json::Value save()
	{
		Json::Value json = read(m_opts.file);
		Json::Value changed(Json::arrayValue);
		for (size_t i = 0; i < COUNT; i++) {
			if (m_edited[i] == m_saved[i])
				continue;
			*valueIn(json, Table::KNOBS[i].name) = m_edited[i];
			changed.append(Table::KNOBS[i].name);
		}
		Json::StreamWriterBuilder writer;
		writer["indentation"] = "\t";
		writer["emitUTF8"] = true;
		const std::string part = m_opts.file + ".part";
		{
			std::ofstream out(part, std::ios::binary);
			out << Json::writeString(writer, json) << "\n";
			if (!out)
				throw std::runtime_error("couldn't write " + part);
		}
		if (std::rename(part.c_str(), m_opts.file.c_str()) != 0)
			throw std::runtime_error("couldn't put " + part + " in place of " + m_opts.file);
		m_saved = m_edited;
		remake();
		return changed;
	}

private:
	Knobs(Opts opts, std::vector<std::string> saved) :
		m_opts(std::move(opts)), m_saved(saved), m_edited(std::move(saved))
	{
		remake();
	}

	// the tuning as the texts say, the edited or the saved; and a new revision
	void remake()
	{
		const std::vector<std::string> &texts = m_showingSaved ? m_saved : m_edited;
		auto t = std::make_shared<Tuning>();
		for (size_t i = 0; i < COUNT; i++)
			Table::KNOBS[i].write(*t) = tune::parse(texts[i], Table::KNOBS[i].kind);
		m_shown = std::move(t);
		m_revision++;
	}

	size_t indexOf(const std::string &name) const
	{
		for (size_t i = 0; i < COUNT; i++)
			if (name == Table::KNOBS[i].name)
				return i;
		err::fail(shell::errors::BadIntent, { .detail = "no knob " + name });
	}

	// a value as a slider shows it (a fixed one in its units)
	static double number(const std::string &text, tune::Kind kind)
	{
		const int32_t v = tune::parse(text, kind);
		return kind == tune::Kind::Fix ? v / 65536.0 : v;
	}

	static Json::Value read(const std::string &file)
	{
		std::ifstream in(file, std::ios::binary);
		if (!in)
			throw std::runtime_error("couldn't open " + file);
		Json::Value json;
		std::string errors;
		if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &json, &errors))
			throw std::runtime_error(file + " isn't JSON: " + errors);
		return json;
	}

	// a knob's "value" in the file's JSON (group.knob), or none
	static Json::Value *valueIn(Json::Value &json, const std::string &name)
	{
		const size_t dot = name.find('.');
		for (Json::Value &g : json["groups"])
			if (g["name"].asString() == name.substr(0, dot))
				for (Json::Value &k : g["knobs"])
					if (k["name"].asString() == name.substr(dot + 1))
						return &k["value"];
		return nullptr;
	}

	Opts m_opts;
	std::vector<std::string> m_saved, m_edited; // each knob's text, in KNOBS' order
	bool m_showingSaved = false;
	unsigned m_revision = 0;
	std::shared_ptr<const Tuning> m_shown;
};

} // namespace lab
